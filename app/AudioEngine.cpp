#include "AudioEngine.h"
#include "DrumRackProcessor.h"
#include "SampleMasterProcessor.h"
#include "RemotePluginProcessor.h"
#include "NativeEffectProcessors.h"
#include "ChorusMasterProcessor.h"
#include "HarmonicMasterProcessor.h"
#include "DelayMasterProcessor.h"
#include "EchoMasterProcessor.h"
#include "ReverbMasterProcessor.h"
#include "ScopeMasterProcessor.h"
#include "FilterMasterProcessor.h"
#include "MeterMasterProcessor.h"
#include <juce_dsp/juce_dsp.h>
#include <shine.h>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <mutex>
#include <tuple>

std::shared_ptr<const WaveformCacheLevel> WaveformPyramid::getLevel (int index) const noexcept
{
    if (index < 0 || index >= levelCount)
        return {};
    return std::atomic_load_explicit (&levels[static_cast<std::size_t> (index)],
                                      std::memory_order_acquire);
}

int WaveformPyramid::getRevision() const noexcept
{
    return revision.load (std::memory_order_acquire);
}

void WaveformPyramid::publishLevel (int index, std::shared_ptr<const WaveformCacheLevel> level)
{
    if (index < 0 || index >= levelCount || level == nullptr)
        return;

    std::atomic_store_explicit (&levels[static_cast<std::size_t> (index)],
                                std::move (level), std::memory_order_release);
    revision.fetch_add (1, std::memory_order_release);
    std::function<void()> callback;
    {
        const std::lock_guard<std::mutex> lock (callbackMutex);
        callback = updateCallback;
    }
    if (callback)
        callback();
}

void WaveformPyramid::setUpdateCallback (std::function<void()> callback)
{
    const std::lock_guard<std::mutex> lock (callbackMutex);
    updateCallback = std::move (callback);
}

std::array<int, WaveformPyramid::levelCount> waveformBlockSizesForDuration (
    double durationSeconds) noexcept
{
    const int baseBlockSize = std::isfinite (durationSeconds) && durationSeconds > 3600.0
        ? 256 : 64;
    return { baseBlockSize, baseBlockSize * 4, baseBlockSize * 16, baseBlockSize * 64 };
}

WaveformCacheLevel buildWaveformLevel (const juce::AudioBuffer<float>& samples, int blockSize)
{
    WaveformCacheLevel level;
    level.blockSize = std::max (1, blockSize);
    level.channelCount = std::clamp (samples.getNumChannels(), 0, 2);
    const auto sampleCount = static_cast<std::size_t> (std::max (0, samples.getNumSamples()));
    const auto binCount = (sampleCount + static_cast<std::size_t> (level.blockSize) - 1)
                        / static_cast<std::size_t> (level.blockSize);

    for (int channel = 0; channel < level.channelCount; ++channel)
    {
        auto& ranges = level.channels[static_cast<std::size_t> (channel)];
        ranges.reserve (binCount);
        for (std::size_t start = 0; start < sampleCount;
             start += static_cast<std::size_t> (level.blockSize))
        {
            const auto end = std::min (sampleCount,
                start + static_cast<std::size_t> (level.blockSize));
            float minimum = std::numeric_limits<float>::max();
            float maximum = std::numeric_limits<float>::lowest();
            double squaredEnergy = 0.0;
            for (auto sample = start; sample < end; ++sample)
            {
                const float value = samples.getSample (channel, static_cast<int> (sample));
                minimum = std::min (minimum, value);
                maximum = std::max (maximum, value);
                squaredEnergy += static_cast<double> (value) * value;
            }
            const auto count = static_cast<std::uint32_t> (end - start);
            ranges.push_back ({ minimum, maximum,
                static_cast<float> (std::sqrt (squaredEnergy / std::max (1u, count))),
                count });
        }
    }
    return level;
}

WaveformCacheLevel reduceWaveformLevel (const WaveformCacheLevel& source, int targetBlockSize)
{
    WaveformCacheLevel result;
    result.blockSize = std::max (source.blockSize, targetBlockSize);
    result.channelCount = std::clamp (source.channelCount, 0, 2);
    const int groupSize = std::max (1, result.blockSize / std::max (1, source.blockSize));

    for (int channel = 0; channel < result.channelCount; ++channel)
    {
        const auto& input = source.channels[static_cast<std::size_t> (channel)];
        auto& output = result.channels[static_cast<std::size_t> (channel)];
        output.reserve ((input.size() + static_cast<std::size_t> (groupSize) - 1)
                        / static_cast<std::size_t> (groupSize));
        for (std::size_t first = 0; first < input.size();
             first += static_cast<std::size_t> (groupSize))
        {
            const auto last = std::min (input.size(),
                first + static_cast<std::size_t> (groupSize));
            float minimum = std::numeric_limits<float>::max();
            float maximum = std::numeric_limits<float>::lowest();
            std::uint32_t count = 0;
            double squaredEnergy = 0.0;
            for (auto index = first; index < last; ++index)
            {
                const auto& entry = input[index];
                minimum = std::min (minimum, entry.minimum);
                maximum = std::max (maximum, entry.maximum);
                count += entry.sampleCount;
                squaredEnergy += static_cast<double> (entry.rms) * entry.rms
                               * entry.sampleCount;
            }
            output.push_back ({ minimum, maximum,
                static_cast<float> (std::sqrt (squaredEnergy / std::max (1u, count))),
                count });
        }
    }
    return result;
}

namespace
{
juce::String canonicalParameterId (
    const juce::AudioProcessorParameter* parameter, int index)
{
    if (const auto* hosted = dynamic_cast<const juce::HostedAudioProcessorParameter*> (parameter))
        if (hosted->getParameterID().isNotEmpty())
            return hosted->getParameterID();
    if (const auto* parameterWithId = dynamic_cast<const juce::AudioProcessorParameterWithID*> (parameter))
        if (parameterWithId->paramID.isNotEmpty())
            return parameterWithId->paramID;
    return "__param_" + juce::String (index);
}

double onsetPeriodicity (const std::vector<double>& onset, double onsetMean,
                         double secondsPerFrame, double bpm)
{
    const double lag = 60.0 / (bpm * secondsPerFrame);
    if (lag < 2.0 || lag >= static_cast<double> (onset.size()))
        return 0.0;

    double correlation = 0.0, leftEnergy = 0.0, rightEnergy = 0.0;
    for (std::size_t i = static_cast<std::size_t> (std::ceil (lag)); i < onset.size(); ++i)
    {
        const double sourcePosition = static_cast<double> (i) - lag;
        const auto first = static_cast<std::size_t> (sourcePosition);
        const double fraction = sourcePosition - static_cast<double> (first);
        const double previous = onset[first] * (1.0 - fraction)
                              + onset[std::min (first + 1, onset.size() - 1)] * fraction;
        const double currentValue = std::max (0.0, onset[i] - onsetMean);
        const double previousValue = std::max (0.0, previous - onsetMean);
        correlation += currentValue * previousValue;
        leftEnergy += currentValue * currentValue;
        rightEnergy += previousValue * previousValue;
    }

    const double normalization = std::sqrt (leftEnergy * rightEnergy);
    return normalization > 1.0e-12 ? correlation / normalization : 0.0;
}

double estimateAudioBpmInternal (const juce::AudioBuffer<float>& samples, double sampleRate)
{
    if (sampleRate <= 0.0 || samples.getNumSamples() < 256)
        return 0.0;

    constexpr int frameSize = 1024;
    constexpr int hopSize = 512;
    const int numSamples = samples.getNumSamples();
    const int numChannels = samples.getNumChannels();
    const int maxSamples = std::min (numSamples, static_cast<int> (sampleRate * 180.0));
    if (maxSamples < static_cast<int> (sampleRate * 1.1))
        return 0.0;
    std::vector<double> energy;
    energy.reserve (static_cast<std::size_t> (maxSamples / hopSize) + 1);

    for (int start = 0; start + frameSize <= maxSamples; start += hopSize)
    {
        double frameEnergy = 0.0;
        for (int channel = 0; channel < numChannels; ++channel)
        {
            const float* channelSamples = samples.getReadPointer (channel);
            for (int i = start; i < start + frameSize; ++i)
                frameEnergy += static_cast<double> (channelSamples[i])
                             * static_cast<double> (channelSamples[i]);
        }
        energy.push_back (std::sqrt (frameEnergy / static_cast<double> (frameSize * numChannels)));
    }
    if (energy.size() < 32)
        return 0.0;

    std::vector<double> onset (energy.size(), 0.0);
    double onsetMean = 0.0;
    for (std::size_t i = 1; i < energy.size(); ++i)
    {
        onset[i] = std::max (0.0, energy[i] - energy[i - 1]);
        onsetMean += onset[i];
    }
    onsetMean /= std::max (1.0, static_cast<double> (onset.size() - 1));
    if (onsetMean <= 1.0e-8)
        return 0.0;

    const double secondsPerFrame = static_cast<double> (hopSize) / sampleRate;
    std::vector<double> peaks;
    double lastPeakSeconds = -1.0;
    const double peakThreshold = onsetMean * 1.65;
    for (std::size_t i = 1; i + 1 < onset.size(); ++i)
    {
        if (onset[i] >= peakThreshold
            && onset[i] >= onset[i - 1] && onset[i] >= onset[i + 1])
        {
            const double seconds = static_cast<double> (i) * secondsPerFrame;
            if (seconds - lastPeakSeconds >= 0.18)
            {
                peaks.push_back (seconds);
                lastPeakSeconds = seconds;
            }
        }
    }

    std::vector<double> candidates;
    if (peaks.size() < 3)
        return 0.0;
    candidates.reserve (peaks.size());
    for (std::size_t i = 1; i < peaks.size(); ++i)
    {
        const double interval = peaks[i] - peaks[i - 1];
        if (interval < 0.20 || interval > 1.20)
            continue;
        double bpm = 60.0 / interval;
        while (bpm < 70.0) bpm *= 2.0;
        while (bpm > 180.0) bpm *= 0.5;
        candidates.push_back (bpm);
    }

    double estimatedBpm = 0.0;
    if (! candidates.empty())
    {
        std::sort (candidates.begin(), candidates.end());
        std::vector<double> clustered;
        for (std::size_t i = 0; i < candidates.size();)
        {
            double sum = 0.0;
            int count = 0;
            std::size_t j = i;
            for (; j < candidates.size() && candidates[j] - candidates[i] <= 3.5; ++j)
            {
                sum += candidates[j];
                ++count;
            }
            clustered.push_back (sum / std::max (1, count));
            i = j;
        }

        double bestBpm = clustered.front();
        int bestCount = 0;
        for (double candidate : clustered)
        {
            int count = 0;
            for (double value : candidates)
                if (std::abs (value - candidate) <= 3.5)
                    ++count;
            if (count > bestCount)
            {
                bestCount = count;
                bestBpm = candidate;
            }
        }
        estimatedBpm = bestBpm;
    }

    if (estimatedBpm <= 0.0)
    {
        double bestScore = -1.0;
        for (int bpm = 70; bpm <= 180; ++bpm)
        {
            const double score = onsetPeriodicity (onset, onsetMean, secondsPerFrame, bpm);
            if (score > bestScore)
            {
                bestScore = score;
                estimatedBpm = bpm;
            }
        }
    }

    const double audioDuration = maxSamples == numSamples
        ? static_cast<double> (numSamples) / sampleRate : 0.0;
    const double selectedPeriodicity = onsetPeriodicity (
        onset, onsetMean, secondsPerFrame, estimatedBpm);
    double bestLoopBpm = estimatedBpm;
    double bestLoopScore = 0.0;
    for (int bars : { 1, 2, 4, 8, 16, 32, 64 })
    {
        if (audioDuration <= 0.0)
            break;
        const double loopBpm = bars * 4.0 * 60.0 / audioDuration;
        if (loopBpm < 70.0 || loopBpm > 180.0
            || std::abs (loopBpm - estimatedBpm) > estimatedBpm * 0.35)
            continue;

        const double score = onsetPeriodicity (onset, onsetMean, secondsPerFrame, loopBpm);
        if (score >= 0.15 && score >= selectedPeriodicity * 0.55
            && score > bestLoopScore)
        {
            bestLoopScore = score;
            bestLoopBpm = loopBpm;
        }
    }
    return estimatedBpm > 0.0 ? std::round (bestLoopBpm * 10.0) / 10.0 : 0.0;
}

std::vector<double> detectTransientSeconds (const juce::AudioBuffer<float>& samples, double sampleRate)
{
    if (sampleRate <= 0.0 || samples.getNumSamples() < 256)
        return {};

    constexpr int frameSize = 512;
    constexpr int hopSize = 256;
    const int numChannels = samples.getNumChannels();
    const int numSamples = samples.getNumSamples();
    std::vector<double> flux;
    std::vector<double> energy;
    energy.reserve (static_cast<std::size_t> (numSamples / hopSize) + 1);

    for (int start = 0; start + frameSize <= numSamples; start += hopSize)
    {
        double value = 0.0;
        for (int channel = 0; channel < numChannels; ++channel)
        {
            const float* channelSamples = samples.getReadPointer (channel);
            for (int i = start; i < start + frameSize; ++i)
            {
                const double sample = std::abs (static_cast<double> (channelSamples[i]));
                value += sample;
            }
        }
        energy.push_back (value / static_cast<double> (frameSize * numChannels));
    }
    if (energy.size() < 8)
        return {};

    double mean = 0.0;
    for (std::size_t i = 1; i < energy.size(); ++i)
    {
        const double onset = std::max (0.0, energy[i] - energy[i - 1]);
        flux.push_back (onset);
        mean += onset;
    }
    mean /= std::max (1.0, static_cast<double> (flux.size()));
    const double threshold = mean * 2.2;

    std::vector<double> transients;
    double minimumSeconds = 0.08;
    double lastTransient = -minimumSeconds;
    for (std::size_t i = 1; i < flux.size(); ++i)
    {
        if (flux[i] <= threshold)
            continue;
        const double seconds = static_cast<double> ((i + 1) * hopSize) / sampleRate;
        if (seconds - lastTransient >= minimumSeconds)
        {
            transients.push_back (seconds);
            lastTransient = seconds;
        }
        if (transients.size() >= 4096)
            break;
    }
    return transients;
}

juce::File audioDeviceSettingsFile()
{
    auto directory = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                         .getChildFile ("MaXXXtudio");
    directory.createDirectory();
    return directory.getChildFile ("audio-device-settings.xml");
}

juce::String estimateReferenceKey (const juce::AudioBuffer<float>& samples,
                                   double sampleRate)
{
    if (samples.getNumSamples() < 4096 || sampleRate <= 0.0)
        return {};

    constexpr int fftOrder = 12;
    constexpr int fftSize = 1 << fftOrder;
    juce::dsp::FFT fft (fftOrder);
    std::array<float, fftSize * 2> mono {};
    std::array<double, 12> chroma {};

    const int numFrames = 8;
    const int step = std::max (fftSize, (samples.getNumSamples() - fftSize)
                                           / std::max (1, numFrames - 1));
    for (int frame = 0; frame < numFrames; ++frame)
    {
        const int start = std::min (samples.getNumSamples() - fftSize,
                                    frame * step);
        mono.fill (0.0f);
        for (int i = 0; i < fftSize; ++i)
        {
            const float window = 0.5f - 0.5f * std::cos (
                2.0f * juce::MathConstants<float>::pi * i / (fftSize - 1));
            float value = 0.0f;
            for (int channel = 0; channel < samples.getNumChannels(); ++channel)
                value += samples.getSample (channel, start + i);
            mono[static_cast<std::size_t> (i)] = value / samples.getNumChannels() * window;
        }
        fft.performRealOnlyForwardTransform (mono.data(), true);

        for (int bin = 1; bin < fftSize / 2; ++bin)
        {
            const double frequency = bin * sampleRate / fftSize;
            if (frequency < 55.0 || frequency > 1400.0)
                continue;
            const double midi = 69.0 + 12.0 * std::log2 (frequency / 440.0);
            const int pitchClass = ((static_cast<int> (std::lround (midi)) % 12) + 12) % 12;
            const double magnitude = std::hypot (mono[bin * 2], mono[bin * 2 + 1]);
            chroma[static_cast<std::size_t> (pitchClass)] += magnitude;
        }
    }

    static constexpr std::array<double, 24> profiles {
         6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88,
         6.33, 2.68, 3.52, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17, 2.68
    };
    static constexpr std::array<const char*, 24> names {
        "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B",
        "Cm", "C#m", "Dm", "D#m", "Em", "Fm", "F#m", "Gm", "G#m", "Am", "A#m", "Bm"
    };

    double bestScore = -std::numeric_limits<double>::infinity();
    int bestIndex = 0;
    for (int index = 0; index < 24; ++index)
    {
        const bool minor = index >= 12;
        const int tonic = minor ? index - 12 : index;
        double score = 0.0;
        for (int pitch = 0; pitch < 12; ++pitch)
        {
            const int profilePitch = (pitch - tonic + 12) % 12;
            score += chroma[static_cast<std::size_t> (pitch)]
                   * profiles[static_cast<std::size_t> (minor ? 12 + profilePitch : profilePitch)];
        }
        if (score > bestScore)
        {
            bestScore = score;
            bestIndex = index;
        }
    }
    return names[static_cast<std::size_t> (bestIndex)];
}

void buildReferenceSpectrum (const juce::AudioBuffer<float>& samples, double sampleRate,
                             std::vector<float>& spectrum, int& columns, int& rows)
{
    constexpr int fftOrder = 11;
    constexpr int fftSize = 1 << fftOrder;
    constexpr int columnCount = 4096;
    constexpr int rowCount = 72;
    juce::dsp::FFT fft (fftOrder);
    std::array<float, fftSize * 2> frame {};
    spectrum.assign (static_cast<std::size_t> (columnCount * rowCount), 0.0f);
    columns = columnCount;
    rows = rowCount;
    if (samples.getNumSamples() < fftSize)
        return;

    float globalMaximum = 0.0001f;
    for (int column = 0; column < columnCount; ++column)
    {
        const int start = std::min (samples.getNumSamples() - fftSize,
            static_cast<int> (static_cast<std::int64_t> (column) * samples.getNumSamples() / columnCount));
        frame.fill (0.0f);
        for (int i = 0; i < fftSize; ++i)
        {
            const float window = 0.5f - 0.5f * std::cos (
                2.0f * juce::MathConstants<float>::pi * i / (fftSize - 1));
            float value = 0.0f;
            for (int channel = 0; channel < samples.getNumChannels(); ++channel)
                value += samples.getSample (channel, start + i);
            frame[static_cast<std::size_t> (i)] = value / samples.getNumChannels() * window;
        }
        fft.performRealOnlyForwardTransform (frame.data(), true);

        for (int row = 0; row < rowCount; ++row)
        {
            const double lowFrequency = 20.0 * std::pow (1000.0, static_cast<double> (row) / rowCount);
            const double highFrequency = 20.0 * std::pow (1000.0, static_cast<double> (row + 1) / rowCount);
            const int lowBin = std::max (1, static_cast<int> (lowFrequency * fftSize / sampleRate));
            const int highBin = std::min (fftSize / 2 - 1,
                                          static_cast<int> (highFrequency * fftSize / sampleRate));
            float magnitude = 0.0f;
            for (int bin = lowBin; bin <= highBin; ++bin)
                magnitude = std::max (magnitude,
                    static_cast<float> (std::hypot (frame[bin * 2], frame[bin * 2 + 1])));
            spectrum[static_cast<std::size_t> (row * columnCount + column)] = magnitude;
            globalMaximum = std::max (globalMaximum, magnitude);
        }
    }
    for (float& value : spectrum)
    {
        if (value <= 0.0f)
        {
            value = 0.0f;
            continue;
        }
        const float decibels = 20.0f * std::log10 (std::max (value / globalMaximum, 0.001f));
        value = juce::jlimit (0.0f, 1.0f, (decibels + 60.0f) / 60.0f);
    }
}

class WaveformAnalyzer
{
public:
    static std::vector<WaveformColumn> analyze (const juce::AudioBuffer<float>& samples,
                                                 double sampleRate)
    {
        constexpr int fftOrder = 10;
        constexpr int fftSize = 1 << fftOrder;
        constexpr int hopSize = fftSize / 8;
        const int sampleCount = samples.getNumSamples();
        const int channelCount = samples.getNumChannels();
        if (sampleCount <= 0 || channelCount <= 0 || sampleRate <= 0.0)
            return {};

        const double maxFrequency = std::min (16000.0, sampleRate * 0.5);
        const int lastBin = std::min (fftSize / 2, static_cast<int> (
            maxFrequency * fftSize / sampleRate));
        if (lastBin < 1)
            return {};

        const int firstFlatnessBin = std::max (1, static_cast<int> (
            std::ceil (40.0 * fftSize / sampleRate)));
        const int columnCount = (sampleCount + hopSize - 1) / hopSize;
        std::vector<WaveformColumn> columns;
        columns.reserve (static_cast<std::size_t> (columnCount));
        std::array<float, fftSize> monoFrame {};
        std::array<float, fftSize * 2> fftFrame {};
        juce::dsp::FFT fft (fftOrder);

        for (int start = 0; start < sampleCount; start += hopSize)
        {
            const int frameSamples = std::min (fftSize, sampleCount - start);
            float peak = 0.0f;
            double mean = 0.0;
            for (int i = 0; i < frameSamples; ++i)
            {
                float mono = 0.0f;
                for (int channel = 0; channel < channelCount; ++channel)
                    mono += samples.getSample (channel, start + i);
                mono /= static_cast<float> (channelCount);
                monoFrame[static_cast<std::size_t> (i)] = mono;
                if (i < hopSize)
                    peak = std::max (peak, std::abs (mono));
                mean += mono;
            }
            mean /= frameSamples;

            fftFrame.fill (0.0f);
            for (int i = 0; i < frameSamples; ++i)
            {
                const float hann = 0.5f - 0.5f * std::cos (
                    2.0f * juce::MathConstants<float>::pi * i / (fftSize - 1));
                fftFrame[static_cast<std::size_t> (i)] =
                    (monoFrame[static_cast<std::size_t> (i)] - static_cast<float> (mean)) * hann;
            }
            fft.performRealOnlyForwardTransform (fftFrame.data(), true);

            double centroidMagnitudeSum = 0.0;
            double weightedLogFrequency = 0.0;
            double logMagnitudeSum = 0.0;
            double flatnessMagnitudeSum = 0.0;
            int flatnessBinCount = 0;
            for (int bin = 0; bin <= lastBin; ++bin)
            {
                const float magnitude = std::hypot (fftFrame[static_cast<std::size_t> (bin * 2)],
                                                    fftFrame[static_cast<std::size_t> (bin * 2 + 1)]);
                if (bin >= firstFlatnessBin)
                {
                    const double frequency = static_cast<double> (bin) * sampleRate / fftSize;
                    centroidMagnitudeSum += magnitude;
                    weightedLogFrequency += magnitude * std::log (frequency);
                    constexpr double magnitudeFloor = 1.0e-12;
                    const double safeMagnitude = std::max (static_cast<double> (magnitude),
                                                           magnitudeFloor);
                    logMagnitudeSum += std::log (safeMagnitude);
                    flatnessMagnitudeSum += magnitude;
                    ++flatnessBinCount;
                }
            }

            const double flatnessMean = flatnessBinCount > 0
                ? flatnessMagnitudeSum / flatnessBinCount : 0.0;
            const float flatness = flatnessMean > 1.0e-12
                ? static_cast<float> (std::exp (logMagnitudeSum / flatnessBinCount) / flatnessMean)
                : 0.0f;
            columns.push_back ({
                peak,
                centroidMagnitudeSum > 1.0e-12
                    ? static_cast<float> (std::exp (
                        weightedLogFrequency / centroidMagnitudeSum)) : 0.0f,
                juce::jlimit (0.0f, 1.0f, flatness)
            });
        }

        for (std::size_t i = 0; i < columns.size(); ++i)
        {
            double weightedLogCentroid = 0.0;
            double totalWeight = 0.0;
            for (int offset = -1; offset <= 1; ++offset)
            {
                const auto neighbor = static_cast<std::ptrdiff_t> (i) + offset;
                if (neighbor < 0 || neighbor >= static_cast<std::ptrdiff_t> (columns.size()))
                    continue;
                const auto centroid = columns[static_cast<std::size_t> (neighbor)].centroid;
                if (centroid <= 0.0f)
                    continue;
                const double weight = offset == 0 ? 0.6 : 0.2;
                weightedLogCentroid += std::log2 (centroid) * weight;
                totalWeight += weight;
            }
            if (totalWeight > 0.0)
                columns[i].centroid = static_cast<float> (
                    std::exp2 (weightedLogCentroid / totalWeight));
        }
        return columns;
    }
};

juce::File waveformCacheFileFor (const juce::File& audioFile)
{
    const auto cacheDirectory = juce::File::getSpecialLocation (
        juce::File::userApplicationDataDirectory)
        .getChildFile ("MaXXXtudio").getChildFile ("WaveformCache");
    const auto path = audioFile.getFullPathName().toStdString();
    std::uint64_t pathHash = 14695981039346656037ull;
    for (const auto character : path)
    {
        pathHash ^= static_cast<unsigned char> (character);
        pathHash *= 1099511628211ull;
    }
    return cacheDirectory.getChildFile (juce::String::toHexString (
        static_cast<juce::int64> (pathHash)) + ".mxfwc");
}

bool readWaveformCache (const juce::File& audioFile, AudioFileData& data)
{
    const auto cacheFile = waveformCacheFileFor (audioFile);
    juce::FileInputStream input (cacheFile);
    if (! input.openedOk())
        return false;

    constexpr int cacheMagic = 0x4d585746;
    constexpr int cacheVersion = 1;
    const auto expectedBlocks = waveformBlockSizesForDuration (data.durationSeconds);
    const auto expectedSamples = data.samples != nullptr ? data.samples->getNumSamples() : 0;
    const auto expectedChannels = data.samples != nullptr ? data.samples->getNumChannels() : 0;
    if (input.readInt() != cacheMagic || input.readInt() != cacheVersion
        || input.readString() != audioFile.getFullPathName()
        || input.readInt64() != audioFile.getSize()
        || input.readInt64() != audioFile.getLastModificationTime().toMilliseconds()
        || std::abs (input.readDouble() - data.sampleRate) > 1.0e-6
        || input.readInt64() != expectedSamples
        || input.readInt() != data.sourceChannelCount
        || input.readInt() != expectedChannels)
        return false;

    std::array<std::shared_ptr<const WaveformCacheLevel>, WaveformPyramid::levelCount> loaded;
    for (int levelIndex = 0; levelIndex < WaveformPyramid::levelCount; ++levelIndex)
    {
        auto level = std::make_shared<WaveformCacheLevel>();
        level->blockSize = input.readInt();
        level->channelCount = input.readInt();
        if (level->blockSize != expectedBlocks[static_cast<std::size_t> (levelIndex)]
            || level->channelCount != expectedChannels)
            return false;

        for (int channel = 0; channel < level->channelCount; ++channel)
        {
            const auto entryCount = input.readInt64();
            const auto expectedEntryCount = (static_cast<std::int64_t> (expectedSamples)
                + level->blockSize - 1) / level->blockSize;
            if (entryCount != expectedEntryCount || entryCount < 0
                || entryCount > std::numeric_limits<int>::max())
                return false;

            auto& entries = level->channels[static_cast<std::size_t> (channel)];
            entries.reserve (static_cast<std::size_t> (entryCount));
            for (std::int64_t index = 0; index < entryCount; ++index)
            {
                WaveformPeakRms entry {
                    input.readFloat(), input.readFloat(), input.readFloat(),
                    static_cast<std::uint32_t> (input.readInt())
                };
                if (! std::isfinite (entry.minimum) || ! std::isfinite (entry.maximum)
                    || ! std::isfinite (entry.rms) || entry.minimum > entry.maximum
                    || entry.rms < 0.0f || entry.sampleCount == 0
                    || entry.sampleCount > static_cast<std::uint32_t> (level->blockSize))
                    return false;
                entries.push_back (entry);
            }
        }
        loaded[static_cast<std::size_t> (levelIndex)] = std::move (level);
    }

    if (input.getStatus().failed())
        return false;
    for (int levelIndex = 0; levelIndex < WaveformPyramid::levelCount; ++levelIndex)
        data.waveformPyramid->publishLevel (
            levelIndex, std::move (loaded[static_cast<std::size_t> (levelIndex)]));
    return true;
}

void writeWaveformCache (const juce::File& audioFile, const AudioFileData& data)
{
    const auto cacheFile = waveformCacheFileFor (audioFile);
    const auto directoryResult = cacheFile.getParentDirectory().createDirectory();
    if (directoryResult.failed())
    {
        juce::Logger::writeToLog ("Waveform cache: " + directoryResult.getErrorMessage());
        return;
    }

    const auto temporaryFile = cacheFile.getSiblingFile (
        cacheFile.getFileName() + "." + juce::Uuid().toString() + ".tmp");
    juce::FileOutputStream output (temporaryFile);
    if (! output.openedOk())
    {
        juce::Logger::writeToLog ("Waveform cache: could not create " + temporaryFile.getFullPathName());
        return;
    }

    constexpr int cacheMagic = 0x4d585746;
    constexpr int cacheVersion = 1;
    output.writeInt (cacheMagic);
    output.writeInt (cacheVersion);
    output.writeString (audioFile.getFullPathName());
    output.writeInt64 (audioFile.getSize());
    output.writeInt64 (audioFile.getLastModificationTime().toMilliseconds());
    output.writeDouble (data.sampleRate);
    output.writeInt64 (data.samples->getNumSamples());
    output.writeInt (data.sourceChannelCount);
    output.writeInt (data.samples->getNumChannels());
    for (int levelIndex = 0; levelIndex < WaveformPyramid::levelCount; ++levelIndex)
    {
        const auto level = data.waveformPyramid->getLevel (levelIndex);
        if (level == nullptr)
        {
            temporaryFile.deleteFile();
            return;
        }

        output.writeInt (level->blockSize);
        output.writeInt (level->channelCount);
        for (int channel = 0; channel < level->channelCount; ++channel)
        {
            const auto& entries = level->channels[static_cast<std::size_t> (channel)];
            output.writeInt64 (static_cast<std::int64_t> (entries.size()));
            for (const auto& entry : entries)
            {
                output.writeFloat (entry.minimum);
                output.writeFloat (entry.maximum);
                output.writeFloat (entry.rms);
                output.writeInt (static_cast<int> (entry.sampleCount));
            }
        }
    }
    output.flush();
    if (output.getStatus().failed())
    {
        juce::Logger::writeToLog ("Waveform cache: failed writing " + temporaryFile.getFullPathName());
        temporaryFile.deleteFile();
        return;
    }

    if (cacheFile.existsAsFile() && ! cacheFile.deleteFile())
    {
        juce::Logger::writeToLog ("Waveform cache: could not replace " + cacheFile.getFullPathName());
        temporaryFile.deleteFile();
        return;
    }
    if (! temporaryFile.moveFileTo (cacheFile))
    {
        juce::Logger::writeToLog ("Waveform cache: could not move temporary cache into place.");
        temporaryFile.deleteFile();
    }
}

void buildAndStoreWaveformCache (const juce::File& audioFile, AudioFileData& data)
{
    const auto blockSizes = waveformBlockSizesForDuration (data.durationSeconds);
    std::shared_ptr<const WaveformCacheLevel> previous;
    for (int levelIndex = 0; levelIndex < WaveformPyramid::levelCount; ++levelIndex)
    {
        auto level = std::make_shared<WaveformCacheLevel> (
            levelIndex == 0
                ? buildWaveformLevel (*data.samples, blockSizes[0])
                : reduceWaveformLevel (*previous, blockSizes[static_cast<std::size_t> (levelIndex)]));
        data.waveformPyramid->publishLevel (levelIndex, level);
        previous = std::move (level);
    }
    writeWaveformCache (audioFile, data);
}

void decodeAudioFile (juce::AudioFormatManager& formats, const juce::File& file,
                      bool includeReferenceAnalysis, bool includeWaveformAnalysis,
                      std::function<void (const juce::String&, std::shared_ptr<const AudioFileData>)> callback)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr)
    {
        juce::MessageManager::callAsync ([callback = std::move (callback)] { callback ("Unsupported audio format.", {}); });
        return;
    }

    if (reader->lengthInSamples <= 0 || reader->lengthInSamples > std::numeric_limits<int>::max()
        || reader->numChannels == 0 || reader->sampleRate <= 0.0)
    {
        juce::MessageManager::callAsync ([callback = std::move (callback)] { callback ("The audio file is empty or too large.", {}); });
        return;
    }

    const int numSamples = static_cast<int> (reader->lengthInSamples);
    const int numChannels = static_cast<int> (std::min (2u, reader->numChannels));
    constexpr std::uint64_t maxDecodedBytes = 512ULL * 1024 * 1024;
    const auto decodedBytes = static_cast<std::uint64_t> (numSamples)
                            * static_cast<std::uint64_t> (numChannels) * sizeof (float);
    if (decodedBytes > maxDecodedBytes)
    {
        juce::MessageManager::callAsync ([callback = std::move (callback)]
        {
            callback ("The audio file exceeds the 512 MB decoded size limit.", {});
        });
        return;
    }

    auto data = std::make_shared<AudioFileData>();
    data->file = file;
    data->sourceFileSize = static_cast<std::uint64_t> (file.getSize());
    data->sourceFileModifiedMilliseconds = file.getLastModificationTime().toMilliseconds();
    data->sourceChannelCount = static_cast<int> (reader->numChannels);
    data->sampleRate = reader->sampleRate;
    data->durationSeconds = static_cast<double> (numSamples) / reader->sampleRate;
    data->samples = std::make_shared<juce::AudioBuffer<float>> (numChannels, numSamples);
    data->waveformPyramid = std::make_shared<WaveformPyramid>();
    if (! reader->read (data->samples.get(), 0, numSamples, 0, true, true))
    {
        juce::MessageManager::callAsync ([callback = std::move (callback)] { callback ("Failed to decode the audio file.", {}); });
        return;
    }
    data->estimatedBpm = AudioEngine::estimateAudioBpm (*data->samples, data->sampleRate);
    data->transientSeconds = detectTransientSeconds (*data->samples, data->sampleRate);
    if (includeReferenceAnalysis)
    {
        data->estimatedKey = estimateReferenceKey (*data->samples, data->sampleRate);
        buildReferenceSpectrum (*data->samples, data->sampleRate,
                                data->spectrum, data->spectrumColumns, data->spectrumRows);
    }
    if (includeWaveformAnalysis)
        data->waveformColumns = WaveformAnalyzer::analyze (*data->samples, data->sampleRate);

    constexpr int maxWaveformResolution = 16384;
    const int waveformResolution = std::min (numSamples, maxWaveformResolution);
    data->waveform.resize (static_cast<std::size_t> (waveformResolution));
    data->waveformRms.resize (static_cast<std::size_t> (waveformResolution));
    for (int bin = 0; bin < waveformResolution; ++bin)
    {
        const int start = static_cast<int> (static_cast<std::int64_t> (bin) * numSamples / waveformResolution);
        const int end = std::max (start + 1, static_cast<int> (
            static_cast<std::int64_t> (bin + 1) * numSamples / waveformResolution));
        float minimum = 1.0f;
        float maximum = -1.0f;
        double squaredEnergy = 0.0;
        for (int channel = 0; channel < numChannels; ++channel)
            for (int sample = start; sample < std::min (end, numSamples); ++sample)
            {
                const float value = data->samples->getSample (channel, sample);
                minimum = std::min (minimum, value);
                maximum = std::max (maximum, value);
                squaredEnergy += static_cast<double> (value) * value;
            }
        data->waveform[static_cast<std::size_t> (bin)] = { minimum, maximum };
        const auto sampleCount = (std::min (end, numSamples) - start) * numChannels;
        data->waveformRms[static_cast<std::size_t> (bin)] = static_cast<float> (
            std::sqrt (squaredEnergy / std::max (1, sampleCount)));
    }

    const bool waveformCacheLoaded = readWaveformCache (file, *data);
    juce::MessageManager::callAsync ([callback = std::move (callback), data]
    {
        callback ({}, data);
    });
    if (! waveformCacheLoaded)
        buildAndStoreWaveformCache (file, *data);
}

bool connectAudioChannels (juce::AudioProcessorGraph& graph,
                           const juce::AudioProcessorGraph::Node::Ptr& source,
                           const juce::AudioProcessorGraph::Node::Ptr& destination)
{
    auto* sourceProcessor = source != nullptr ? source->getProcessor() : nullptr;
    auto* destinationProcessor = destination != nullptr ? destination->getProcessor() : nullptr;
    if (sourceProcessor == nullptr || destinationProcessor == nullptr)
        return false;

    const int sourceChannels = sourceProcessor->getTotalNumOutputChannels();
    const int destinationChannels = destinationProcessor->getTotalNumInputChannels();
    if (sourceChannels <= 0 || destinationChannels <= 0)
        return false;

    bool connected = false;
    for (int channel = 0; channel < std::min (2, destinationChannels); ++channel)
    {
        const auto sourceChannel = std::min (channel, sourceChannels - 1);
        connected = graph.addConnection ({ { source->nodeID, sourceChannel },
                                           { destination->nodeID, channel } }) || connected;
    }
    return connected;
}

double integratedPitchRatio (const roll::AutomationEnvelope* envelope,
                             double startBeat, double endBeat, double basePitch)
{
    if (endBeat <= startBeat)
        return 0.0;

    constexpr double semitoneScale = 0.0577622650466621;
    const auto integrate = [envelope, basePitch] (double start, double end)
    {
        const double startPitch = envelope != nullptr
            ? roll::automationValueAt (*envelope, start, basePitch) : basePitch;
        const double endPitch = envelope != nullptr
            ? roll::automationValueAt (*envelope, end, basePitch) : basePitch;
        const double startRatio = std::exp ((startPitch - basePitch) * semitoneScale);
        const double endRatio = std::exp ((endPitch - basePitch) * semitoneScale);
        const double pitchDifference = endPitch - startPitch;
        if (std::abs (pitchDifference) < 1.0e-12)
            return (end - start) * startRatio;
        return (end - start) * (endRatio - startRatio)
             / (semitoneScale * pitchDifference);
    };

    double result = 0.0;
    double cursor = startBeat;
    if (envelope != nullptr)
        for (const auto& point : envelope->points)
            if (point.beat > cursor && point.beat < endBeat)
            {
                result += integrate (cursor, point.beat);
                cursor = point.beat;
            }
    return result + integrate (cursor, endBeat);
}

double integratedWarpSourceSamples (const std::vector<roll::AudioWarpMarker>& markers,
                                    double relativeEndBeat,
                                    double sourceRate)
{
    double samples = 0.0;
    for (std::size_t i = 1; i < markers.size(); ++i)
    {
        const auto& previous = markers[i - 1];
        const auto& next = markers[i];
        const double segmentStart = std::max (0.0, previous.beat);
        const double segmentEnd = std::min (relativeEndBeat, next.beat);
        if (segmentEnd <= segmentStart)
            continue;
        const double samplesPerBeat = (next.sourceSeconds - previous.sourceSeconds)
                                    / (next.beat - previous.beat) * sourceRate;
        samples += samplesPerBeat * (segmentEnd - segmentStart);
        if (relativeEndBeat <= next.beat)
            break;
    }
    return samples;
}

double findWsolaGrainStart (
    const juce::AudioBuffer<float>& source,
    double loopStartSamples,
    double loopEndSamples,
    double loopLengthSamples,
    double targetAnchor,
    double referenceReadPos,
    double direction,
    int searchRadius,
    int grainSize) noexcept
{
    const auto wrapPos = [loopStartSamples, loopEndSamples, loopLengthSamples] (double position) noexcept
    {
        if (loopLengthSamples <= 0.0
            || (position >= loopStartSamples && position < loopEndSamples))
            return position;
        double wrapped = std::fmod (position - loopStartSamples, loopLengthSamples);
        if (wrapped < 0.0)
            wrapped += loopLengthSamples;
        return loopStartSamples + wrapped;
    };

    targetAnchor = wrapPos (targetAnchor);
    if (searchRadius <= 4 || loopLengthSamples <= 128.0 || source.getNumChannels() <= 0)
        return targetAnchor;

    const float* mono = source.getReadPointer (0);
    const int totalSamples = source.getNumSamples();
    const int corrLen = std::clamp (grainSize / 3, 64, 240);
    constexpr int coarseStep = 4;

    double refEnergy = 0.0;
    for (int k = 0; k < corrLen; k += coarseStep)
    {
        const int idx = std::clamp (
            static_cast<int> (wrapPos (referenceReadPos + direction * static_cast<double> (k))),
            0, totalSamples - 1);
        const double s = static_cast<double> (mono[idx]);
        refEnergy += s * s;
    }
    if (refEnergy <= 1.0e-8)
        return targetAnchor;

    const auto scoreDelta = [&] (int delta, int step) noexcept -> double
    {
        double dot = 0.0, candEnergy = 0.0;
        const double base = targetAnchor + direction * static_cast<double> (delta);
        for (int k = 0; k < corrLen; k += step)
        {
            const int rIdx = std::clamp (
                static_cast<int> (wrapPos (referenceReadPos + direction * static_cast<double> (k))),
                0, totalSamples - 1);
            const int cIdx = std::clamp (
                static_cast<int> (wrapPos (base + direction * static_cast<double> (k))),
                0, totalSamples - 1);
            const double r = static_cast<double> (mono[rIdx]);
            const double c = static_cast<double> (mono[cIdx]);
            dot += r * c;
            candEnergy += c * c;
        }
        const double norm = std::sqrt (refEnergy * candEnergy + 1.0e-12);
        const double penalty = 1.0 - 0.04 * (static_cast<double> (std::abs (delta))
                                             / static_cast<double> (std::max (1, searchRadius)));
        return (dot / norm) * penalty;
    };

    int bestDelta = 0;
    double bestScore = -2.0;
    for (int delta = -searchRadius; delta <= searchRadius; delta += coarseStep)
    {
        const double score = scoreDelta (delta, coarseStep);
        if (score > bestScore)
        {
            bestScore = score;
            bestDelta = delta;
        }
    }

    const int refineMin = std::max (-searchRadius, bestDelta - coarseStep + 1);
    const int refineMax = std::min (searchRadius, bestDelta + coarseStep - 1);
    double fineRefEnergy = 0.0;
    for (int k = 0; k < corrLen; k += 2)
    {
        const int idx = std::clamp (
            static_cast<int> (wrapPos (referenceReadPos + direction * static_cast<double> (k))),
            0, totalSamples - 1);
        const double s = static_cast<double> (mono[idx]);
        fineRefEnergy += s * s;
    }
    refEnergy = std::max (fineRefEnergy, 1.0e-9);
    bestScore = -2.0;
    for (int delta = refineMin; delta <= refineMax; ++delta)
    {
        const double score = scoreDelta (delta, 2);
        if (score > bestScore)
        {
            bestScore = score;
            bestDelta = delta;
        }
    }

    return wrapPos (targetAnchor + direction * static_cast<double> (bestDelta));
}

bool sameAutomation (const std::vector<roll::AutomationEnvelope>& first,
                     const std::vector<roll::AutomationEnvelope>& second)
{
    if (first.size() != second.size())
        return false;
    for (std::size_t i = 0; i < first.size(); ++i)
        if (! (first[i].target == second[i].target)
            || first[i].target.currentValue != second[i].target.currentValue
            || first[i].target.parameterName != second[i].target.parameterName
            || first[i].points != second[i].points)
            return false;
    return true;
}
}

double AudioEngine::estimateAudioBpm (const juce::AudioBuffer<float>& samples, double sampleRate)
{
    return estimateAudioBpmInternal (samples, sampleRate);
}

double AudioEngine::extractBpmFromFileName (const juce::String& fileNameWithoutExtension)
{
    if (fileNameWithoutExtension.isEmpty())
        return 0.0;

    const auto lower = fileNameWithoutExtension.toLowerCase();
    const auto tokens = juce::StringArray::fromTokens (lower, " _-()[]{}", "");

    const auto isUnitWord = [] (const juce::String& w)
    {
        return w == "bit" || w == "hz" || w == "khz" || w == "db"
            || w == "bar" || w == "bars" || w == "ms" || w == "sec"
            || w == "v" || w == "pt" || w == "vol" || w == "no" || w == "take";
    };

    const auto parseNumber = [] (const juce::String& text, double& out)
    {
        if (text.isEmpty() || text.startsWithChar ('0'))
            return false;
        bool hasDigit = false, hasDot = false;
        for (int i = 0; i < text.length(); ++i)
        {
            const auto ch = text[i];
            if (ch >= '0' && ch <= '9')
                hasDigit = true;
            else if (ch == '.' && ! hasDot)
                hasDot = true;
            else
                return false;
        }
        if (! hasDigit)
            return false;
        out = text.getDoubleValue();
        return std::isfinite (out);
    };

    // 1. Explicit "<num>bpm" or "<num> bpm" / "bpm <num>" tags
    for (int i = 0; i < tokens.size(); ++i)
    {
        const auto& tok = tokens[i];
        double bpm = 0.0;
        if (tok.endsWith ("bpm") && tok.length() > 3
            && parseNumber (tok.dropLastCharacters (3), bpm)
            && bpm >= 20.0 && bpm <= 300.0)
            return bpm;
        if (tok.startsWith ("bpm") && tok.length() > 3
            && parseNumber (tok.substring (3), bpm)
            && bpm >= 20.0 && bpm <= 300.0)
            return bpm;
        if (tok == "bpm")
        {
            if (i > 0 && parseNumber (tokens[i - 1], bpm) && bpm >= 20.0 && bpm <= 300.0)
                return bpm;
            if (i + 1 < tokens.size() && parseNumber (tokens[i + 1], bpm)
                && bpm >= 20.0 && bpm <= 300.0)
                return bpm;
        }
    }

    // 2. Standalone musical tempo token (60..195) such as TOP_SONICS_120_bass_chord
    for (int i = 0; i < tokens.size(); ++i)
    {
        double bpm = 0.0;
        if (! parseNumber (tokens[i], bpm))
            continue;
        if (bpm < 60.0 || bpm > 195.0)
            continue;
        if (i > 0 && isUnitWord (tokens[i - 1]))
            continue;
        if (i + 1 < tokens.size() && isUnitWord (tokens[i + 1]))
            continue;
        return bpm;
    }

    return 0.0;
}

// ======================================================= TrackSource

TrackSource::TrackSource (const BlockShared& s)
    : juce::AudioProcessor (BusesProperties()), shared (s)
{
    events.reserve (4096);
    localNotes.reserve (maxNotes);
    pendingNotes.reserve (maxNotes);
}

void TrackSource::prepareToPlay (double sampleRate, int)
{
    previewCollector.reset (sampleRate);
}

void TrackSource::publishNotes (const std::vector<roll::Note>& notes)
{
    const juce::SpinLock::ScopedLockType lock (notesLock);
    pendingNotes.assign (notes.begin(), notes.begin() + static_cast<std::ptrdiff_t> (std::min (notes.size(), maxNotes)));
    ++notesVersion;
}

void TrackSource::preview (int pitch, bool on, float velocity)
{
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    previewCollector.addMessageToQueue (
        (on ? juce::MidiMessage::noteOn (1, pitch, std::clamp (velocity, 0.0f, 1.0f))
            : juce::MidiMessage::noteOff (1, pitch)).withTimeStamp (now));
}

void TrackSource::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    midi.clear();
    {
        const juce::SpinLock::ScopedTryLockType lock (notesLock);
        if (lock.isLocked() && notesVersion != localVersion)
        {
            localNotes.assign (pendingNotes.begin(), pendingNotes.end());
            localVersion = notesVersion;
        }
    }

    events.clear();
    if (shared.flush)   sequencer.flush (0, events);
    if (shared.playing) sequencer.process (localNotes, shared.plan, events);

    for (const auto& e : events)
        midi.addEvent (e.on ? juce::MidiMessage::noteOn (1, e.pitch, static_cast<juce::uint8> (e.velocity))
                            : juce::MidiMessage::noteOff (1, e.pitch),
                       e.offset);

    previewBuffer.clear();
    previewCollector.removeNextBlockOfMessages (previewBuffer, buffer.getNumSamples());
    midi.addEvents (previewBuffer, 0, buffer.getNumSamples(), 0);

    std::uint64_t lo, hi;
    sequencer.activeMask (lo, hi);
    maskLo = lo; maskHi = hi;
}

// ======================================================= TrackAudioSource

TrackAudioSource::TrackAudioSource (const BlockShared& s)
    : juce::AudioProcessor (BusesProperties().withOutput ("Out", juce::AudioChannelSet::stereo(), true)),
      shared (s)
{
    pendingClips.reserve (256);
    localClips.reserve (256);
}

void TrackAudioSource::publishClips (const std::vector<AudioClipPlayback>& clips)
{
    const juce::SpinLock::ScopedLockType lock (clipsLock);
    pendingClips = clips;
    pendingStretchStates.assign (clips.size(), {});
    ++pendingVersion;
}

void TrackAudioSource::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    buffer.clear();
    if (! shared.playing || shared.plan.beatsPerSample <= 0.0)
        return;

    {
        const juce::SpinLock::ScopedTryLockType lock (clipsLock);
        if (lock.isLocked() && pendingVersion != localVersion)
        {
            for (std::size_t i = 0; i < pendingClips.size(); ++i)
            {
                const auto& nextClip = pendingClips[i];
                for (const auto& prev : localStretchStates)
                {
                    if (prev.sourcePtr == nextClip.source.get()
                        && std::abs (prev.startBeat - nextClip.startBeat) < 1.0e-6
                        && prev.activeWarpMode == nextClip.warpMode
                        && prev.reverse == nextClip.reverse)
                    {
                        pendingStretchStates[i] = prev;
                        break;
                    }
                }
            }
            std::swap (localClips, pendingClips);
            std::swap (localStretchStates, pendingStretchStates);
            localVersion = pendingVersion;
        }
    }

    const double outputRate = getSampleRate();
    if (outputRate <= 0.0)
        return;
    if (localStretchStates.size() < localClips.size())
        return;

    for (int segmentIndex = 0; segmentIndex < shared.plan.count; ++segmentIndex)
    {
        const auto& segment = shared.plan.seg[segmentIndex];
        if (segment.samples <= 0)
            continue;

        for (std::size_t clipIdx = 0; clipIdx < localClips.size(); ++clipIdx)
        {
            const auto& clip = localClips[clipIdx];
            auto& stretchState = localStretchStates[clipIdx];
            if (clip.source == nullptr || clip.source->samples == nullptr
                || clip.source->sampleRate <= 0.0 || clip.lengthBeats <= 0.0)
                continue;

            const double activeStart = std::max (segment.a, clip.startBeat);
            const double activeEnd = std::min (segment.b, clip.startBeat + clip.lengthBeats);
            if (activeEnd <= activeStart)
                continue;

            const auto& source = *clip.source->samples;
            const double projectBpm = shared.plan.beatsPerSample * outputRate * 60.0;
            const double warpRatio = clip.warpEnabled && projectBpm > 0.0
                ? projectBpm / clip.sourceBpm : 1.0;
            const bool rePitchMode = clip.warpMode == 3;
            const double sourceStep = clip.source->sampleRate / outputRate * warpRatio;
            const bool useManualWarp = clip.warpEnabled && clip.warpMarkers.size() >= 2;
            const auto findEnvelope = [&clip] (roll::AutomationParameterType type)
                -> const roll::AutomationEnvelope*
            {
                const auto found = std::find_if (clip.automation.begin(), clip.automation.end(),
                    [type] (const auto& envelope) { return envelope.target.type == type; });
                return found != clip.automation.end() ? &*found : nullptr;
            };
            const auto* gainEnvelope = findEnvelope (roll::AutomationParameterType::AudioClipGain);
            const auto* pitchEnvelope = findEnvelope (roll::AutomationParameterType::AudioClipPitch);
            const auto* fadeInEnvelope = findEnvelope (roll::AutomationParameterType::AudioClipFadeIn);
            const auto* fadeOutEnvelope = findEnvelope (roll::AutomationParameterType::AudioClipFadeOut);
            const double safetyFadeBeats = shared.plan.beatsPerSample * outputRate * 0.004;
            const double maximumFadeBeats = clip.lengthBeats * 0.5;
            const double sourceOffsetSamples = clip.sourceOffsetSeconds * clip.source->sampleRate;
            const double sourceDuration = clip.durationSeconds > 0.0
                ? clip.durationSeconds : clip.source->durationSeconds;
            const double durationSamples = sourceDuration * clip.source->sampleRate;
            double loopStartSamples = clip.sourceLoopStartSeconds * clip.source->sampleRate;
            double loopEndSamples = clip.sourceLoopEndSeconds * clip.source->sampleRate;
            if (! std::isfinite (loopStartSamples) || ! std::isfinite (loopEndSamples)
                || loopStartSamples < 0.0 || loopEndSamples <= loopStartSamples)
            {
                loopStartSamples = 0.0;
                loopEndSamples = static_cast<double> (source.getNumSamples());
            }
            loopEndSamples = std::min (loopEndSamples, static_cast<double> (source.getNumSamples()));
            if (loopEndSamples <= loopStartSamples)
            {
                loopStartSamples = 0.0;
                loopEndSamples = static_cast<double> (source.getNumSamples());
            }
            const double loopLengthSamples = loopEndSamples - loopStartSamples;
            const auto wrapSourcePosition = [loopStartSamples, loopEndSamples, loopLengthSamples]
                (double position)
            {
                if (loopLengthSamples <= 0.0
                    || (position >= loopStartSamples && position < loopEndSamples))
                    return position;
                double wrapped = std::fmod (position - loopStartSamples, loopLengthSamples);
                if (wrapped < 0.0)
                    wrapped += loopLengthSamples;
                return loopStartSamples + wrapped;
            };
            const double relativeSamples = useManualWarp
                ? integratedWarpSourceSamples (clip.warpMarkers,
                    activeStart - clip.startBeat, clip.source->sampleRate)
                : sourceStep / shared.plan.beatsPerSample
                    * (activeStart - clip.startBeat);
            const double sourceStart = clip.reverse
                ? sourceOffsetSamples + durationSamples - 1.0 - relativeSamples
                : sourceOffsetSamples + relativeSamples;
            const double direction = clip.reverse ? -1.0 : 1.0;
            const int outputStart = segment.offset + static_cast<int> (std::lround ((activeStart - segment.a) / shared.plan.beatsPerSample));
            const int outputEnd = std::min (buffer.getNumSamples(),
                                            segment.offset + segment.samples);
            const int frameCount = std::max (0, std::min (outputEnd - outputStart,
                static_cast<int> (std::ceil ((activeEnd - activeStart) / shared.plan.beatsPerSample))));

            const bool needsTimeOrPitchStretch = ! rePitchMode
                && ((clip.warpEnabled && (useManualWarp || std::abs (warpRatio - 1.0) > 1.0e-4))
                    || pitchEnvelope != nullptr
                    || std::abs (clip.pitchSemitones) > 1.0e-4);

            const auto computeTimelineStep = [&] (double beat)
            {
                if (! useManualWarp)
                    return direction * sourceStep;
                const double relativeBeat = std::clamp (
                    beat - clip.startBeat, 0.0, clip.lengthBeats);
                const auto nextMarker = std::upper_bound (
                    clip.warpMarkers.begin(), clip.warpMarkers.end(), relativeBeat,
                    [] (double position, const roll::AudioWarpMarker& marker)
                    {
                        return position < marker.beat;
                    });
                const std::size_t markerNextIndex = std::clamp<std::size_t> (
                    static_cast<std::size_t> (nextMarker - clip.warpMarkers.begin()),
                    1, clip.warpMarkers.size() - 1);
                const auto& previous = clip.warpMarkers[markerNextIndex - 1];
                const auto& next = clip.warpMarkers[markerNextIndex];
                const double sourceSamplesPerBeat =
                    (next.sourceSeconds - previous.sourceSeconds)
                    / (next.beat - previous.beat) * clip.source->sampleRate;
                return direction * sourceSamplesPerBeat * shared.plan.beatsPerSample;
            };

            const auto computeClipGain = [&] (double beat)
            {
                const double gainDb = gainEnvelope != nullptr
                    ? roll::automationValueAt (*gainEnvelope, beat, clip.gainDb) : clip.gainDb;
                const double automatedFadeIn = fadeInEnvelope != nullptr
                    ? roll::automationValueAt (*fadeInEnvelope, beat, clip.fadeInBeats)
                    : clip.fadeInBeats;
                const double automatedFadeOut = fadeOutEnvelope != nullptr
                    ? roll::automationValueAt (*fadeOutEnvelope, beat, clip.fadeOutBeats)
                    : clip.fadeOutBeats;
                const double currentFadeIn = std::min (maximumFadeBeats,
                    std::max (automatedFadeIn, safetyFadeBeats));
                double gain = std::pow (10.0, gainDb / 20.0);
                if (currentFadeIn > 0.0)
                    gain *= roll::audioFadeCurveValue ((beat - clip.startBeat) / currentFadeIn,
                                                       clip.fadeInCurve);
                if (automatedFadeOut > 0.0)
                    gain *= 1.0 - roll::audioFadeCurveValue (
                        1.0 - (clip.startBeat + clip.lengthBeats - beat) / automatedFadeOut,
                        clip.fadeOutCurve);
                return gain;
            };

            if (! needsTimeOrPitchStretch)
            {
                double sourcePosition = sourceStart;
                for (int i = 0; i < frameCount; ++i)
                {
                    const double beat = activeStart + i * shared.plan.beatsPerSample;
                    sourcePosition = wrapSourcePosition (sourcePosition);
                    const int sourceIndex = static_cast<int> (sourcePosition);
                    if (sourceIndex < 0 || sourceIndex >= source.getNumSamples())
                        break;

                    const double nextPosition = wrapSourcePosition (sourcePosition + 1.0);
                    const int nextIndex = std::clamp (static_cast<int> (nextPosition),
                                                      0, source.getNumSamples() - 1);
                    const float fraction = static_cast<float> (sourcePosition - sourceIndex);
                    const double gain = computeClipGain (beat);
                    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
                    {
                        const int sourceChannel = std::min (channel, source.getNumChannels() - 1);
                        const float first = source.getSample (sourceChannel, sourceIndex);
                        const float next = source.getSample (sourceChannel, nextIndex);
                        buffer.addSample (channel, outputStart + i,
                                          (first + (next - first) * fraction) * static_cast<float> (gain));
                    }
                    sourcePosition += computeTimelineStep (beat);
                }
                stretchState.sourcePtr = clip.source.get();
                stretchState.startBeat = clip.startBeat;
                stretchState.lastEndBeat = activeStart + frameCount * shared.plan.beatsPerSample;
                stretchState.activeWarpMode = clip.warpMode;
                stretchState.reverse = clip.reverse;
                stretchState.grains[0].active = false;
                stretchState.grains[1].active = false;
                continue;
            }

            // Pitch-preserving WSOLA overlap-add time-stretcher (decouples BPM sync from pitch).
            double grainSec = 0.048, searchSec = 0.016;
            if (clip.warpMode == 0)      { grainSec = 0.028; searchSec = 0.008; } // Beats
            else if (clip.warpMode == 1) { grainSec = 0.044; searchSec = 0.016; } // Tones
            else if (clip.warpMode == 2) { grainSec = 0.070; searchSec = 0.020; } // Texture

            const int grainSize = std::max (256, (static_cast<int> (std::lround (grainSec * outputRate)) / 2) * 2);
            const int halfGrain = grainSize / 2;
            const int searchRadius = std::max (16, static_cast<int> (std::lround (searchSec * clip.source->sampleRate)));
            const double unityReadStepBase = clip.source->sampleRate / outputRate;

            const bool continuous = stretchState.sourcePtr == clip.source.get()
                && std::abs (stretchState.startBeat - clip.startBeat) < 1.0e-6
                && stretchState.activeWarpMode == clip.warpMode
                && stretchState.reverse == clip.reverse
                && (stretchState.grains[0].active || stretchState.grains[1].active)
                && std::abs (activeStart - stretchState.lastEndBeat)
                       <= std::max (1.0e-6, shared.plan.beatsPerSample * 2.5);

            if (! continuous)
            {
                stretchState.timelineSourcePos = wrapSourcePosition (sourceStart);
                stretchState.grains[0] = { true, stretchState.timelineSourcePos, 0, grainSize };
                stretchState.grains[1] = {};
            }

            const int outChannels = buffer.getNumChannels();
            for (int i = 0; i < frameCount; ++i)
            {
                const double beat = activeStart + i * shared.plan.beatsPerSample;
                const double pitch = pitchEnvelope != nullptr
                    ? roll::automationValueAt (*pitchEnvelope, beat, clip.pitchSemitones)
                    : clip.pitchSemitones;
                const double pitchRatio = std::pow (2.0, pitch / 12.0);
                const double sampleReadStep = direction * unityReadStepBase * pitchRatio;
                const double timelineStep = computeTimelineStep (beat);
                const double gain = computeClipGain (beat);

                if (! stretchState.grains[0].active && ! stretchState.grains[1].active)
                    stretchState.grains[0] = {
                        true, wrapSourcePosition (stretchState.timelineSourcePos), 0, grainSize
                    };

                // Trigger WSOLA overlap grain at the 50% Hann point.
                for (int gIdx = 0; gIdx < 2; ++gIdx)
                {
                    const auto& activeGrain = stretchState.grains[static_cast<std::size_t> (gIdx)];
                    auto& partner = stretchState.grains[static_cast<std::size_t> (1 - gIdx)];
                    if (activeGrain.active && ! partner.active && activeGrain.ageSamples >= halfGrain)
                    {
                        const double anchoredPos = findWsolaGrainStart (
                            source, loopStartSamples, loopEndSamples, loopLengthSamples,
                            stretchState.timelineSourcePos, activeGrain.readPosition,
                            direction, searchRadius, grainSize);
                        partner = { true, anchoredPos, 0, grainSize };
                        break;
                    }
                }

                float accum[8] {};
                double weightSum = 0.0;
                const int activeOutChannels = std::min (outChannels, 8);
                for (auto& grain : stretchState.grains)
                {
                    if (! grain.active)
                        continue;

                    const double pos = wrapSourcePosition (grain.readPosition);
                    const int sIdx = std::clamp (static_cast<int> (pos), 0, source.getNumSamples() - 1);
                    const int nIdx = std::clamp (static_cast<int> (wrapSourcePosition (pos + 1.0)),
                                                 0, source.getNumSamples() - 1);
                    const float frac = static_cast<float> (pos - sIdx);
                    const double phase = (static_cast<double> (grain.ageSamples) + 0.5)
                                       / static_cast<double> (grain.grainSize);
                    const double w = 0.5 * (1.0 - std::cos (2.0 * juce::MathConstants<double>::pi * phase));
                    weightSum += w;

                    for (int ch = 0; ch < activeOutChannels; ++ch)
                    {
                        const int srcCh = std::min (ch, source.getNumChannels() - 1);
                        const float first = source.getSample (srcCh, sIdx);
                        const float next = source.getSample (srcCh, nIdx);
                        accum[ch] += (first + (next - first) * frac) * static_cast<float> (w);
                    }

                    grain.readPosition = wrapSourcePosition (pos + sampleReadStep);
                    ++grain.ageSamples;
                    if (grain.ageSamples >= grain.grainSize)
                        grain.active = false;
                }

                if (weightSum > 1.0e-6)
                {
                    const float scale = static_cast<float> (gain / weightSum);
                    for (int ch = 0; ch < activeOutChannels; ++ch)
                        buffer.addSample (ch, outputStart + i, accum[ch] * scale);
                }

                stretchState.timelineSourcePos = wrapSourcePosition (stretchState.timelineSourcePos + timelineStep);
            }

            stretchState.sourcePtr = clip.source.get();
            stretchState.startBeat = clip.startBeat;
            stretchState.lastEndBeat = activeStart + frameCount * shared.plan.beatsPerSample;
            stretchState.activeWarpMode = clip.warpMode;
            stretchState.reverse = clip.reverse;
        }
    }
}

// ======================================================= AudioPreviewSource

AudioPreviewSource::AudioPreviewSource()
    : juce::AudioProcessor (BusesProperties().withOutput ("Out", juce::AudioChannelSet::stereo(), true))
{
}

void AudioPreviewSource::play (std::shared_ptr<const AudioFileData> source,
                               double startPositionSeconds)
{
    const bool sourceIsValid = source != nullptr && source->samples != nullptr;
    {
        const juce::SpinLock::ScopedLockType lock (sourceLock);
        pendingSource = std::move (source);
        ++pendingVersion;
    }
    const double position = std::max (0.0, startPositionSeconds);
    requestedPositionSeconds.store (position);
    positionRequestVersion.fetch_add (1);
    playheadSeconds.store (position);
    hasSource.store (sourceIsValid);
    playing.store (sourceIsValid);
}

void AudioPreviewSource::pause()
{
    playing.store (false);
}

void AudioPreviewSource::resume()
{
    if (hasSource.load())
        playing.store (true);
}

void AudioPreviewSource::seek (double positionSeconds)
{
    const double position = std::max (0.0, positionSeconds);
    requestedPositionSeconds.store (position);
    positionRequestVersion.fetch_add (1);
}

void AudioPreviewSource::stop()
{
    playing.store (false);
    hasSource.store (false);
    requestedPositionSeconds.store (0.0);
    playheadSeconds.store (0.0);
    positionRequestVersion.fetch_add (1);
    const juce::SpinLock::ScopedLockType lock (sourceLock);
    pendingSource.reset();
    ++pendingVersion;
}

void AudioPreviewSource::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    buffer.clear();
    {
        const juce::SpinLock::ScopedTryLockType lock (sourceLock);
        if (lock.isLocked() && pendingVersion != localVersion)
        {
            std::swap (localSource, pendingSource);
            localVersion = pendingVersion;
            positionSamples = 0.0;
            playheadSeconds.store (0.0);
        }
    }

    if (localSource == nullptr || localSource->samples == nullptr
        || localSource->sampleRate <= 0.0 || getSampleRate() <= 0.0)
        return;

    const auto& samples = *localSource->samples;
    const auto requestedVersion = positionRequestVersion.load();
    if (requestedVersion != localPositionRequestVersion)
    {
        const double requestedPosition = requestedPositionSeconds.load();
        positionSamples = std::clamp (requestedPosition * localSource->sampleRate,
                                      0.0, static_cast<double> (samples.getNumSamples()));
        localPositionRequestVersion = requestedVersion;
        appliedPositionRequestVersion.store (requestedVersion);
        playheadSeconds.store (requestedPosition);
    }
    if (! playing.load())
        return;

    const double sourceStep = localSource->sampleRate / getSampleRate();
    const float gainStep = (targetGain.load() - currentGain) / static_cast<float> (std::max (1, buffer.getNumSamples()));
    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        currentGain += gainStep;
        const int firstIndex = static_cast<int> (positionSamples);
        if (firstIndex >= samples.getNumSamples())
        {
            positionSamples = samples.getNumSamples();
            playheadSeconds.store (localSource->durationSeconds);
            playing.store (false);
            break;
        }

        const int secondIndex = std::min (firstIndex + 1, samples.getNumSamples() - 1);
        const float fraction = static_cast<float> (positionSamples - firstIndex);
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            const int sourceChannel = std::min (channel, samples.getNumChannels() - 1);
            const float first = samples.getSample (sourceChannel, firstIndex);
            const float second = samples.getSample (sourceChannel, secondIndex);
            buffer.setSample (channel, i, (first + (second - first) * fraction) * currentGain);
        }
        positionSamples += sourceStep;
    }
    playheadSeconds.store (positionSamples / localSource->sampleRate);
}

// ======================================================= TrackMixer

class TrackAutomationProcessor final : public juce::AudioProcessor
{
public:
    explicit TrackAutomationProcessor (const BlockShared& state)
        : juce::AudioProcessor (BusesProperties()
                                    .withInput  ("In", juce::AudioChannelSet::stereo(), true)
                                    .withOutput ("Out", juce::AudioChannelSet::stereo(), true)),
          shared (state)
    {
    }

    struct DeviceBindingTarget
    {
        juce::String pluginIdentifier;
        juce::AudioProcessorGraph::Node::Ptr node;
        int deviceIndex = -1;
    };

    void setAutomation (const std::vector<roll::AutomationEnvelope>& envelopes,
                        const std::vector<DeviceBindingTarget>& devices)
    {
        const juce::CriticalSection::ScopedLockType processorLock (getCallbackLock());
        std::vector<Binding> bindings;
        std::vector<BypassBinding> bypassBindings;
        for (const auto& envelope : envelopes)
        {
            if (envelope.target.type != roll::AutomationParameterType::PluginParameter
                && envelope.target.type != roll::AutomationParameterType::DeviceOn)
                continue;

            const auto device = std::find_if (devices.begin(), devices.end(),
                [&envelope] (const auto& item)
                {
                    return item.pluginIdentifier == juce::String (envelope.target.pluginIdentifier)
                        && (envelope.target.deviceIndex < 0
                            || item.deviceIndex == envelope.target.deviceIndex);
                });
            if (device == devices.end() || device->node == nullptr)
                continue;

            if (envelope.target.type == roll::AutomationParameterType::DeviceOn)
            {
                bool manualBypassed = device->node->isBypassed();
                bool manualBypassCaptured = false;
                if (const auto current = std::find_if (localBypassBindings.begin(), localBypassBindings.end(),
                        [&device] (const auto& binding) { return binding.node == device->node; });
                    current != localBypassBindings.end())
                {
                    manualBypassed = current->manualBypassed;
                    manualBypassCaptured = current->manualBypassCaptured;
                }
                bypassBindings.push_back ({ device->node, envelope, device->deviceIndex,
                                            manualBypassed, manualBypassCaptured });
                continue;
            }

            auto* processor = device->node->getProcessor();
            if (processor == nullptr)
                continue;
            const juce::ScopedLock pluginCallbackLock (processor->getCallbackLock());
            int index = 0, matchedParameterIndex = -1;
            juce::AudioProcessorParameter* match = nullptr;
            for (auto* candidate : processor->getParameters())
            {
                if (candidate == nullptr || ! candidate->isAutomatable())
                {
                    ++index;
                    continue;
                }
                const auto parameterId = canonicalParameterId (candidate, index);
                if ((! envelope.target.parameterId.empty()
                     && parameterId
                        == juce::String::fromUTF8 (envelope.target.parameterId.c_str()))
                    || (envelope.target.parameterId.empty() && index == envelope.target.parameterIndex))
                {
                    match = candidate;
                    matchedParameterIndex = index;
                    break;
                }
                ++index;
            }
            if (match != nullptr)
            {
                float manualValue = match->getValue();
                bool manualValueCaptured = false;
                if (const auto current = std::find_if (localBindings.begin(), localBindings.end(),
                        [match] (const auto& binding) { return binding.parameter == match; });
                    current != localBindings.end())
                {
                    manualValue = current->manualValue;
                    manualValueCaptured = current->manualValueCaptured;
                }
                bindings.push_back ({ processor, match, envelope, device->deviceIndex,
                                      matchedParameterIndex, manualValue, manualValueCaptured });
            }
        }

        const juce::SpinLock::ScopedLockType lock (bindingLock);
        pendingBindings.swap (bindings);
        pendingBypassBindings.swap (bypassBindings);
        ++pendingVersion;
    }

    void clearBindings()
    {
        const juce::ScopedLock processorLock (getCallbackLock());
        const juce::SpinLock::ScopedLockType lock (bindingLock);
        pendingBindings.clear();
        localBindings.clear();
        pendingBypassBindings.clear();
        localBypassBindings.clear();
        ++pendingVersion;
        localVersion = pendingVersion;
        wasPlaying = false;
        needsRestore = false;
    }

    void setManualBypassState (int deviceIndex, bool bypassed)
    {
        const juce::SpinLock::ScopedLockType lock (bindingLock);
        for (auto& binding : pendingBypassBindings)
            if (binding.deviceIndex == deviceIndex)
            {
                binding.manualBypassed = bypassed;
                binding.manualBypassCaptured = true;
            }
        for (auto& binding : localBypassBindings)
            if (binding.deviceIndex == deviceIndex)
            {
                binding.manualBypassed = bypassed;
                binding.manualBypassCaptured = true;
            }
    }

    void setManualOverride (int deviceIndex, int parameterIndex, bool enabled)
    {
        const auto key = overrideKey (deviceIndex, parameterIndex);
        if (enabled)
            manualOverride.store (key, std::memory_order_release);
        else
        {
            auto expected = key;
            manualOverride.compare_exchange_strong (expected, 0, std::memory_order_acq_rel);
        }
    }

    const juce::String getName() const override { return "Track Automation"; }
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override
    {
        {
            const juce::SpinLock::ScopedTryLockType lock (bindingLock);
            if (lock.isLocked() && pendingVersion != localVersion)
            {
                localBindings.swap (pendingBindings);
                localBypassBindings.swap (pendingBypassBindings);
                localVersion = pendingVersion;
            }
        }

        const bool playing = shared.playing && shared.plan.count > 0;
        if (! playing)
        {
            if (wasPlaying)
                needsRestore = true;
            if (needsRestore)
            {
                bool restored = true;
                for (auto& binding : localBindings)
                {
                    const juce::CriticalSection::ScopedTryLockType processorLock (
                        binding.processor->getCallbackLock());
                    if (! processorLock.isLocked())
                    {
                        restored = false;
                        continue;
                    }
                    if (isManuallyOverridden (binding))
                    {
                        binding.manualValue = binding.parameter->getValue();
                        binding.manualValueCaptured = true;
                        continue;
                    }
                    binding.parameter->setValue (binding.manualValueCaptured
                        ? binding.manualValue
                        : static_cast<float> (binding.envelope.target.currentValue));
                }
                for (const auto& binding : localBypassBindings)
                {
                    if (binding.node == nullptr)
                        continue;
                    const bool targetBypassed = binding.manualBypassCaptured
                        ? binding.manualBypassed
                        : (binding.envelope.target.currentValue < 0.5);
                    if (binding.node->isBypassed() != targetBypassed)
                        binding.node->setBypassed (targetBypassed);
                }
                needsRestore = ! restored;
            }
            wasPlaying = false;
            return;
        }

        if (! wasPlaying)
        {
            for (auto& binding : localBindings)
                binding.manualValueCaptured = false;
            for (auto& binding : localBypassBindings)
                binding.manualBypassCaptured = false;
        }
        wasPlaying = true;
        needsRestore = false;
        double activeBeat = 0.0;
        bool hasActiveBeat = false;
        for (int segmentIndex = 0; segmentIndex < shared.plan.count; ++segmentIndex)
        {
            const auto& segment = shared.plan.seg[segmentIndex];
            if (segment.samples <= 0)
                continue;
            activeBeat = segment.a;
            hasActiveBeat = true;
            break;
        }

        if (hasActiveBeat)
        {
            for (auto& binding : localBypassBindings)
            {
                if (binding.node == nullptr)
                    continue;
                if (! binding.manualBypassCaptured)
                {
                    binding.manualBypassed = binding.node->isBypassed();
                    binding.manualBypassCaptured = true;
                }
                const bool active = roll::automationValueAt (
                    binding.envelope, activeBeat, binding.envelope.target.currentValue) >= 0.5;
                const bool targetBypassed = ! active;
                if (binding.node->isBypassed() != targetBypassed)
                    binding.node->setBypassed (targetBypassed);
            }
        }

        for (auto& binding : localBindings)
        {
            if (isManuallyOverridden (binding))
                continue;
            const juce::CriticalSection::ScopedTryLockType processorLock (
                binding.processor->getCallbackLock());
            if (processorLock.isLocked())
            {
                if (! binding.manualValueCaptured)
                {
                    binding.manualValue = binding.parameter->getValue();
                    binding.manualValueCaptured = true;
                }
                if (hasActiveBeat)
                    binding.parameter->setValue (static_cast<float> (
                        roll::automationValueAt (
                            binding.envelope, activeBeat, binding.envelope.target.currentValue)));
            }
        }
    }

    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    double getTailLengthSeconds() const override { return 0.0; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

private:
    struct Binding
    {
        juce::AudioProcessor* processor = nullptr;
        juce::AudioProcessorParameter* parameter = nullptr;
        roll::AutomationEnvelope envelope;
        int deviceIndex = -1;
        int parameterIndex = -1;
        float manualValue = 0.0f;
        bool manualValueCaptured = false;
    };

    struct BypassBinding
    {
        juce::AudioProcessorGraph::Node::Ptr node;
        roll::AutomationEnvelope envelope;
        int deviceIndex = -1;
        bool manualBypassed = false;
        bool manualBypassCaptured = false;
    };

    static std::uint64_t overrideKey (int deviceIndex, int parameterIndex)
    {
        return (static_cast<std::uint64_t> (static_cast<std::uint32_t> (deviceIndex + 1)) << 32)
             | static_cast<std::uint32_t> (parameterIndex + 1);
    }

    bool isManuallyOverridden (const Binding& binding) const
    {
        const int targetIndex = binding.parameterIndex >= 0
            ? binding.parameterIndex : binding.envelope.target.parameterIndex;
        return manualOverride.load (std::memory_order_acquire)
            == overrideKey (binding.deviceIndex, targetIndex);
    }

    const BlockShared& shared;
    juce::SpinLock bindingLock;
    std::vector<Binding> pendingBindings, localBindings;
    std::vector<BypassBinding> pendingBypassBindings, localBypassBindings;
    std::uint64_t pendingVersion = 0, localVersion = 0;
    std::atomic<std::uint64_t> manualOverride { 0 };
    bool wasPlaying = false, needsRestore = false;
};

TrackMixer::TrackMixer (const BlockShared& state)
    : juce::AudioProcessor (BusesProperties()
                                .withInput  ("In",  juce::AudioChannelSet::stereo(), true)
                                .withOutput ("Out", juce::AudioChannelSet::stereo(), true)),
      shared (state)
{
}

void TrackMixer::set (float gain, float pan, bool muted, bool controlMuted)
{
    targetGain.store (gain);
    targetPan.store (pan);
    mute.store (muted);
    controlMute.store (controlMuted);
    liveGainValue.store (gain, std::memory_order_relaxed);
    livePanValue.store (pan, std::memory_order_relaxed);
    liveMuteValue.store (controlMuted, std::memory_order_relaxed);
}

void TrackMixer::setAutomation (const std::vector<roll::AutomationEnvelope>& automation)
{
    const juce::SpinLock::ScopedLockType lock (automationLock);
    pendingAutomation = automation;
    ++pendingAutomationVersion;
}

void TrackMixer::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    {
        const juce::SpinLock::ScopedTryLockType lock (automationLock);
        if (lock.isLocked() && pendingAutomationVersion != localAutomationVersion)
        {
            localAutomation.swap (pendingAutomation);
            localAutomationVersion = pendingAutomationVersion;
        }
    }

    const int n = buffer.getNumSamples();
    const float target = mute.load() ? 0.0f : targetGain.load();
    const float pan = juce::jlimit (-1.0f, 1.0f, targetPan.load());
    const auto findEnvelope = [this] (roll::AutomationParameterType type) -> const roll::AutomationEnvelope*
    {
        const auto found = std::find_if (localAutomation.begin(), localAutomation.end(),
            [type] (const auto& envelope) { return envelope.target.type == type; });
        return found == localAutomation.end() ? nullptr : &*found;
    };
    const auto* volumeEnvelope = findEnvelope (roll::AutomationParameterType::Volume);
    const auto* panEnvelope = findEnvelope (roll::AutomationParameterType::Pan);
    const auto* muteEnvelope = findEnvelope (roll::AutomationParameterType::Mute);
    const bool hasMixerAutomation = shared.playing && shared.plan.count > 0
        && (volumeEnvelope != nullptr || panEnvelope != nullptr || muteEnvelope != nullptr);
    float peakNow = 0.0f;
    float peakLeftNow = 0.0f, peakRightNow = 0.0f;
    double sumSquares = 0.0;
    std::size_t sampleCount = 0;
    std::array<double, 2> channelSumSquares {};
    std::array<std::size_t, 2> channelSampleCounts {};

    if (hasMixerAutomation)
    {
        float liveGain = targetGain.load();
        float livePan = pan;
        bool liveMute = controlMute.load();
        for (int i = 0; i < n; ++i)
        {
            double beat = 0.0;
            bool hasBeat = false;
            for (int segmentIndex = 0; segmentIndex < shared.plan.count; ++segmentIndex)
            {
                const auto& segment = shared.plan.seg[segmentIndex];
                if (i >= segment.offset && i < segment.offset + segment.samples)
                {
                    beat = segment.a + static_cast<double> (i - segment.offset) * shared.plan.beatsPerSample;
                    hasBeat = true;
                    break;
                }
            }

            const float automatedGain = hasBeat && volumeEnvelope != nullptr
                ? static_cast<float> (roll::automationValueAt (*volumeEnvelope, beat, targetGain.load()))
                : targetGain.load();
            const float automatedPan = hasBeat && panEnvelope != nullptr
                ? static_cast<float> (roll::automationValueAt (*panEnvelope, beat, pan))
                : pan;
            const bool envelopeMuted = hasBeat && muteEnvelope != nullptr
                && roll::automationValueAt (*muteEnvelope, beat, 0.0) >= 0.5;
            const bool automatedMute = mute.load() || envelopeMuted;
            liveGain = automatedGain;
            livePan = automatedPan;
            liveMute = controlMute.load() || envelopeMuted;
            const float gain = automatedMute ? 0.0f : automatedGain;
            const float left = automatedPan > 0.0f ? 1.0f - automatedPan : 1.0f;
            const float right = automatedPan < 0.0f ? 1.0f + automatedPan : 1.0f;

            for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            {
                const float side = channel == 0 ? left : right;
                auto* samples = buffer.getWritePointer (channel);
                samples[i] *= gain * side;
                const float level = std::abs (samples[i]);
                peakNow = std::max (peakNow, level);
                if (channel == 0)
                    peakLeftNow = std::max (peakLeftNow, level);
                else if (channel == 1)
                    peakRightNow = std::max (peakRightNow, level);
                sumSquares += static_cast<double> (samples[i]) * samples[i];
                ++sampleCount;
                const auto meterChannel = static_cast<std::size_t> (std::min (channel, 1));
                channelSumSquares[meterChannel] += static_cast<double> (samples[i]) * samples[i];
                ++channelSampleCounts[meterChannel];
            }
        }
        liveGainValue.store (liveGain, std::memory_order_relaxed);
        livePanValue.store (livePan, std::memory_order_relaxed);
        liveMuteValue.store (liveMute, std::memory_order_relaxed);
        currentGain = target;
        updateMeters (peakNow, peakLeftNow, peakRightNow, sumSquares, sampleCount,
                      channelSumSquares, channelSampleCounts, buffer.getNumChannels(), n);
        return;
    }

    const float gl = pan > 0.0f ? 1.0f - pan : 1.0f;
    const float gr = pan < 0.0f ? 1.0f + pan : 1.0f;

    const float start = currentGain;
    const float step = (target - start) / static_cast<float> (std::max (1, n));
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        auto* data = buffer.getWritePointer (ch);
        const float side = (ch == 0) ? gl : gr;
        float g = start;
        for (int i = 0; i < n; ++i)
        {
            g += step;
            data[i] *= g * side;
            const float level = std::abs (data[i]);
            peakNow = std::max (peakNow, level);
            if (ch == 0)
                peakLeftNow = std::max (peakLeftNow, level);
            else if (ch == 1)
                peakRightNow = std::max (peakRightNow, level);
            sumSquares += static_cast<double> (data[i]) * data[i];
            ++sampleCount;
            const auto meterChannel = static_cast<std::size_t> (std::min (ch, 1));
            channelSumSquares[meterChannel] += static_cast<double> (data[i]) * data[i];
            ++channelSampleCounts[meterChannel];
        }
    }
    currentGain = target;
    liveGainValue.store (targetGain.load(), std::memory_order_relaxed);
    livePanValue.store (pan, std::memory_order_relaxed);
    liveMuteValue.store (controlMute.load(), std::memory_order_relaxed);
    updateMeters (peakNow, peakLeftNow, peakRightNow, sumSquares, sampleCount,
                  channelSumSquares, channelSampleCounts, buffer.getNumChannels(), n);
}

void TrackMixer::updateMeters (float peakNow, float peakLeftNow, float peakRightNow,
                               double sumSquares, std::size_t sampleCount,
                               const std::array<double, 2>& channelSumSquares,
                               const std::array<std::size_t, 2>& channelSampleCounts,
                               int numChannels, int numSamples)
{
    const double sampleRate = getSampleRate();
    const float decay = (sampleRate > 0.0 && numSamples > 0)
        ? std::exp (-static_cast<float> (numSamples) / static_cast<float> (sampleRate * 0.055))
        : 0.92f;
    const auto decayMeter = [decay] (float currentNow, std::atomic<float>& targetLevel)
    {
        const float decayed = std::max (currentNow, targetLevel.load (std::memory_order_relaxed) * decay);
        targetLevel.store (decayed < 1.0e-6f ? 0.0f : decayed, std::memory_order_relaxed);
    };

    if (numChannels == 1)
        peakRightNow = peakLeftNow;
    decayMeter (peakNow, peakLevel);
    decayMeter (peakLeftNow, peakLeftLevel);
    decayMeter (peakRightNow, peakRightLevel);

    const float rmsNow = sampleCount > 0
        ? static_cast<float> (std::sqrt (sumSquares / static_cast<double> (sampleCount))) : 0.0f;
    decayMeter (rmsNow, rmsLevel);
    const auto channelRms = [&] (std::size_t channel)
    {
        const auto count = channelSampleCounts[channel];
        return count > 0 ? static_cast<float> (std::sqrt (
            channelSumSquares[channel] / static_cast<double> (count))) : 0.0f;
    };
    const float leftRms = channelRms (0);
    const float rightRms = numChannels == 1 ? leftRms : channelRms (1);
    decayMeter (leftRms, rmsLeftLevel);
    decayMeter (rightRms, rmsRightLevel);
}

void TrackMixer::resetPeak()
{
    peakLevel.store (0.0f, std::memory_order_relaxed);
    peakLeftLevel.store (0.0f, std::memory_order_relaxed);
    peakRightLevel.store (0.0f, std::memory_order_relaxed);
    rmsLevel.store (0.0f, std::memory_order_relaxed);
    rmsLeftLevel.store (0.0f, std::memory_order_relaxed);
    rmsRightLevel.store (0.0f, std::memory_order_relaxed);
}

// ======================================================= SequencerGraph

class SequencerGraph::TransportPlayHead final : public juce::AudioPlayHead
{
public:
    explicit TransportPlayHead (const SequencerGraph& graphIn) : graph (graphIn) {}

    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo position;
        const auto transportBpm = graph.bpm.load (std::memory_order_relaxed);
        const auto ppq = graph.playHeadPosition.load (std::memory_order_relaxed);
        const auto sampleRate = graph.getSampleRate();
        const auto timeSeconds = transportBpm > 0.0 ? ppq * 60.0 / transportBpm : 0.0;
        position.setTimeInSamples (static_cast<std::int64_t> (
            std::llround (timeSeconds * sampleRate)));
        position.setTimeInSeconds (timeSeconds);
        position.setBpm (transportBpm);
        juce::AudioPlayHead::TimeSignature signature;
        position.setTimeSignature (signature);
        position.setPpqPosition (ppq);
        const auto barStart = std::floor (ppq / 4.0) * 4.0;
        position.setPpqPositionOfLastBarStart (barStart);
        position.setBarCount (static_cast<std::int64_t> (std::floor (ppq / 4.0)));
        position.setIsPlaying (graph.playing.load (std::memory_order_relaxed));
        const bool looping = graph.loopEnabled.load (std::memory_order_relaxed);
        position.setIsLooping (looping);
        if (looping)
        {
            juce::AudioPlayHead::LoopPoints loop;
            loop.ppqStart = graph.loopStart.load (std::memory_order_relaxed);
            loop.ppqEnd = graph.loopEnd.load (std::memory_order_relaxed);
            position.setLoopPoints (loop);
        }
        return position;
    }

private:
    const SequencerGraph& graph;
};

SequencerGraph::SequencerGraph()
    : transportPlayHead (std::make_unique<TransportPlayHead> (*this))
{
    setPlayHead (transportPlayHead.get());
    for (auto& sample : visualizationLeft)
        sample.store (0.0f, std::memory_order_relaxed);
    for (auto& sample : visualizationRight)
        sample.store (0.0f, std::memory_order_relaxed);
}

SequencerGraph::~SequencerGraph()
{
    setPlayHead (nullptr);
}

void SequencerGraph::publishVisualizationSamples (const juce::AudioBuffer<float>& buffer) noexcept
{
    const int channelCount = buffer.getNumChannels();
    const int sampleCount = buffer.getNumSamples();
    if (channelCount <= 0 || sampleCount <= 0)
        return;

    visualizationSequence.fetch_add (1, std::memory_order_acq_rel);
    auto writePosition = visualizationWritePosition.load (std::memory_order_relaxed);
    const auto* left = buffer.getReadPointer (0);
    const auto* right = buffer.getReadPointer (std::min (1, channelCount - 1));
    for (int sample = 0; sample < sampleCount; ++sample)
    {
        visualizationLeft[static_cast<std::size_t> (writePosition)].store (left[sample],
                                                                           std::memory_order_relaxed);
        visualizationRight[static_cast<std::size_t> (writePosition)].store (right[sample],
                                                                            std::memory_order_relaxed);
        writePosition = (writePosition + 1) % visualizationSampleCount;
    }
    visualizationWritePosition.store (writePosition, std::memory_order_relaxed);
    const auto sampleRate = getSampleRate();
    if (sampleRate > 0.0)
        visualizationSampleRate.store (sampleRate, std::memory_order_relaxed);
    visualizationSequence.fetch_add (1, std::memory_order_release);
}

bool SequencerGraph::copyVisualizationSamples (
    std::array<float, visualizationSampleCount>& left,
    std::array<float, visualizationSampleCount>& right,
    double& sampleRate) const noexcept
{
    for (int attempt = 0; attempt < 3; ++attempt)
    {
        const auto before = visualizationSequence.load (std::memory_order_acquire);
        if ((before & 1U) != 0)
            continue;

        const int writePosition = visualizationWritePosition.load (std::memory_order_relaxed);
        for (int sample = 0; sample < visualizationSampleCount; ++sample)
        {
            const auto index = static_cast<std::size_t> (
                (writePosition + sample) % visualizationSampleCount);
            left[static_cast<std::size_t> (sample)] =
                visualizationLeft[index].load (std::memory_order_relaxed);
            right[static_cast<std::size_t> (sample)] =
                visualizationRight[index].load (std::memory_order_relaxed);
        }

        const auto after = visualizationSequence.load (std::memory_order_acquire);
        if (before == after)
        {
            sampleRate = visualizationSampleRate.load (std::memory_order_relaxed);
            return true;
        }
    }
    return false;
}

class FeedbackDelayBuffer
{
public:
    static constexpr int capacity = 16384;

    void beginBlock (int samples) noexcept
    {
        readIndex = 1 - readIndex;
        writeIndex = 1 - readIndex;
        sampleCount = std::clamp (samples, 0, capacity);
        for (auto& channel : buffers[writeIndex])
            std::fill_n (channel.begin(), sampleCount, 0.0f);
    }

    float read (int channel, int sample) const noexcept
    {
        return channel < 2 && sample < sampleCount
            ? buffers[readIndex][static_cast<std::size_t> (channel)]
                             [static_cast<std::size_t> (sample)]
            : 0.0f;
    }

    void writeSample (int channel, int sample, float value) noexcept
    {
        if (channel < 2 && sample < sampleCount)
            buffers[writeIndex][static_cast<std::size_t> (channel)]
                                [static_cast<std::size_t> (sample)] = value;
    }

    void write (const juce::AudioBuffer<float>& source, float gain) noexcept
    {
        if (source.getNumChannels() == 0)
            return;
        const int count = std::min (sampleCount, source.getNumSamples());
        for (int channel = 0; channel < 2; ++channel)
        {
            const auto* input = source.getReadPointer (
                std::min (channel, source.getNumChannels() - 1));
            auto& destination = buffers[writeIndex][static_cast<std::size_t> (channel)];
            for (int sample = 0; sample < count; ++sample)
                destination[static_cast<std::size_t> (sample)] = input[sample] * gain;
        }
    }

private:
    std::array<std::array<std::vector<float>, 2>, 2> buffers {
        std::array<std::vector<float>, 2> { std::vector<float> (capacity),
                                            std::vector<float> (capacity) },
        std::array<std::vector<float>, 2> { std::vector<float> (capacity),
                                            std::vector<float> (capacity) }
    };
    int readIndex = 0, writeIndex = 1, sampleCount = 0;
};

namespace
{
void advanceFeedbackBuffers (
    const std::atomic<std::shared_ptr<const std::vector<std::shared_ptr<FeedbackDelayBuffer>>>>& buffers,
    int sampleCount)
{
    const auto activeBuffers = buffers.load (std::memory_order_acquire);
    if (activeBuffers != nullptr)
        for (const auto& buffer : *activeBuffers)
            if (buffer != nullptr)
                buffer->beginBlock (sampleCount);
}
}

void SequencerGraph::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    const auto blockStart = std::chrono::steady_clock::now();
    shared.flush = false;
    const bool nowPlaying = playing.load();

    if (wasPlaying && ! nowPlaying) shared.flush = true;                      // Pause: release notes.
    wasPlaying = nowPlaying;

    if (rewindRequested.exchange (false)) { shared.flush = true; clock.setPosition (0.0); }
    if (seekRequested.exchange (false))   { shared.flush = true; clock.setPosition (seekTarget.load()); }

    playHeadPosition.store (clock.position(), std::memory_order_relaxed);
    shared.plan.count = 0;
    shared.plan.numSamples = buffer.getNumSamples();
    shared.playing = nowPlaying;

    if (nowPlaying)
    {
        roll::TransportSettings t;
        t.bpm = bpm.load();
        t.loop = loopEnabled.load();
        t.loopStart = loopStart.load();
        t.loopEnd = loopEnd.load();
        clock.plan (t, getSampleRate(), buffer.getNumSamples(), shared.plan);
    }

    positionAtomic = clock.position();
    advanceFeedbackBuffers (feedbackBuffers, buffer.getNumSamples());
    juce::AudioProcessorGraph::processBlock (buffer, midi);

    const double sampleRate = getSampleRate();
    if (! metronomeEnabled.load (std::memory_order_relaxed)
        || sampleRate <= 0.0 || buffer.getNumChannels() == 0)
    {
        clickSamplesRemaining = 0;
        freeMetronomeBeatPhase = 1.0;
        freeMetronomeBeatNumber = 0;
    }
    else if (nowPlaying)
    {
        freeMetronomeBeatPhase = 1.0;
        int cursor = 0;
        const auto startClick = [this, sampleRate] (bool accentedBeat)
        {
            clickSamplesRemaining = std::max (1, static_cast<int> (sampleRate * 0.012));
            clickPhase = 0.0;
            clickPhaseStep = juce::MathConstants<double>::twoPi
                * (accentedBeat ? 1500.0 : 1000.0) / sampleRate;
            clickEnvelope = metronomeGain.load (std::memory_order_relaxed)
                * (accentedBeat ? 0.9f : 0.65f);
            clickEnvelopeDecay = static_cast<float> (std::exp (-1.0 / (sampleRate * 0.0025)));
        };
        const auto renderUntil = [this, &buffer, &cursor] (int end)
        {
            end = std::clamp (end, cursor, buffer.getNumSamples());
            for (; cursor < end; ++cursor)
            {
                if (clickSamplesRemaining <= 0)
                    continue;

                const float sample = clickEnvelope * static_cast<float> (std::sin (clickPhase));
                for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
                    buffer.addSample (channel, cursor, sample);

                clickPhase += clickPhaseStep;
                clickEnvelope *= clickEnvelopeDecay;
                --clickSamplesRemaining;
            }
        };

        constexpr double beatEpsilon = 1.0e-9;
        for (int segmentIndex = 0; segmentIndex < shared.plan.count; ++segmentIndex)
        {
            const auto& segment = shared.plan.seg[segmentIndex];
            if (segment.samples <= 0)
                continue;

            for (double beat = std::ceil (segment.a - beatEpsilon);
                 beat < segment.b - beatEpsilon;
                 beat += 1.0)
            {
                const int offset = std::clamp (
                    segment.offset + static_cast<int> (std::lround (
                        (beat - segment.a) / shared.plan.beatsPerSample)),
                    cursor, buffer.getNumSamples());
                renderUntil (offset);

                const auto beatNumber = static_cast<std::int64_t> (std::llround (beat));
                startClick (beatNumber % 4 == 0);
            }
        }
        renderUntil (buffer.getNumSamples());
    }
    else
    {
        const double beatsPerSample = std::clamp (bpm.load (std::memory_order_relaxed), 20.0, 999.0)
                                    / (60.0 * sampleRate);
        for (int sampleIndex = 0; sampleIndex < buffer.getNumSamples(); ++sampleIndex)
        {
            if (freeMetronomeBeatPhase >= 1.0)
            {
                const bool accentedBeat = freeMetronomeBeatNumber % 4 == 0;
                clickSamplesRemaining = std::max (1, static_cast<int> (sampleRate * 0.012));
                clickPhase = 0.0;
                clickPhaseStep = juce::MathConstants<double>::twoPi
                    * (accentedBeat ? 1500.0 : 1000.0) / sampleRate;
                clickEnvelope = metronomeGain.load (std::memory_order_relaxed)
                    * (accentedBeat ? 0.9f : 0.65f);
                clickEnvelopeDecay = static_cast<float> (std::exp (-1.0 / (sampleRate * 0.0025)));
                freeMetronomeBeatPhase -= 1.0;
                ++freeMetronomeBeatNumber;
            }

            if (clickSamplesRemaining > 0)
            {
                const float clickSample = clickEnvelope * static_cast<float> (std::sin (clickPhase));
                for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
                    buffer.addSample (channel, sampleIndex, clickSample);

                clickPhase += clickPhaseStep;
                clickEnvelope *= clickEnvelopeDecay;
                --clickSamplesRemaining;
            }
            freeMetronomeBeatPhase += beatsPerSample;
        }
    }

    publishVisualizationSamples (buffer);

    if (sampleRate > 0.0 && buffer.getNumSamples() > 0)
    {
        const double blockDuration = static_cast<double> (buffer.getNumSamples()) / sampleRate;
        const double elapsed = std::chrono::duration<double> (std::chrono::steady_clock::now() - blockStart).count();
        const double current = std::clamp (elapsed / blockDuration, 0.0, 4.0);
        const double alpha = std::clamp (blockDuration, 0.0, 1.0);
        const double average = audioCpuAverageValue.load (std::memory_order_relaxed);
        audioCpuCurrentValue.store (current, std::memory_order_relaxed);
        audioCpuAverageValue.store (average + alpha * (current - average), std::memory_order_relaxed);
    }
}

// ======================================================= PassThroughProcessor (Master Bus In)

class PassThroughProcessor : public juce::AudioProcessor
{
public:
    explicit PassThroughProcessor (bool isReturnBus = false)
        : juce::AudioProcessor (BusesProperties()
                                    .withInput  ("In",  juce::AudioChannelSet::stereo(), true)
                                    .withOutput ("Out", juce::AudioChannelSet::stereo(), true)),
          returnBus (isReturnBus) {}

    void setFeedbackInputs (
        std::shared_ptr<const std::vector<std::shared_ptr<FeedbackDelayBuffer>>> inputs)
    {
        feedbackInputs.store (std::move (inputs), std::memory_order_release);
    }

    const juce::String getName() const override { return returnBus ? "Return Bus In" : "Master Bus In"; }
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        if (! returnBus)
            return;

        const auto inputs = feedbackInputs.load (std::memory_order_acquire);
        if (inputs == nullptr || inputs->empty())
            return;
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            auto* destination = buffer.getWritePointer (channel);
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            {
                float value = destination[sample];
                for (const auto& input : *inputs)
                    if (input != nullptr)
                        value += input->read (channel, sample);
                destination[sample] = std::clamp (value, -4.0f, 4.0f);
            }
        }
    }
    using juce::AudioProcessor::processBlock;
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

private:
    bool returnBus = false;
    std::atomic<std::shared_ptr<const std::vector<std::shared_ptr<FeedbackDelayBuffer>>>>
        feedbackInputs;
};

class SendGainProcessor : public juce::AudioProcessor
{
public:
    SendGainProcessor (float initialGain, std::shared_ptr<FeedbackDelayBuffer> delayedInput,
                       const BlockShared& blockState)
        : juce::AudioProcessor (BusesProperties()
                                    .withInput  ("In",  juce::AudioChannelSet::stereo(), true)
                                    .withOutput ("Out", juce::AudioChannelSet::stereo(), true)),
          gain (initialGain), feedbackBuffer (std::move (delayedInput)), shared (blockState) {}

    void setGain (float value) { gain.store (value, std::memory_order_relaxed); }
    void setAutomation (std::shared_ptr<const roll::AutomationEnvelope> envelope)
    {
        automation.store (std::move (envelope), std::memory_order_release);
    }
    const juce::String getName() const override { return "Aux Send"; }
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        if (buffer.getNumChannels() == 0)
            return;
        const auto activeAutomation = automation.load (std::memory_order_acquire);
        const float baseGain = gain.load (std::memory_order_relaxed);
        if (activeAutomation == nullptr)
        {
            if (feedbackBuffer != nullptr)
            {
                feedbackBuffer->write (buffer, baseGain);
                buffer.clear();
                return;
            }
            buffer.applyGain (baseGain);
            return;
        }

        const bool playing = shared.playing && shared.plan.count > 0;
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            float amount = baseGain;
            if (playing)
                for (int segmentIndex = 0; segmentIndex < shared.plan.count; ++segmentIndex)
                {
                    const auto& segment = shared.plan.seg[segmentIndex];
                    if (sample >= segment.offset && sample < segment.offset + segment.samples)
                    {
                        const double beat = segment.a
                            + static_cast<double> (sample - segment.offset)
                                * shared.plan.beatsPerSample;
                        amount = static_cast<float> (roll::automationValueAt (
                            *activeAutomation, beat, baseGain));
                        break;
                    }
                }

            const int channelCount = feedbackBuffer != nullptr ? 2 : buffer.getNumChannels();
            for (int channel = 0; channel < channelCount; ++channel)
            {
                const int sourceChannel = std::min (channel, buffer.getNumChannels() - 1);
                const float value = buffer.getSample (sourceChannel, sample) * amount;
                if (feedbackBuffer != nullptr)
                    feedbackBuffer->writeSample (std::min (channel, 1), sample, value);
                else
                    buffer.setSample (channel, sample, value);
            }
        }
        if (feedbackBuffer != nullptr)
            buffer.clear();
    }
    using juce::AudioProcessor::processBlock;
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

private:
    std::atomic<float> gain { 0.0f };
    std::shared_ptr<FeedbackDelayBuffer> feedbackBuffer;
    const BlockShared& shared;
    std::atomic<std::shared_ptr<const roll::AutomationEnvelope>> automation;
};

class TrackRangeCaptureProcessor : public juce::AudioProcessor
{
public:
    TrackRangeCaptureProcessor()
        : juce::AudioProcessor (BusesProperties()
                                    .withInput  ("In",  juce::AudioChannelSet::stereo(), true)
                                    .withOutput ("Out", juce::AudioChannelSet::stereo(), true)) {}

    void setDestination (juce::AudioBuffer<float>* buffer)
    {
        destination = buffer;
        writePosition = 0;
    }

    int capturedSamples() const { return writePosition; }

    const juce::String getName() const override { return "Track Range Capture"; }
    void prepareToPlay (double, int) override {}
    void releaseResources() override { destination = nullptr; }
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        if (destination == nullptr || buffer.getNumChannels() == 0
            || writePosition >= destination->getNumSamples())
            return;

        const int count = std::min (buffer.getNumSamples(), destination->getNumSamples() - writePosition);
        for (int channel = 0; channel < destination->getNumChannels(); ++channel)
            destination->copyFrom (channel, writePosition, buffer,
                                   std::min (channel, buffer.getNumChannels() - 1), 0, count);
        writePosition += count;
    }
    using juce::AudioProcessor::processBlock;
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

private:
    juce::AudioBuffer<float>* destination = nullptr;
    int writePosition = 0;
};

// ======================================================= AudioEngine

AudioEngine::AudioEngine()
{
    formatManager.addFormat (std::make_unique<juce::VST3PluginFormat>());
    audioFormatManager.registerBasicFormats();

    seqGraph.setPlayConfigDetails (0, 2, 44100.0, 512);
    outputNode = seqGraph.addNode (std::make_unique<juce::AudioProcessorGraph::AudioGraphIOProcessor> (
                     juce::AudioProcessorGraph::AudioGraphIOProcessor::audioOutputNode));
    auto previewSource = std::make_unique<AudioPreviewSource>();
    previewSourcePtr = previewSource.get();
    previewNode = seqGraph.addNode (std::move (previewSource));
    for (int channel = 0; channel < 2; ++channel)
        seqGraph.addConnection ({ { previewNode->nodeID, channel }, { outputNode->nodeID, channel } });

    // Fixed Master track (ID 0)
    TrackNodes master;
    master.audioTrack = true;
    master.isMaster = true;
    auto busIn = std::make_unique<PassThroughProcessor>();
    master.source = seqGraph.addNode (std::move (busIn));
    auto automation = std::make_unique<TrackAutomationProcessor> (seqGraph.sharedBlock());
    master.automationProcessor = automation.get();
    master.automationNode = seqGraph.addNode (std::move (automation));
    auto mix = std::make_unique<TrackMixer> (seqGraph.sharedBlock());
    master.mixerPtr = mix.get();
    master.mixer = seqGraph.addNode (std::move (mix));
    tracks[masterTrackId] = std::move (master);
    rewireMaster();

    const auto settingsFile = audioDeviceSettingsFile();
    const auto savedSettings = settingsFile.existsAsFile()
        ? juce::XmlDocument::parse (settingsFile) : nullptr;
    if (settingsFile.existsAsFile() && savedSettings == nullptr)
        juce::Logger::writeToLog ("AudioEngine: Could not read audio device preferences.");

    const auto error = deviceManager.initialise (1, 2, savedSettings.get(), true);
    if (error.isNotEmpty())
        juce::Logger::writeToLog ("AudioEngine: " + error);
    deviceManager.addChangeListener (this);
    bool enabledDefaultInput = false;
    if (auto* device = deviceManager.getCurrentAudioDevice();
        device != nullptr && device->getInputChannelNames().size() > 0
        && device->getActiveInputChannels().countNumberOfSetBits() == 0)
    {
        juce::AudioDeviceManager::AudioDeviceSetup setup;
        deviceManager.getAudioDeviceSetup (setup);
        setup.inputChannels.setBit (0);
        if (device->getInputChannelNames().size() > 1)
            setup.inputChannels.setBit (1);
        const auto inputError = deviceManager.setAudioDeviceSetup (setup, true);
        if (inputError.isNotEmpty())
            juce::Logger::writeToLog ("AudioEngine: Could not enable the default audio input: "
                                      + inputError);
        else
            enabledDefaultInput = true;
    }
    if (enabledDefaultInput)
        saveAudioDeviceSettings();
    player.setProcessor (&seqGraph);
    deviceManager.addAudioCallback (&player);
}

AudioEngine::~AudioEngine()
{
    deviceManager.removeChangeListener (this);
    audioLoadPool.removeAllJobs (true, -1);
    previewSourcePtr->stop();
    deviceManager.removeAudioCallback (&player);
    player.setProcessor (nullptr);
    seqGraph.clear();
}

void AudioEngine::changeListenerCallback (juce::ChangeBroadcaster* source)
{
    if (source == &deviceManager)
        saveAudioDeviceSettings();
}

void AudioEngine::saveAudioDeviceSettings()
{
    const auto state = deviceManager.createStateXml();
    if (state == nullptr)
        return;

    if (! state->writeTo (audioDeviceSettingsFile()))
        juce::Logger::writeToLog ("AudioEngine: Could not save audio device preferences.");
}

AudioEngine::TrackNodes* AudioEngine::find (int trackId)
{
    auto it = tracks.find (trackId);
    return it == tracks.end() ? nullptr : &it->second;
}

const AudioEngine::TrackNodes* AudioEngine::find (int trackId) const
{
    auto it = tracks.find (trackId);
    return it == tracks.end() ? nullptr : &it->second;
}

juce::String AudioEngine::failedPluginName() const
{
    for (const auto& [trackId, track] : tracks)
    {
        juce::ignoreUnused (trackId);
        for (const auto& device : track.devices)
            if (const auto* plugin = dynamic_cast<const RemotePluginProcessor*> (
                    device.node->getProcessor());
                plugin != nullptr && plugin->hasFailed())
                return plugin->getName();
    }
    return {};
}

void AudioEngine::addTrack (int trackId, roll::TrackType type)
{
    if (find (trackId) != nullptr) return;

    TrackNodes t;
    t.audioTrack = type != roll::TrackType::Midi;
    t.isGroup = type == roll::TrackType::Group || type == roll::TrackType::Return;
    t.isReturn = type == roll::TrackType::Return;
    if (t.isGroup)
        t.source = seqGraph.addNode (std::make_unique<PassThroughProcessor> (t.isReturn));
    else if (type == roll::TrackType::Audio)
    {
        auto src = std::make_unique<TrackAudioSource> (seqGraph.sharedBlock());
        t.audioSourcePtr = src.get();
        t.source = seqGraph.addNode (std::move (src));
    }
    else
    {
        auto src = std::make_unique<TrackSource> (seqGraph.sharedBlock());
        t.sourcePtr = src.get();
        t.source = seqGraph.addNode (std::move (src));
    }
    if (! t.isGroup)
    {
        auto frozenSource = std::make_unique<TrackAudioSource> (seqGraph.sharedBlock());
        t.freezeSourcePtr = frozenSource.get();
        t.freezeSource = seqGraph.addNode (std::move (frozenSource));
    }

    auto automation = std::make_unique<TrackAutomationProcessor> (seqGraph.sharedBlock());
    t.automationProcessor = automation.get();
    t.automationNode = seqGraph.addNode (std::move (automation));
    auto mix = std::make_unique<TrackMixer> (seqGraph.sharedBlock());
    t.mixerPtr = mix.get();
    t.mixer = seqGraph.addNode (std::move (mix));

    tracks[trackId] = std::move (t);
    rewire (tracks[trackId]);
}

void AudioEngine::setTrackType (int trackId, roll::TrackType type)
{
    auto* track = find (trackId);
    if (track == nullptr || track->isMaster || track->isGroup
        || type == roll::TrackType::Group || type == roll::TrackType::Return)
        return;

    const bool audioTrack = type == roll::TrackType::Audio;
    if (track->audioTrack == audioTrack)
        return;

    clearConnectionsOf (track->source->nodeID);
    seqGraph.removeNode (track->source->nodeID);
    track->sourcePtr = nullptr;
    track->audioSourcePtr = nullptr;
    if (audioTrack)
    {
        auto source = std::make_unique<TrackAudioSource> (seqGraph.sharedBlock());
        track->audioSourcePtr = source.get();
        track->source = seqGraph.addNode (std::move (source));
    }
    else
    {
        auto source = std::make_unique<TrackSource> (seqGraph.sharedBlock());
        track->sourcePtr = source.get();
        track->source = seqGraph.addNode (std::move (source));
    }
    track->audioTrack = audioTrack;
    rewire (*track);
}

void AudioEngine::removeTrack (int trackId)
{
    if (trackId == masterTrackId) return;
    auto* t = find (trackId);
    if (t == nullptr) return;

    static_cast<TrackAutomationProcessor*> (t->automationProcessor)->clearBindings();
    for (auto& d : t->devices) seqGraph.removeNode (d.node->nodeID);
    for (auto& send : t->sendNodes)
        if (send.node != nullptr)
            seqGraph.removeNode (send.node->nodeID);
    seqGraph.removeNode (t->source->nodeID);
    if (t->freezeSource != nullptr)
        seqGraph.removeNode (t->freezeSource->nodeID);
    seqGraph.removeNode (t->automationNode->nodeID);
    seqGraph.removeNode (t->mixer->nodeID);
    tracks.erase (trackId);
    updateFeedbackInputs();
}

void AudioEngine::clearConnectionsOf (juce::AudioProcessorGraph::NodeID id)
{
    for (const auto& c : seqGraph.getConnections())
        if (c.source.nodeID == id || c.destination.nodeID == id)
            seqGraph.removeConnection (c);
}

void AudioEngine::clearOutputConnectionsOf (juce::AudioProcessorGraph::NodeID id)
{
    for (const auto& c : seqGraph.getConnections())
        if (c.source.nodeID == id)
            seqGraph.removeConnection (c);
}

void AudioEngine::rewireMaster()
{
    auto* m = find (masterTrackId);
    if (m == nullptr) return;

    clearOutputConnectionsOf (m->source->nodeID);
    clearConnectionsOf (m->automationNode->nodeID);
    clearConnectionsOf (m->mixer->nodeID);
    for (auto& d : m->devices) clearConnectionsOf (d.node->nodeID);
    std::vector<TrackAutomationProcessor::DeviceBindingTarget> devices;
    for (std::size_t i = 0; i < m->devices.size(); ++i)
        devices.push_back ({ m->devices[i].pluginIdentifier, m->devices[i].node,
                             static_cast<int> (i) });
    static_cast<TrackAutomationProcessor*> (m->automationProcessor)
        ->setAutomation (m->automation, devices);

    for (int ch = 0; ch < 2; ++ch)
        seqGraph.addConnection ({ { m->mixer->nodeID, ch }, { outputNode->nodeID, ch } });

    for (int ch = 0; ch < 2; ++ch)
        seqGraph.addConnection ({ { m->source->nodeID, ch }, { m->automationNode->nodeID, ch } });

    auto previous = m->automationNode;
    for (const auto& device : m->devices)
    {
        auto* processor = device.node->getProcessor();
        if (processor->getTotalNumInputChannels() <= 0
            || processor->getTotalNumOutputChannels() <= 0)
            continue;
        if (connectAudioChannels (seqGraph, previous, device.node))
            previous = device.node;
    }
    connectAudioChannels (seqGraph, previous, m->mixer);
    rewireChainSidechains();
}

// Signal chain: MIDI -> instrument -> effects or audio -> effects -> mixer -> Master / Ext. Out.
void AudioEngine::rewire (TrackNodes& t)
{
    if (t.isMaster)
    {
        rewireMaster();
        return;
    }

    for (auto& send : t.sendNodes)
        if (send.node != nullptr)
            seqGraph.removeNode (send.node->nodeID);
    t.sendNodes.clear();
    t.preMixerOutput = nullptr;

    if (t.isGroup)
        clearOutputConnectionsOf (t.source->nodeID);
    else
        clearConnectionsOf (t.source->nodeID);
    clearConnectionsOf (t.automationNode->nodeID);
    clearConnectionsOf (t.mixer->nodeID);
    if (t.freezeSource != nullptr)
        clearConnectionsOf (t.freezeSource->nodeID);
    for (auto& d : t.devices) clearConnectionsOf (d.node->nodeID);

    using AG = juce::AudioProcessorGraph;
    const int midi = AG::midiChannelIndex;
    std::vector<TrackAutomationProcessor::DeviceBindingTarget> devices;
    for (std::size_t i = 0; i < t.devices.size(); ++i)
        devices.push_back ({ t.devices[i].pluginIdentifier, t.devices[i].node,
                             static_cast<int> (i) });
    static_cast<TrackAutomationProcessor*> (t.automationProcessor)
        ->setAutomation (t.automation, devices);

    auto* master = find (masterTrackId);
    auto* parentGroup = t.parentGroupId != 0 ? find (t.parentGroupId) : nullptr;
    if (t.isReturn && master != nullptr)
    {
        for (int ch = 0; ch < 2; ++ch)
            seqGraph.addConnection ({ { t.mixer->nodeID, ch }, { master->source->nodeID, ch } });
    }
    else if (t.routing != roll::TrackOutputRouting::SendsOnly)
    {
        auto destNode = (t.routing == roll::TrackOutputRouting::ExtOut || master == nullptr)
            ? outputNode
            : (parentGroup != nullptr && parentGroup->isGroup && ! parentGroup->isReturn)
                ? parentGroup->source
                : master->source;
        for (int ch = 0; ch < 2; ++ch)
            seqGraph.addConnection ({ { t.mixer->nodeID, ch }, { destNode->nodeID, ch } });
    }

    if (t.frozen)
    {
        if (t.freezeSource == nullptr)
        {
            rewireSends (t);
            rewireChainSidechains();
            return;
        }
        t.preMixerOutput = t.freezeSource;
        for (int ch = 0; ch < 2; ++ch)
            seqGraph.addConnection ({ { t.freezeSource->nodeID, ch }, { t.mixer->nodeID, ch } });
        rewireSends (t);
        rewireChainSidechains();
        return;
    }

    if (t.audioTrack)
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            seqGraph.addConnection ({ { t.source->nodeID, ch }, { t.automationNode->nodeID, ch } });
        }

        auto previous = t.automationNode;
        for (const auto& device : t.devices)
        {
            auto* processor = device.node->getProcessor();
            if (processor->getTotalNumInputChannels() <= 0
                || processor->getTotalNumOutputChannels() <= 0)
                continue;
            if (connectAudioChannels (seqGraph, previous, device.node))
                previous = device.node;
        }
        t.preMixerOutput = previous;
        connectAudioChannels (seqGraph, previous, t.mixer);
        rewireSends (t);
        rewireChainSidechains();
        return;
    }

    if (t.devices.empty() || ! t.devices.front().instrument)
    {
        rewireSends (t);
        rewireChainSidechains();
        return;
    }

    seqGraph.addConnection ({ { t.source->nodeID, midi }, { t.automationNode->nodeID, midi } });
    seqGraph.addConnection ({ { t.automationNode->nodeID, midi },
                              { t.devices.front().node->nodeID, midi } });

    auto previous = t.devices.front().node;
    for (std::size_t i = 1; i < t.devices.size(); ++i)
    {
        auto* processor = t.devices[i].node->getProcessor();
        if (t.devices[i].pluginIdentifier == chainMasterPluginIdentifier)
            seqGraph.addConnection ({ { t.automationNode->nodeID, midi },
                                      { t.devices[i].node->nodeID, midi } });
        if (processor->getTotalNumInputChannels() <= 0
            || processor->getTotalNumOutputChannels() <= 0)
            continue;
        if (connectAudioChannels (seqGraph, previous, t.devices[i].node))
            previous = t.devices[i].node;
    }
    t.preMixerOutput = previous;
    connectAudioChannels (seqGraph, previous, t.mixer);
    rewireSends (t);
    rewireChainSidechains();
}

void AudioEngine::rewireSends (TrackNodes& source)
{
    const auto sourceTap = source.isReturn && source.preFaderSends
        ? source.preMixerOutput : source.mixer;
    if (sourceTap == nullptr)
    {
        updateFeedbackInputs();
        return;
    }

    const auto hasPath = [this] (juce::AudioProcessorGraph::NodeID start,
                                 juce::AudioProcessorGraph::NodeID destination)
    {
        if (start == destination)
            return true;
        std::vector<juce::AudioProcessorGraph::NodeID> pending { start }, visited;
        while (! pending.empty())
        {
            const auto current = pending.back();
            pending.pop_back();
            if (std::find (visited.begin(), visited.end(), current) != visited.end())
                continue;
            visited.push_back (current);
            for (const auto& connection : seqGraph.getConnections())
            {
                if (connection.source.nodeID != current)
                    continue;
                if (connection.destination.nodeID == destination)
                    return true;
                pending.push_back (connection.destination.nodeID);
            }
        }
        return false;
    };

    for (const auto& send : source.sends)
    {
        const auto envelope = std::find_if (source.automation.begin(), source.automation.end(),
            [&send] (const roll::AutomationEnvelope& item)
            {
                return item.target.type == roll::AutomationParameterType::SendLevel
                    && item.target.sendTargetTrackId == send.targetTrackId;
            });
        const bool hasAutomation = envelope != source.automation.end();
        if (! hasAutomation && (! send.enabled || send.gain <= 0.0))
            continue;
        auto* target = find (send.targetTrackId);
        if (target == nullptr || ! target->isReturn)
            continue;

        const bool feedback = source.isReturn && target->isReturn
            && hasPath (target->source->nodeID, sourceTap->nodeID);
        auto delay = feedback ? std::make_shared<FeedbackDelayBuffer>() : nullptr;
        auto processor = std::make_unique<SendGainProcessor> (
            static_cast<float> (send.gain), delay, seqGraph.sharedBlock());
        if (hasAutomation)
            processor->setAutomation (
                std::make_shared<const roll::AutomationEnvelope> (*envelope));
        auto* processorPtr = processor.get();
        auto node = seqGraph.addNode (std::move (processor));
        if (connectAudioChannels (seqGraph, sourceTap, node))
        {
            const auto& destination = feedback ? outputNode : target->source;
            connectAudioChannels (seqGraph, node, destination);
            source.sendNodes.push_back ({ send.targetTrackId, node, processorPtr, delay });
        }
        else
            seqGraph.removeNode (node->nodeID);
    }
    updateFeedbackInputs();
}

void AudioEngine::updateFeedbackInputs()
{
    std::map<int, std::vector<std::shared_ptr<FeedbackDelayBuffer>>> inputsByReturn;
    auto activeBuffers = std::make_shared<std::vector<std::shared_ptr<FeedbackDelayBuffer>>>();
    for (const auto& [sourceId, source] : tracks)
    {
        juce::ignoreUnused (sourceId);
        for (const auto& send : source.sendNodes)
            if (send.feedbackBuffer != nullptr)
            {
                inputsByReturn[send.targetTrackId].push_back (send.feedbackBuffer);
                activeBuffers->push_back (send.feedbackBuffer);
            }
    }

    for (auto& [trackId, track] : tracks)
    {
        if (! track.isReturn || track.source == nullptr)
            continue;
        if (auto* processor = dynamic_cast<PassThroughProcessor*> (
                track.source->getProcessor()))
        {
            auto inputs = std::make_shared<std::vector<std::shared_ptr<FeedbackDelayBuffer>>> (
                inputsByReturn[trackId]);
            processor->setFeedbackInputs (std::move (inputs));
        }
    }
    seqGraph.setFeedbackBuffers (std::move (activeBuffers));
}

void AudioEngine::rewireChainSidechains()
{
    for (const auto& target : tracks)
        for (const auto& device : target.second.devices)
            if (device.pluginIdentifier == chainMasterPluginIdentifier
                && device.node->getProcessor()->getTotalNumInputChannels() >= 4)
                for (const auto& connection : seqGraph.getConnections())
                    if (connection.destination.nodeID == device.node->nodeID
                        && connection.destination.channelIndex >= 2
                        && connection.destination.channelIndex < 4)
                        seqGraph.removeConnection (connection);

    for (const auto& target : tracks)
        for (const auto& device : target.second.devices)
        {
            if (device.pluginIdentifier != chainMasterPluginIdentifier
                || device.node->getProcessor()->getTotalNumInputChannels() < 4)
                continue;
            const auto* chain = dynamic_cast<const ChainMasterProcessor*> (device.node->getProcessor());
            const int sourceTrackId = chain != nullptr ? chain->getSidechainSourceTrackId() : 0;
            if (sourceTrackId <= 0 || sourceTrackId == target.first)
                continue;

            const auto sourceIt = tracks.find (sourceTrackId);
            if (sourceIt == tracks.end() || sourceIt->second.isMaster || sourceIt->second.mixer == nullptr
                || target.second.parentGroupId == sourceTrackId)
                continue;

            for (int channel = 0; channel < 2; ++channel)
                seqGraph.addConnection ({
                    { sourceIt->second.mixer->nodeID, channel },
                    { device.node->nodeID, channel + 2 } });
        }
}

void AudioEngine::publishNotes (int trackId, const std::vector<roll::Note>& notes)
{
    if (auto* t = find (trackId); t != nullptr && t->sourcePtr != nullptr) t->sourcePtr->publishNotes (notes);
}

void AudioEngine::publishAudioClips (int trackId, const std::vector<AudioClipPlayback>& clips)
{
    if (auto* t = find (trackId); t != nullptr)
    {
        if (t->frozen && t->freezeSourcePtr != nullptr)
            t->freezeSourcePtr->publishClips (clips);
        else if (t->audioSourcePtr != nullptr)
            t->audioSourcePtr->publishClips (clips);
    }
}

void AudioEngine::setTrackFrozen (int trackId, bool frozen)
{
    if (auto* track = find (trackId); track != nullptr && ! track->isGroup
        && track->frozen != frozen)
    {
        track->frozen = frozen;
        rewire (*track);
    }
}

void AudioEngine::setMixer (int trackId, float gain, float pan, bool muted)
{
    setMixer (trackId, gain, pan, muted, muted);
}

void AudioEngine::setMixer (int trackId, float gain, float pan, bool muted, bool controlMuted)
{
    if (auto* t = find (trackId)) t->mixerPtr->set (gain, pan, muted, controlMuted);
}

void AudioEngine::setTrackSends (int trackId, const std::vector<roll::TrackSend>& sends,
                                 bool preFaderSends)
{
    auto* track = find (trackId);
    if (track == nullptr)
        return;
    if (track->sends == sends && track->preFaderSends == preFaderSends)
        return;

    const auto hasSendAutomation = [&] (int targetTrackId)
    {
        return std::any_of (track->automation.begin(), track->automation.end(),
            [targetTrackId] (const roll::AutomationEnvelope& envelope)
            {
                return envelope.target.type == roll::AutomationParameterType::SendLevel
                    && envelope.target.sendTargetTrackId == targetTrackId;
            });
    };
    const auto needsSendNode = [&] (const roll::TrackSend& send)
    {
        return hasSendAutomation (send.targetTrackId)
            || (send.enabled && send.gain > 0.0);
    };

    bool topologyChanged = track->preFaderSends != preFaderSends
        || track->sends.size() != sends.size();
    if (! topologyChanged)
        for (const auto& current : track->sends)
        {
            const auto updated = std::find_if (sends.begin(), sends.end(),
                [&current] (const roll::TrackSend& item)
                {
                    return item.targetTrackId == current.targetTrackId;
                });
            if (updated == sends.end()
                || needsSendNode (current) != needsSendNode (*updated))
            {
                topologyChanged = true;
                break;
            }
        }

    if (! topologyChanged)
    {
        for (const auto& updated : sends)
        {
            const auto current = std::find_if (track->sendNodes.begin(), track->sendNodes.end(),
                [&updated] (const TrackNodes::SendNode& item)
                {
                    return item.targetTrackId == updated.targetTrackId;
                });
            if (current != track->sendNodes.end() && current->processor != nullptr)
                current->processor->setGain (static_cast<float> (updated.gain));
        }
        track->sends = sends;
        return;
    }

    track->sends = sends;
    track->preFaderSends = preFaderSends;
    rewire (*track);
}

void AudioEngine::setTrackAutomation (int trackId,
                                      const std::vector<roll::AutomationEnvelope>& automation)
{
    auto* track = find (trackId);
    if (track == nullptr)
        return;
    if (sameAutomation (track->automation, automation))
        return;

    track->automation = automation;
    track->mixerPtr->setAutomation (automation);
    const auto hasSendAutomation = [&] (int targetTrackId)
    {
        return std::any_of (automation.begin(), automation.end(),
            [targetTrackId] (const roll::AutomationEnvelope& envelope)
            {
                return envelope.target.type == roll::AutomationParameterType::SendLevel
                    && envelope.target.sendTargetTrackId == targetTrackId;
            });
    };
    bool sendTopologyChanged = false;
    for (const auto& send : track->sends)
    {
        auto* destination = find (send.targetTrackId);
        const bool required = destination != nullptr && destination->isReturn
            && (hasSendAutomation (send.targetTrackId) || (send.enabled && send.gain > 0.0));
        const bool exists = std::any_of (track->sendNodes.begin(), track->sendNodes.end(),
            [&send] (const TrackNodes::SendNode& node)
            {
                return node.targetTrackId == send.targetTrackId;
            });
        if (required != exists)
        {
            sendTopologyChanged = true;
            break;
        }
    }
    if (sendTopologyChanged)
        rewireSends (*track);

    for (auto& send : track->sendNodes)
    {
        if (send.processor == nullptr)
            continue;
        const auto envelope = std::find_if (automation.begin(), automation.end(),
            [&send] (const roll::AutomationEnvelope& item)
            {
                return item.target.type == roll::AutomationParameterType::SendLevel
                    && item.target.sendTargetTrackId == send.targetTrackId;
            });
        send.processor->setAutomation (envelope != automation.end()
            ? std::make_shared<const roll::AutomationEnvelope> (*envelope) : nullptr);
    }
    std::vector<TrackAutomationProcessor::DeviceBindingTarget> devices;
    for (std::size_t i = 0; i < track->devices.size(); ++i)
        devices.push_back ({ track->devices[i].pluginIdentifier,
                             track->devices[i].node, static_cast<int> (i) });
    static_cast<TrackAutomationProcessor*> (track->automationProcessor)
        ->setAutomation (automation, devices);
}

void AudioEngine::setPluginAutomationOverride (
    int trackId, int deviceId, int parameterIndex, bool enabled)
{
    auto* track = find (trackId);
    if (track == nullptr || track->automationProcessor == nullptr || parameterIndex < 0)
        return;

    for (std::size_t deviceIndex = 0; deviceIndex < track->devices.size(); ++deviceIndex)
        if (track->devices[deviceIndex].id == deviceId)
        {
            static_cast<TrackAutomationProcessor*> (track->automationProcessor)
                ->setManualOverride (static_cast<int> (deviceIndex), parameterIndex, enabled);
            return;
        }
}

void AudioEngine::previewNote (int trackId, int pitch, bool on, float velocity)
{
    if (auto* t = find (trackId); t != nullptr && t->sourcePtr != nullptr)
        t->sourcePtr->preview (pitch, on, velocity);
}

void AudioEngine::activeMask (int trackId, std::uint64_t& lo, std::uint64_t& hi) const
{
    lo = hi = 0;
    if (auto* t = find (trackId); t != nullptr && t->sourcePtr != nullptr)
        t->sourcePtr->activeMask (lo, hi);
}

float AudioEngine::mixerGain (int trackId) const
{
    const auto* t = find (trackId);
    return t != nullptr && t->mixerPtr != nullptr ? t->mixerPtr->liveGain() : 1.0f;
}

float AudioEngine::mixerPan (int trackId) const
{
    const auto* t = find (trackId);
    return t != nullptr && t->mixerPtr != nullptr ? t->mixerPtr->livePan() : 0.0f;
}

bool AudioEngine::mixerMuted (int trackId) const
{
    const auto* t = find (trackId);
    return t != nullptr && t->mixerPtr != nullptr && t->mixerPtr->liveMute();
}

double AudioEngine::trackTailLengthSeconds (int trackId) const
{
    const auto* track = find (trackId);
    if (track == nullptr)
        return 0.0;

    double tailSeconds = 0.0;
    for (const auto& device : track->devices)
    {
        const auto* processor = device.node->getProcessor();
        const double deviceTail = processor != nullptr ? processor->getTailLengthSeconds() : 0.0;
        if (std::isfinite (deviceTail) && deviceTail > 0.0)
            tailSeconds += deviceTail;
    }
    return std::clamp (tailSeconds, 0.0, 30.0);
}

float AudioEngine::peak (int trackId) const
{
    auto* t = find (trackId);
    return t != nullptr ? t->mixerPtr->peak() : 0.0f;
}

std::pair<float, float> AudioEngine::peakStereo (int trackId) const
{
    const auto* track = find (trackId);
    if (track == nullptr || track->mixerPtr == nullptr)
        return { 0.0f, 0.0f };
    return { track->mixerPtr->peakLeft(), track->mixerPtr->peakRight() };
}

std::pair<float, float> AudioEngine::rmsStereo (int trackId) const
{
    const auto* track = find (trackId);
    if (track == nullptr || track->mixerPtr == nullptr)
        return { 0.0f, 0.0f };
    return { track->mixerPtr->rmsLeft(), track->mixerPtr->rmsRight() };
}

float AudioEngine::rms (int trackId) const
{
    auto* t = find (trackId);
    return t != nullptr ? t->mixerPtr->rms() : 0.0f;
}

float AudioEngine::masterPeak() const
{
    return peak (masterTrackId);
}

std::pair<float, float> AudioEngine::masterPeakStereo() const
{
    const auto* master = find (masterTrackId);
    if (master == nullptr || master->mixerPtr == nullptr)
        return { 0.0f, 0.0f };
    return { master->mixerPtr->peakLeft(), master->mixerPtr->peakRight() };
}

void AudioEngine::setTrackRouting (int trackId, roll::TrackOutputRouting routing, int parentGroupId)
{
    if (auto* t = find (trackId))
    {
        if (t->routing != routing || t->parentGroupId != parentGroupId)
        {
            t->routing = routing;
            t->parentGroupId = parentGroupId;
            rewire (*t);
        }
    }
}

void AudioEngine::setMasterMixer (float gain, float pan, bool muted)
{
    setMixer (masterTrackId, gain, pan, muted);
}

void AudioEngine::resetPeak (int trackId)
{
    if (auto* t = find (trackId); t != nullptr && t->mixerPtr != nullptr)
        t->mixerPtr->resetPeak();
}

void AudioEngine::loadAudioFileAsync (
    const juce::File& file,
    std::function<void (const juce::String&, std::shared_ptr<const AudioFileData>)> callback,
    bool includeWaveformAnalysis)
{
    audioLoadPool.addJob ([this, file, includeWaveformAnalysis, callback = std::move (callback)]
    {
        decodeAudioFile (audioFormatManager, file, false, includeWaveformAnalysis, callback);
    });
}

void AudioEngine::analyzeAudioFileAsync (
    const juce::File& file,
    std::function<void (const juce::String&, std::shared_ptr<const AudioFileData>)> callback)
{
    audioLoadPool.addJob ([this, file, callback = std::move (callback)]
    {
        decodeAudioFile (audioFormatManager, file, true, true, callback);
    });
}

void AudioEngine::previewAudio (std::shared_ptr<const AudioFileData> source,
                                double startPositionSeconds)
{
    previewSourcePtr->play (std::move (source), startPositionSeconds);
}

void AudioEngine::pauseAudioPreview()
{
    previewSourcePtr->pause();
}

void AudioEngine::resumeAudioPreview()
{
    previewSourcePtr->resume();
}

void AudioEngine::seekAudioPreview (double positionSeconds)
{
    previewSourcePtr->seek (positionSeconds);
}

void AudioEngine::stopAudioPreview()
{
    previewSourcePtr->stop();
}

double AudioEngine::getAudioPreviewPositionSeconds() const
{
    return previewSourcePtr->getPositionSeconds();
}

bool AudioEngine::isAudioPreviewPlaying() const
{
    return previewSourcePtr->isPlaying();
}

void AudioEngine::setAudioPreviewGain (float gain)
{
    previewSourcePtr->setGain (gain);
}

bool AudioEngine::beginOfflineRender (juce::String& error)
{
    return beginOfflineRenderInternal (error, -1, 0.0);
}

bool AudioEngine::beginOfflineRender (juce::String& error, double requestedSampleRate)
{
    return beginOfflineRenderInternal (error, -1, requestedSampleRate);
}

bool AudioEngine::beginOfflineTrackRender (int trackId, juce::String& error)
{
    return beginOfflineRenderInternal (error, trackId, 0.0);
}

bool AudioEngine::beginOfflineRenderInternal (juce::String& error, int captureTrackId,
                                              double requestedSampleRate)
{
    jassert (juce::MessageManager::getInstance()->isThisTheMessageThread());
    if (offlineRenderActive)
    {
        error = "An audio export is already in progress.";
        return false;
    }
    if (seqGraph.isPlaying())
    {
        error = "Stop playback before exporting audio.";
        return false;
    }
    auto* captureTrack = captureTrackId >= 0 ? find (captureTrackId) : nullptr;
    if (captureTrackId >= 0 && (captureTrack == nullptr || captureTrack->isGroup))
    {
        error = "The selected track cannot be rendered as audio.";
        return false;
    }
    if (captureTrack != nullptr && ! captureTrack->audioTrack
        && (captureTrack->devices.empty() || ! captureTrack->devices.front().instrument))
    {
        error = "The selected MIDI track has no instrument to render.";
        return false;
    }

    auto* device = deviceManager.getCurrentAudioDevice();
    offlineRenderRate = (std::isfinite (requestedSampleRate) && requestedSampleRate > 0.0)
        ? requestedSampleRate
        : (device != nullptr ? device->getCurrentSampleRate() : seqGraph.getSampleRate());
    offlineRenderBlockSize = device != nullptr ? device->getCurrentBufferSizeSamples() : seqGraph.getBlockSize();
    if (! std::isfinite (offlineRenderRate) || offlineRenderRate <= 0.0
        || offlineRenderBlockSize <= 0)
    {
        error = "The audio device has no valid sample rate or buffer size.";
        return false;
    }

    previousPosition = seqGraph.positionBeats();
    previousLoopEnabled = seqGraph.isLoop();
    previousMetronomeEnabled = seqGraph.isMetronomeEnabled();
    previousMetronomeGain = seqGraph.getMetronomeGain();

    deviceManager.removeAudioCallback (&player);
    seqGraph.setPlayConfigDetails (0, 2, offlineRenderRate, offlineRenderBlockSize);
    seqGraph.setNonRealtime (true);
    seqGraph.setLoop (false);
    seqGraph.setMetronomeEnabled (false);
    previewSourcePtr->stop();
    offlineRenderActive = true;

    if (captureTrack != nullptr)
    {
        auto capture = std::make_unique<TrackRangeCaptureProcessor>();
        offlineCaptureProcessor = capture.get();
        offlineCaptureNode = seqGraph.addNode (std::move (capture));
        if (offlineCaptureNode == nullptr)
        {
            offlineCaptureProcessor = nullptr;
            error = "Could not create the track render capture node.";
            finishOfflineRender();
            return false;
        }

        auto source = captureTrack->devices.empty() ? captureTrack->source : captureTrack->devices.back().node;
        auto* sourceProcessor = source != nullptr ? source->getProcessor() : nullptr;
        const int sourceOutputs = sourceProcessor != nullptr
            ? std::max (1, sourceProcessor->getTotalNumOutputChannels()) : 0;
        if (source == nullptr || sourceOutputs <= 0)
        {
            error = "The selected track has no renderable audio output.";
            finishOfflineRender();
            return false;
        }

        for (int channel = 0; channel < 2; ++channel)
        {
            const auto sourceChannel = juce::AudioProcessorGraph::NodeAndChannel {
                source->nodeID, std::min (channel, sourceOutputs - 1) };
            const auto captureInput = juce::AudioProcessorGraph::NodeAndChannel {
                offlineCaptureNode->nodeID, channel };
            const auto captureOutput = juce::AudioProcessorGraph::NodeAndChannel {
                offlineCaptureNode->nodeID, channel };
            const auto graphOutput = juce::AudioProcessorGraph::NodeAndChannel {
                outputNode->nodeID, channel };

            if (! seqGraph.addConnection ({ sourceChannel, captureInput })
                || ! seqGraph.addConnection ({ captureOutput, graphOutput }))
            {
                error = "Could not connect the track render capture node.";
                finishOfflineRender();
                return false;
            }
        }
    }

    seqGraph.prepareToPlay (offlineRenderRate, offlineRenderBlockSize);
    seqGraph.seek (0.0);
    seqGraph.setPlaying (captureTrackId < 0);
    return true;
}

namespace
{
class MasterAudioFileWriter
{
public:
    virtual ~MasterAudioFileWriter() = default;
    virtual bool writeBlock (const juce::AudioBuffer<float>& buffer, int numFrames) = 0;
    virtual bool finalise (juce::String& error) = 0;
    virtual void abort() = 0;
};

class JuceFormatMasterWriter final : public MasterAudioFileWriter
{
public:
    static std::unique_ptr<MasterAudioFileWriter> create (
        const juce::File& file, double sampleRate, const AudioExportOptions& options,
        std::uint64_t totalFrames, juce::String& error)
    {
        const bool isFlac = options.format == AudioExportFormat::Flac;
        const int bitsPerSample = isFlac
            ? (options.bitsPerSample == 16 ? 16 : 24)
            : (options.bitsPerSample == 16 ? 16 : (options.bitsPerSample == 32 ? 32 : 24));

        if (! isFlac)
        {
            constexpr std::uint64_t maxWavDataBytes = 0xffffffffULL - 4096;
            const auto bytesPerStereoFrame = static_cast<std::uint64_t> (2 * (bitsPerSample / 8));
            const auto maxFrames = maxWavDataBytes / std::max<std::uint64_t> (1, bytesPerStereoFrame);
            if (totalFrames > maxFrames)
            {
                error = "The render is too long for a standard WAV file.";
                return {};
            }
        }

        auto fileStream = std::make_unique<juce::FileOutputStream> (file);
        if (! fileStream->openedOk())
        {
            error = juce::String ("Could not create the ") + (isFlac ? "FLAC" : "WAV") + " file.";
            return {};
        }

        std::unique_ptr<juce::OutputStream> outputStream (std::move (fileStream));
        std::unique_ptr<juce::AudioFormat> format;
        if (isFlac)
            format = std::make_unique<juce::FlacAudioFormat>();
        else
            format = std::make_unique<juce::WavAudioFormat>();

        auto writerOptions = juce::AudioFormatWriterOptions{}
            .withSampleRate (sampleRate)
            .withNumChannels (2)
            .withBitsPerSample (bitsPerSample);
        if (isFlac)
            writerOptions = writerOptions.withQualityOptionIndex (
                std::clamp (options.flacCompressionLevel, 0, 8));

        auto writer = format->createWriterFor (outputStream, writerOptions);
        if (writer == nullptr)
        {
            outputStream.reset();
            file.deleteFile();
            error = juce::String ("Could not initialise the ") + (isFlac ? "FLAC" : "WAV") + " writer.";
            return {};
        }

        return std::unique_ptr<MasterAudioFileWriter> (
            new JuceFormatMasterWriter (file, std::move (writer), isFlac ? "FLAC" : "WAV"));
    }

    bool writeBlock (const juce::AudioBuffer<float>& buffer, int numFrames) override
    {
        return writer != nullptr && writer->writeFromAudioSampleBuffer (buffer, 0, numFrames);
    }

    bool finalise (juce::String& error) override
    {
        if (writer == nullptr)
        {
            error = "Failed while finalising the " + formatLabel + " file.";
            return false;
        }
        writer.reset();
        return true;
    }

    void abort() override
    {
        writer.reset();
        outputFile.deleteFile();
    }

private:
    JuceFormatMasterWriter (const juce::File& file,
                            std::unique_ptr<juce::AudioFormatWriter> w,
                            juce::String label)
        : outputFile (file), writer (std::move (w)), formatLabel (std::move (label))
    {
    }

    juce::File outputFile;
    std::unique_ptr<juce::AudioFormatWriter> writer;
    juce::String formatLabel;
};

class ShineMp3MasterWriter final : public MasterAudioFileWriter
{
public:
    ~ShineMp3MasterWriter() override
    {
        closeEncoder();
    }

    static std::unique_ptr<MasterAudioFileWriter> create (
        const juce::File& file, double sourceSampleRate, const AudioExportOptions& options,
        juce::String& error)
    {
        const int roundedRate = static_cast<int> (std::lround (sourceSampleRate));
        int targetRate = roundedRate;
        bool needsResample = false;
        if (shine_find_samplerate_index (roundedRate) < 0)
        {
            targetRate = std::fmod (sourceSampleRate, 44100.0) < 1.0 ? 44100 : 48000;
            needsResample = true;
        }

        int bitrate = options.mp3BitrateKbps;
        if (shine_check_config (targetRate, bitrate) < 0)
            bitrate = 320;
        if (shine_check_config (targetRate, bitrate) < 0)
        {
            error = "The selected MP3 sample rate or bitrate is not supported.";
            return {};
        }

        shine_config_t config {};
        shine_set_config_mpeg_defaults (&config.mpeg);
        config.wave.channels = 2;
        config.wave.samplerate = targetRate;
        config.mpeg.mode = SHINE_JOINT_STEREO;
        config.mpeg.bitrate = bitrate;
        config.mpeg.quality = SHINE_QUALITY_MAX;

        auto* encoder = shine_initialise (&config);
        if (encoder == nullptr)
        {
            error = "Could not initialise the MP3 encoder.";
            return {};
        }

        auto stream = std::make_unique<juce::FileOutputStream> (file);
        if (! stream->openedOk())
        {
            shine_close (encoder);
            error = "Could not create the MP3 file.";
            return {};
        }

        auto instance = std::unique_ptr<ShineMp3MasterWriter> (
            new ShineMp3MasterWriter (file, std::move (stream), encoder,
                                      sourceSampleRate, targetRate, needsResample));
        if (! instance->writeInitialInfoFrame (error))
        {
            instance->abort();
            return {};
        }

        return instance;
    }

    bool writeBlock (const juce::AudioBuffer<float>& buffer, int numFrames) override
    {
        if (encoder == nullptr || stream == nullptr || numFrames <= 0)
            return encoder != nullptr && stream != nullptr && numFrames == 0;

        const float* left = buffer.getReadPointer (0);
        const float* right = buffer.getNumChannels() > 1 ? buffer.getReadPointer (1) : left;

        if (! needsResample)
            return pushFloatSamples (left, right, numFrames);

        pendingInput[0].insert (pendingInput[0].end(), left, left + numFrames);
        pendingInput[1].insert (pendingInput[1].end(), right, right + numFrames);

        constexpr int resampleChunk = 1024;
        const auto requiredInput = static_cast<std::size_t> (
            std::ceil (static_cast<double> (resampleChunk) * resampleRatio)) + 8;
        while (pendingInput[0].size() >= requiredInput && pendingInput[1].size() >= requiredInput)
        {
            std::array<float, resampleChunk> outLeft {};
            std::array<float, resampleChunk> outRight {};
            const int usedLeft = resamplers[0].process (
                resampleRatio, pendingInput[0].data(), outLeft.data(), resampleChunk);
            const int usedRight = resamplers[1].process (
                resampleRatio, pendingInput[1].data(), outRight.data(), resampleChunk);
            pendingInput[0].erase (pendingInput[0].begin(), pendingInput[0].begin() + usedLeft);
            pendingInput[1].erase (pendingInput[1].begin(), pendingInput[1].begin() + usedRight);
            if (! pushFloatSamples (outLeft.data(), outRight.data(), resampleChunk))
                return false;
        }
        return true;
    }

    bool finalise (juce::String& error) override
    {
        if (encoder == nullptr || stream == nullptr)
        {
            error = "MP3 encoder is not active.";
            return false;
        }

        if (needsResample && ! pendingInput[0].empty())
        {
            const int available = static_cast<int> (std::min (pendingInput[0].size(), pendingInput[1].size()));
            const int outCount = std::max (1, static_cast<int> (
                std::ceil (static_cast<double> (available) / resampleRatio)));
            std::vector<float> outLeft (static_cast<std::size_t> (outCount), 0.0f);
            std::vector<float> outRight (static_cast<std::size_t> (outCount), 0.0f);
            resamplers[0].process (resampleRatio, pendingInput[0].data(), outLeft.data(), outCount, available, 0);
            resamplers[1].process (resampleRatio, pendingInput[1].data(), outRight.data(), outCount, available, 0);
            pendingInput[0].clear();
            pendingInput[1].clear();
            if (! pushFloatSamples (outLeft.data(), outRight.data(), outCount))
            {
                error = "Failed while encoding final MP3 samples.";
                return false;
            }
        }

        if (stagedSamples > 0)
        {
            std::fill (stagingLeft.begin() + stagedSamples, stagingLeft.end(), static_cast<std::int16_t> (0));
            std::fill (stagingRight.begin() + stagedSamples, stagingRight.end(), static_cast<std::int16_t> (0));
            if (! encodeStagedFrame())
            {
                error = "Failed while writing the final MP3 frame.";
                return false;
            }
            stagedSamples = 0;
        }

        int flushedBytes = 0;
        if (auto* data = shine_flush (encoder, &flushedBytes); flushedBytes < 0)
        {
            error = "Failed while flushing the MP3 encoder.";
            return false;
        }
        else if (flushedBytes > 0 && data != nullptr)
        {
            if (! stream->write (data, static_cast<std::size_t> (flushedBytes)))
            {
                error = "Failed while writing flushed MP3 frames.";
                return false;
            }
        }

        if (infoFrameBytes > 0)
        {
            int updatedBytes = 0;
            auto* infoData = shine_info_frame (encoder, SHINE_INFO_FORMAT, totalInputSamples, &updatedBytes);
            if (infoData != nullptr && updatedBytes == infoFrameBytes && stream->setPosition (0))
                stream->write (infoData, static_cast<std::size_t> (updatedBytes));
        }

        stream->flush();
        const bool ok = ! stream->getStatus().failed();
        stream.reset();
        closeEncoder();
        if (! ok)
            error = "Failed while flushing the MP3 file.";
        return ok;
    }

    void abort() override
    {
        stream.reset();
        closeEncoder();
        outputFile.deleteFile();
    }

private:
    ShineMp3MasterWriter (const juce::File& file,
                          std::unique_ptr<juce::FileOutputStream> s,
                          shine_t enc,
                          double sourceSampleRate,
                          int encodedSampleRate,
                          bool resample)
        : outputFile (file),
          stream (std::move (s)),
          encoder (enc),
          needsResample (resample),
          resampleRatio (sourceSampleRate / static_cast<double> (encodedSampleRate)),
          passSamples (shine_samples_per_pass (enc)),
          stagingLeft (static_cast<std::size_t> (passSamples), 0),
          stagingRight (static_cast<std::size_t> (passSamples), 0)
    {
    }

    bool writeInitialInfoFrame (juce::String& error)
    {
        int bytes = 0;
        auto* frame = shine_info_frame (encoder, SHINE_INFO_FORMAT, 0, &bytes);
        if (bytes < 0)
        {
            error = "Failed to generate MP3 header.";
            return false;
        }
        if (bytes > 0 && frame != nullptr)
        {
            if (! stream->write (frame, static_cast<std::size_t> (bytes)))
            {
                error = "Failed to write MP3 header.";
                return false;
            }
            infoFrameBytes = bytes;
        }
        return true;
    }

    bool pushFloatSamples (const float* left, const float* right, int numFrames)
    {
        for (int index = 0; index < numFrames; ++index)
        {
            const auto toInt16 = [] (float value) -> std::int16_t
            {
                const float clamped = std::clamp (value, -1.0f, 1.0f);
                return static_cast<std::int16_t> (std::clamp (
                    std::lround (clamped * 32767.0f), -32768L, 32767L));
            };

            stagingLeft[static_cast<std::size_t> (stagedSamples)] = toInt16 (left[index]);
            stagingRight[static_cast<std::size_t> (stagedSamples)] = toInt16 (right[index]);
            ++stagedSamples;
            ++totalInputSamples;

            if (stagedSamples == passSamples)
            {
                if (! encodeStagedFrame())
                    return false;
                stagedSamples = 0;
            }
        }
        return true;
    }

    bool encodeStagedFrame()
    {
        std::int16_t* channels[2] { stagingLeft.data(), stagingRight.data() };
        int written = 0;
        auto* encoded = shine_encode_buffer (encoder, channels, &written);
        if (written < 0)
            return false;
        if (written > 0 && encoded != nullptr)
            return stream->write (encoded, static_cast<std::size_t> (written));
        return true;
    }

    void closeEncoder()
    {
        if (encoder != nullptr)
        {
            shine_close (encoder);
            encoder = nullptr;
        }
    }

    juce::File outputFile;
    std::unique_ptr<juce::FileOutputStream> stream;
    shine_t encoder = nullptr;
    bool needsResample = false;
    double resampleRatio = 1.0;
    int passSamples = 1152;
    int stagedSamples = 0;
    int infoFrameBytes = 0;
    long totalInputSamples = 0;
    std::vector<std::int16_t> stagingLeft, stagingRight;
    std::array<std::vector<float>, 2> pendingInput;
    std::array<juce::LagrangeInterpolator, 2> resamplers;
};

std::unique_ptr<MasterAudioFileWriter> createMasterWriter (
    const juce::File& file, double sampleRate, const AudioExportOptions& options,
    std::uint64_t totalFrames, juce::String& error)
{
    if (options.format == AudioExportFormat::Mp3)
        return ShineMp3MasterWriter::create (file, sampleRate, options, error);
    return JuceFormatMasterWriter::create (file, sampleRate, options, totalFrames, error);
}
} // namespace

juce::Result AudioEngine::renderMaster (const juce::File& file,
                                        double durationSeconds,
                                        const AudioExportOptions& options,
                                        std::function<void (double)> onProgress,
                                        std::function<bool()> shouldCancel)
{
    if (! offlineRenderActive)
        return juce::Result::fail ("Offline rendering was not prepared.");
    if (! std::isfinite (durationSeconds) || durationSeconds <= 0.0)
        return juce::Result::fail ("The requested render duration is invalid.");

    const double frameCount = std::ceil (durationSeconds * offlineRenderRate);
    if (! std::isfinite (frameCount) || frameCount < 1.0)
        return juce::Result::fail ("The requested render duration is invalid.");

    const auto totalFrames = static_cast<std::uint64_t> (frameCount);
    if (options.startBeat > 0.0)
        seqGraph.seek (options.startBeat);

    if (! options.normalize)
    {
        juce::String writerError;
        auto writer = createMasterWriter (file, offlineRenderRate, options, totalFrames, writerError);
        if (writer == nullptr)
            return juce::Result::fail (writerError);

        juce::AudioBuffer<float> buffer (2, offlineRenderBlockSize);
        juce::MidiBuffer midi;
        std::uint64_t renderedFrames = 0;
        while (renderedFrames < totalFrames)
        {
            if (shouldCancel && shouldCancel())
            {
                writer->abort();
                return juce::Result::fail ("Audio export cancelled.");
            }

            buffer.clear();
            midi.clear();
            seqGraph.processBlock (buffer, midi);
            if (const auto failedPlugin = failedPluginName(); failedPlugin.isNotEmpty())
            {
                writer->abort();
                return juce::Result::fail ("Plugin failed during offline rendering: " + failedPlugin);
            }

            const int framesToWrite = static_cast<int> (std::min<std::uint64_t> (
                static_cast<std::uint64_t> (offlineRenderBlockSize), totalFrames - renderedFrames));
            if (! writer->writeBlock (buffer, framesToWrite))
            {
                writer->abort();
                return juce::Result::fail ("Failed while writing the exported audio file.");
            }

            renderedFrames += static_cast<std::uint64_t> (framesToWrite);
            if (onProgress)
                onProgress (static_cast<double> (renderedFrames) / static_cast<double> (totalFrames));
        }

        juce::String finaliseError;
        if (! writer->finalise (finaliseError))
        {
            writer->abort();
            return juce::Result::fail (finaliseError);
        }
        return juce::Result::ok();
    }

    juce::TemporaryFile tempWav (".wav");
    {
        auto tempStream = std::make_unique<juce::FileOutputStream> (tempWav.getFile());
        if (! tempStream->openedOk())
            return juce::Result::fail ("Could not create temporary render buffer.");

        std::unique_ptr<juce::OutputStream> outputStream (std::move (tempStream));
        juce::WavAudioFormat wavFormat;
        auto tempWriter = wavFormat.createWriterFor (outputStream,
            juce::AudioFormatWriterOptions{}
                .withSampleRate (offlineRenderRate)
                .withNumChannels (2)
                .withBitsPerSample (32));
        if (tempWriter == nullptr)
            return juce::Result::fail ("Could not initialise temporary render buffer.");

        float peakMagnitude = 0.0f;
        juce::AudioBuffer<float> buffer (2, offlineRenderBlockSize);
        juce::MidiBuffer midi;
        std::uint64_t renderedFrames = 0;
        while (renderedFrames < totalFrames)
        {
            if (shouldCancel && shouldCancel())
                return juce::Result::fail ("Audio export cancelled.");

            buffer.clear();
            midi.clear();
            seqGraph.processBlock (buffer, midi);
            if (const auto failedPlugin = failedPluginName(); failedPlugin.isNotEmpty())
                return juce::Result::fail ("Plugin failed during offline rendering: " + failedPlugin);

            const int framesToWrite = static_cast<int> (std::min<std::uint64_t> (
                static_cast<std::uint64_t> (offlineRenderBlockSize), totalFrames - renderedFrames));
            peakMagnitude = std::max (peakMagnitude, buffer.getMagnitude (0, framesToWrite));
            if (! tempWriter->writeFromAudioSampleBuffer (buffer, 0, framesToWrite))
                return juce::Result::fail ("Failed while buffering rendered audio.");

            renderedFrames += static_cast<std::uint64_t> (framesToWrite);
            if (onProgress)
                onProgress (0.85 * static_cast<double> (renderedFrames) / static_cast<double> (totalFrames));
        }
        tempWriter.reset();

        juce::String writerError;
        auto writer = createMasterWriter (file, offlineRenderRate, options, totalFrames, writerError);
        if (writer == nullptr)
            return juce::Result::fail (writerError);

        juce::WavAudioFormat readFormat;
        auto reader = std::unique_ptr<juce::AudioFormatReader> (
            readFormat.createReaderFor (tempWav.getFile().createInputStream().release(), true));
        if (reader == nullptr)
        {
            writer->abort();
            return juce::Result::fail ("Could not read temporary render buffer.");
        }

        const float targetPeak = std::pow (10.0f, -0.1f / 20.0f);
        const float gain = peakMagnitude > 1.0e-6f ? (targetPeak / peakMagnitude) : 1.0f;
        std::uint64_t writtenFrames = 0;
        while (writtenFrames < totalFrames)
        {
            if (shouldCancel && shouldCancel())
            {
                writer->abort();
                return juce::Result::fail ("Audio export cancelled.");
            }

            const int framesToRead = static_cast<int> (std::min<std::uint64_t> (
                static_cast<std::uint64_t> (offlineRenderBlockSize), totalFrames - writtenFrames));
            buffer.clear();
            if (! reader->read (&buffer, 0, framesToRead,
                                static_cast<juce::int64> (writtenFrames), true, true))
            {
                writer->abort();
                return juce::Result::fail ("Failed while reading temporary render buffer.");
            }
            buffer.applyGain (0, framesToRead, gain);
            if (! writer->writeBlock (buffer, framesToRead))
            {
                writer->abort();
                return juce::Result::fail ("Failed while writing the exported audio file.");
            }

            writtenFrames += static_cast<std::uint64_t> (framesToRead);
            if (onProgress)
                onProgress (0.85 + 0.15 * static_cast<double> (writtenFrames) / static_cast<double> (totalFrames));
        }

        juce::String finaliseError;
        if (! writer->finalise (finaliseError))
        {
            writer->abort();
            return juce::Result::fail (finaliseError);
        }
    }

    return juce::Result::ok();
}

juce::Result AudioEngine::renderMasterToWav (const juce::File& file,
                                             double durationSeconds,
                                             std::function<void (double)> onProgress,
                                             std::function<bool()> shouldCancel)
{
    return renderMaster (file, durationSeconds, AudioExportOptions{},
                         std::move (onProgress), std::move (shouldCancel));
}

juce::Result AudioEngine::renderTrackRange (double startBeat,
                                            double lengthBeats,
                                            juce::AudioBuffer<float>& destination,
                                            std::function<void (double)> onProgress,
                                            std::function<bool()> shouldCancel)
{
    if (! offlineRenderActive || offlineCaptureProcessor == nullptr)
        return juce::Result::fail ("Track rendering was not prepared.");
    if (! std::isfinite (startBeat) || startBeat < 0.0
        || ! std::isfinite (lengthBeats) || lengthBeats <= 0.0)
        return juce::Result::fail ("The requested track range is invalid.");

    const double bpm = seqGraph.getBpm();
    if (! std::isfinite (bpm) || bpm <= 0.0)
        return juce::Result::fail ("The project tempo is invalid.");
    const double frameCount = std::ceil (lengthBeats * 60.0 / bpm * offlineRenderRate);
    if (! std::isfinite (frameCount) || frameCount < 1.0
        || frameCount > destination.getNumSamples()
        || destination.getNumChannels() < 2)
        return juce::Result::fail ("The track render buffer has invalid dimensions.");

    auto* capture = static_cast<TrackRangeCaptureProcessor*> (offlineCaptureProcessor);
    destination.clear();
    capture->setDestination (&destination);
    seqGraph.seek (startBeat);
    seqGraph.setPlaying (true);

    juce::AudioBuffer<float> graphBuffer (2, offlineRenderBlockSize);
    juce::MidiBuffer midi;
    const auto totalFrames = static_cast<std::uint64_t> (frameCount);
    std::uint64_t renderedFrames = 0;
    while (renderedFrames < totalFrames)
    {
        if (shouldCancel && shouldCancel())
        {
            seqGraph.setPlaying (false);
            capture->setDestination (nullptr);
            return juce::Result::fail ("Track render cancelled.");
        }

        graphBuffer.clear();
        midi.clear();
        seqGraph.processBlock (graphBuffer, midi);
        if (const auto failedPlugin = failedPluginName(); failedPlugin.isNotEmpty())
        {
            seqGraph.setPlaying (false);
            capture->setDestination (nullptr);
            return juce::Result::fail ("Plugin failed during offline rendering: " + failedPlugin);
        }

        const auto framesThisBlock = std::min<std::uint64_t> (
            static_cast<std::uint64_t> (offlineRenderBlockSize), totalFrames - renderedFrames);
        renderedFrames += framesThisBlock;
        if (onProgress)
            onProgress (static_cast<double> (renderedFrames) / static_cast<double> (totalFrames));
    }

    seqGraph.setPlaying (false);
    capture->setDestination (nullptr);
    return juce::Result::ok();
}

void AudioEngine::finishOfflineRender()
{
    jassert (juce::MessageManager::getInstance()->isThisTheMessageThread());
    if (! offlineRenderActive)
        return;

    seqGraph.setPlaying (false);
    if (offlineCaptureNode != nullptr)
    {
        seqGraph.removeNode (offlineCaptureNode->nodeID);
        offlineCaptureNode.reset();
        offlineCaptureProcessor = nullptr;
    }
    seqGraph.setLoop (previousLoopEnabled);
    seqGraph.setMetronomeEnabled (previousMetronomeEnabled);
    seqGraph.setMetronomeGain (previousMetronomeGain);
    seqGraph.seek (previousPosition);
    seqGraph.setNonRealtime (false);
    seqGraph.releaseResources();
    deviceManager.addAudioCallback (&player);
    offlineRenderActive = false;
}

bool AudioEngine::canAcceptPlugin (int trackId, const juce::PluginDescription& description) const
{
    const auto* t = find (trackId);
    if (t == nullptr || t->frozen) return false;
    if (t->isMaster) return ! description.isInstrument;
    return ! t->audioTrack || ! description.isInstrument;
}

class AudioEngine::DeviceParameterObserver final : public juce::AudioProcessorParameter::Listener
{
public:
    explicit DeviceParameterObserver (juce::AudioProcessor& targetProcessor)
        : processor (targetProcessor)
    {
        for (auto* parameter : processor.getParameters())
            if (parameter != nullptr && parameter->isAutomatable())
            {
                parameter->addListener (this);
                observed.push_back (parameter);
            }
    }

    ~DeviceParameterObserver() override
    {
        for (auto* parameter : observed)
            if (parameter != nullptr)
                parameter->removeListener (this);
    }

    void setSuppressed (bool shouldSuppress) noexcept
    {
        suppressed.store (shouldSuppress, std::memory_order_release);
        if (! shouldSuppress)
            clearPending();
    }

    void clearPending() noexcept
    {
        pending.store (false, std::memory_order_release);
        for (std::size_t word = 0; word < wordCount; ++word)
        {
            startedWords[word].store (0, std::memory_order_release);
            endedWords[word].store (0, std::memory_order_release);
            touchedWords[word].store (0, std::memory_order_release);
        }
    }

    void parameterValueChanged (int parameterIndex, float) override
    {
        if (suppressed.load (std::memory_order_acquire)
            || parameterIndex < 0 || parameterIndex >= maxObservedParameters)
            return;
        const auto word = static_cast<std::size_t> (parameterIndex / 32);
        const auto mask = std::uint32_t { 1 } << static_cast<unsigned> (parameterIndex % 32);
        touchedWords[word].fetch_or (mask, std::memory_order_release);
        pending.store (true, std::memory_order_release);
    }

    void parameterGestureChanged (int parameterIndex, bool gestureIsStarting) override
    {
        if (suppressed.load (std::memory_order_acquire)
            || parameterIndex < 0 || parameterIndex >= maxObservedParameters)
            return;
        const auto word = static_cast<std::size_t> (parameterIndex / 32);
        const auto mask = std::uint32_t { 1 } << static_cast<unsigned> (parameterIndex % 32);
        if (gestureIsStarting)
            startedWords[word].fetch_or (mask, std::memory_order_release);
        else
            endedWords[word].fetch_or (mask, std::memory_order_release);
        pending.store (true, std::memory_order_release);
    }

    void drainEvents (int trackId, int deviceId, int parameterCount,
                      std::vector<PluginParameterGesture>& out)
    {
        if (! pending.exchange (false, std::memory_order_acq_rel))
            return;
        const int clampedCount = std::min (parameterCount, maxObservedParameters);
        for (std::size_t word = 0; word < wordCount; ++word)
        {
            const auto started = startedWords[word].exchange (0, std::memory_order_acq_rel);
            const auto ended = endedWords[word].exchange (0, std::memory_order_acq_rel);
            const auto touched = touchedWords[word].exchange (0, std::memory_order_acq_rel);
            if ((started | ended | touched) == 0)
                continue;
            for (int bit = 0; bit < 32; ++bit)
            {
                const int paramIdx = static_cast<int> (word) * 32 + bit;
                if (paramIdx >= clampedCount)
                    break;
                const auto mask = std::uint32_t { 1 } << static_cast<unsigned> (bit);
                if ((started & mask) != 0)
                    out.push_back ({ trackId, deviceId, paramIdx, PluginParameterGesture::Kind::Started });
                if ((touched & mask) != 0 && (started & mask) == 0)
                    out.push_back ({ trackId, deviceId, paramIdx, PluginParameterGesture::Kind::Touched });
                if ((ended & mask) != 0)
                    out.push_back ({ trackId, deviceId, paramIdx, PluginParameterGesture::Kind::Ended });
            }
        }
    }

private:
    static constexpr int maxObservedParameters = 4096;
    static constexpr std::size_t wordCount = (maxObservedParameters + 31) / 32;
    juce::AudioProcessor& processor;
    std::vector<juce::AudioProcessorParameter*> observed;
    std::atomic<bool> suppressed { false };
    std::atomic<bool> pending { false };
    std::array<std::atomic<std::uint32_t>, wordCount> startedWords {}, endedWords {}, touchedWords {};
};

namespace
{
void attachDeviceParameterObserver (
    juce::AudioProcessorGraph::Node::Ptr node,
    std::shared_ptr<AudioEngine::DeviceParameterObserver>& observer)
{
    if (node != nullptr)
        if (auto* processor = node->getProcessor())
            observer = std::make_shared<AudioEngine::DeviceParameterObserver> (*processor);
}
}

void AudioEngine::addDevice (int trackId, const juce::PluginDescription& desc,
                             std::function<void (const juce::String&, int)> onDone,
                             int insertionIndex, bool allowDuplicate)
{
    auto* track = find (trackId);
    if (track == nullptr) { onDone ("Track does not exist.", 0); return; }
    if (track->isMaster && desc.isInstrument) { onDone ("The Master track only accepts effects.", 0); return; }
    if (track->audioTrack && desc.isInstrument) { onDone ("Audio channels only accept effects.", 0); return; }

    const auto pluginIdentifier = desc.createIdentifierString();
    if (! allowDuplicate)
        for (const auto& device : find (trackId)->devices)
            if (device.pluginIdentifier == pluginIdentifier)
            {
                onDone ({}, device.id);
                return;
            }

    const auto pendingKey = std::make_pair (trackId, pluginIdentifier.toStdString());
    if (! pendingPluginLoads.insert (pendingKey).second)
    {
        onDone ("This plugin is already loading on this track.", 0);
        return;
    }

    double sampleRate = 44100.0;
    int blockSize = 512;
    if (auto* dev = deviceManager.getCurrentAudioDevice())
    {
        sampleRate = dev->getCurrentSampleRate();
        blockSize  = dev->getCurrentBufferSizeSamples();
    }

    auto instance = std::make_shared<std::unique_ptr<RemotePluginProcessor>>();
    auto loadError = std::make_shared<juce::String>();
    audioLoadPool.addJob ([this, desc, sampleRate, blockSize, trackId, pluginIdentifier,
                           pendingKey, onDone, insertionIndex, allowDuplicate, instance, loadError]
    {
        *instance = RemotePluginProcessor::create (desc, sampleRate, blockSize, *loadError);
        if (! juce::MessageManager::callAsync (
            [this, trackId, pluginIdentifier, pendingKey, onDone, insertionIndex, allowDuplicate,
             instance, loadError]
        {
            pendingPluginLoads.erase (pendingKey);
            auto* t = find (trackId);
            if (*instance == nullptr || t == nullptr)
            {
                onDone (loadError->isNotEmpty() ? *loadError : "Failed to load the plugin.", 0);
                return;
            }

            Device d;
            d.id = nextDeviceId++;
            d.name = (*instance)->getName();
            d.pluginIdentifier = pluginIdentifier;
            d.instrument = (*instance)->isInstrument();
            const auto failureCallback = onPluginCrashed;
            (*instance)->setFailureCallback ([failureCallback, trackId, deviceId = d.id]
                                             (const juce::String& name,
                                              const juce::String& failureReason)
            {
                if (failureCallback)
                    failureCallback (trackId, deviceId, name, failureReason);
            });
            d.node = seqGraph.addNode (std::move (*instance));
            if (d.node == nullptr)
            {
                onDone ("Could not add the plugin to the audio graph.", 0);
                return;
            }
            attachDeviceParameterObserver (d.node, d.parameterObserver);

            if (d.instrument)
            {
                // One instrument per track: the new one replaces the previous one.
                if (! t->devices.empty() && t->devices.front().instrument)
                {
                    static_cast<TrackAutomationProcessor*> (t->automationProcessor)->clearBindings();
                    d.groupId = t->devices.front().groupId;
                    seqGraph.removeNode (t->devices.front().node->nodeID);
                    t->devices.erase (t->devices.begin());
                }
                t->devices.insert (t->devices.begin(), d);
            }
            else
            {
                if (insertionIndex < 0)
                    t->devices.push_back (d);
                else
                {
                    const int firstEffect = ! t->devices.empty() && t->devices.front().instrument ? 1 : 0;
                    const int index = std::clamp (insertionIndex, firstEffect,
                                                  static_cast<int> (t->devices.size()));
                    t->devices.insert (t->devices.begin() + index, d);
                }
            }

            rewire (*t);
            onDone ({}, d.id);
        }))
            juce::Logger::writeToLog ("AudioEngine: Could not publish the plugin load result.");
    });
}

int AudioEngine::installNativeInstrument (int trackId, const juce::String& name,
                                          const juce::String& identifier,
                                          std::unique_ptr<juce::AudioProcessor> processor)
{
    auto* track = find (trackId);
    if (track == nullptr || track->isMaster || track->audioTrack || processor == nullptr)
        return 0;

    for (const auto& device : track->devices)
        if (device.pluginIdentifier == identifier)
            return device.id;

    Device device;
    device.id = nextDeviceId++;
    device.name = name;
    device.pluginIdentifier = identifier;
    device.instrument = true;
    device.node = seqGraph.addNode (std::move (processor));
    if (device.node == nullptr)
        return 0;
    attachDeviceParameterObserver (device.node, device.parameterObserver);

    if (! track->devices.empty() && track->devices.front().instrument)
    {
        static_cast<TrackAutomationProcessor*> (track->automationProcessor)->clearBindings();
        device.groupId = track->devices.front().groupId;
        seqGraph.removeNode (track->devices.front().node->nodeID);
        track->devices.erase (track->devices.begin());
    }

    track->devices.insert (track->devices.begin(), std::move (device));
    rewire (*track);
    return track->devices.front().id;
}

int AudioEngine::addDrumRack (int trackId)
{
    return installNativeInstrument (
        trackId, "Drum Master", drumRackPluginIdentifier, std::make_unique<DrumRackProcessor>());
}

int AudioEngine::addSampleMaster (int trackId)
{
    auto processor = std::make_unique<SampleMasterProcessor>();
    processor->setProjectScale (currentProjectScale);
    return installNativeInstrument (
        trackId, "Sample Master", sampleMasterPluginIdentifier, std::move (processor));
}

void AudioEngine::setProjectScale (roll::Scale scale)
{
    currentProjectScale = scale;
    for (auto& [trackId, track] : tracks)
    {
        juce::ignoreUnused (trackId);
        for (auto& device : track.devices)
        {
            if (device.node != nullptr)
                if (auto* sampler = dynamic_cast<SampleMasterProcessor*> (device.node->getProcessor()))
                    sampler->setProjectScale (scale);
        }
    }
}

int AudioEngine::addUtility (int trackId)
{
    return addNativeEffect (trackId, utilityPluginIdentifier);
}

int AudioEngine::addNativeEffect (int trackId, const juce::String& identifier, int insertionIndex,
                                  bool allowDuplicate)
{
    auto* track = find (trackId);
    if (track == nullptr || ! isNativeEffectIdentifier (identifier))
        return 0;
    if (! allowDuplicate)
        for (const auto& device : track->devices)
            if (device.pluginIdentifier == identifier)
                return device.id;

    Device device;
    device.id = nextDeviceId++;
    device.pluginIdentifier = identifier;
    device.instrument = false;
    if (identifier == utilityPluginIdentifier)
    {
        device.name = "Volume Master";
        device.node = seqGraph.addNode (std::make_unique<UtilityProcessor>());
    }
    else if (identifier == harmonicMasterPluginIdentifier)
    {
        device.name = "Harmonic Master";
        device.node = seqGraph.addNode (std::make_unique<HarmonicMasterProcessor>());
    }
    else if (identifier == compMasterPluginIdentifier)
    {
        device.name = "Comp Master";
        device.node = seqGraph.addNode (std::make_unique<CompMasterProcessor>());
    }
    else if (identifier == chainMasterPluginIdentifier)
    {
        device.name = "Chain Master";
        device.node = seqGraph.addNode (std::make_unique<ChainMasterProcessor>());
    }
    else if (identifier == chorusMasterPluginIdentifier)
    {
        device.name = "Chorus Master";
        device.node = seqGraph.addNode (std::make_unique<ChorusMasterProcessor>());
    }
    else if (identifier == eqMasterPluginIdentifier)
    {
        device.name = "EQ Master";
        device.node = seqGraph.addNode (std::make_unique<EqMasterProcessor>());
    }
    else if (identifier == delayMasterPluginIdentifier)
    {
        device.name = "Delay Master";
        device.node = seqGraph.addNode (std::make_unique<DelayMasterProcessor>());
    }
    else if (identifier == echoMasterPluginIdentifier)
    {
        device.name = "Echo Master";
        device.node = seqGraph.addNode (std::make_unique<EchoMasterProcessor>());
    }
    else if (identifier == reverbMasterPluginIdentifier)
    {
        device.name = "Reverb Master";
        device.node = seqGraph.addNode (std::make_unique<ReverbMasterProcessor>());
    }
    else if (identifier == scopeMasterPluginIdentifier)
    {
        device.name = "Scope Master";
        device.node = seqGraph.addNode (std::make_unique<ScopeMasterProcessor>());
    }
    else if (identifier == filterMasterPluginIdentifier)
    {
        device.name = "Filter Master";
        device.node = seqGraph.addNode (std::make_unique<FilterMasterProcessor>());
    }
    else if (identifier == meterMasterPluginIdentifier)
    {
        device.name = "Meter Master";
        device.node = seqGraph.addNode (std::make_unique<MeterMasterProcessor>());
    }
    else
    {
        return 0;
    }
    if (device.node == nullptr)
        return 0;
    if (track->isReturn)
        if (auto* processor = device.node->getProcessor())
            for (auto* parameter : processor->getParameters())
                if (auto* parameterWithId =
                        dynamic_cast<juce::AudioProcessorParameterWithID*> (parameter);
                    parameterWithId != nullptr && parameterWithId->paramID == "mix")
                    parameter->setValueNotifyingHost (1.0f);
    attachDeviceParameterObserver (device.node, device.parameterObserver);

    const int firstEffect = ! track->devices.empty() && track->devices.front().instrument ? 1 : 0;
    const int index = insertionIndex < 0
        ? static_cast<int> (track->devices.size())
        : std::clamp (insertionIndex, firstEffect, static_cast<int> (track->devices.size()));
    track->devices.insert (track->devices.begin() + index, std::move (device));
    rewire (*track);
    return track->devices[static_cast<std::size_t> (index)].id;
}

void AudioEngine::addPadEffect (int trackId, int rackDeviceId, int pad,
                                const juce::PluginDescription& description,
                                std::function<void (const juce::String&)> onDone)
{
    auto* track = find (trackId);
    auto* rack = track != nullptr
        ? [&]() -> DrumRackProcessor*
          {
              for (auto& device : track->devices)
                  if (device.id == rackDeviceId)
                      return dynamic_cast<DrumRackProcessor*> (device.node->getProcessor());
              return nullptr;
          }()
        : nullptr;
    if (rack == nullptr || pad < 0 || pad >= DrumRackProcessor::numPads || description.isInstrument)
    {
        onDone ("Select a valid effect and a Drum Master pad.");
        return;
    }

    double sampleRate = 44100.0;
    int blockSize = 512;
    if (auto* device = deviceManager.getCurrentAudioDevice())
    {
        sampleRate = device->getCurrentSampleRate();
        blockSize = device->getCurrentBufferSizeSamples();
    }

    auto instance = std::make_shared<std::unique_ptr<RemotePluginProcessor>>();
    auto loadError = std::make_shared<juce::String>();
    audioLoadPool.addJob ([this, trackId, rackDeviceId, pad, description, onDone,
                           sampleRate, blockSize, instance, loadError]
    {
        *instance = RemotePluginProcessor::create (description, sampleRate, blockSize, *loadError);
        if (! juce::MessageManager::callAsync (
            [this, trackId, rackDeviceId, pad, description, onDone, instance, loadError]
        {
            auto* targetTrack = find (trackId);
            DrumRackProcessor* targetRack = nullptr;
            if (targetTrack != nullptr)
                for (auto& device : targetTrack->devices)
                    if (device.id == rackDeviceId)
                        targetRack = dynamic_cast<DrumRackProcessor*> (device.node->getProcessor());

            if (*instance == nullptr || targetRack == nullptr)
            {
                onDone (loadError->isNotEmpty() ? *loadError : "The Drum Master is no longer available.");
                return;
            }

            const auto failureCallback = onPluginCrashed;
            (*instance)->setFailureCallback ([failureCallback, trackId, rackDeviceId]
                                             (const juce::String& name,
                                              const juce::String& failureReason)
            {
                if (failureCallback)
                    failureCallback (trackId, rackDeviceId, name, failureReason);
            });
            juce::String addError;
            if (! targetRack->addPadEffect (pad, description, std::move (*instance), addError))
            {
                onDone (addError);
                return;
            }
            onDone ({});
        }))
            juce::Logger::writeToLog ("AudioEngine: Could not publish the effect load result.");
    });
}

void AudioEngine::addNativePadEffect (int trackId, int rackDeviceId, int pad,
                                      const juce::String& identifier,
                                      std::function<void (const juce::String&)> onDone)
{
    auto* track = find (trackId);
    DrumRackProcessor* rack = nullptr;
    if (track != nullptr)
        for (auto& device : track->devices)
            if (device.id == rackDeviceId)
                rack = dynamic_cast<DrumRackProcessor*> (device.node->getProcessor());

    if (! isNativeEffectIdentifier (identifier) || rack == nullptr
        || ! juce::isPositiveAndBelow (pad, DrumRackProcessor::numPads))
    {
        onDone ("Select a valid effect and a Drum Master pad.");
        return;
    }

    auto instance = std::make_shared<std::unique_ptr<juce::AudioProcessor>>();
    auto description = std::make_shared<juce::PluginDescription>();
    auto loadError = std::make_shared<juce::String>();
    audioLoadPool.addJob ([this, trackId, rackDeviceId, pad, identifier, onDone,
                           instance, description, loadError]
    {
        *instance = createNativeAudioEffectProcessor (identifier);
        if (*instance != nullptr)
            *description = createNativeAudioEffectDescription (identifier, **instance);
        else
            *loadError = "Select a valid audio effect.";

        if (! juce::MessageManager::callAsync (
                [this, trackId, rackDeviceId, pad, onDone, instance, description, loadError]
        {
            auto* targetTrack = find (trackId);
            DrumRackProcessor* targetRack = nullptr;
            if (targetTrack != nullptr)
                for (auto& device : targetTrack->devices)
                    if (device.id == rackDeviceId)
                        targetRack = dynamic_cast<DrumRackProcessor*> (device.node->getProcessor());

            if (*instance == nullptr || targetRack == nullptr)
            {
                onDone (loadError->isNotEmpty() ? *loadError
                                               : "The Drum Master is no longer available.");
                return;
            }

            juce::String addError;
            if (! targetRack->addPadEffect (pad, *description, std::move (*instance), addError))
            {
                onDone (addError);
                return;
            }
            onDone ({});
        }))
            juce::Logger::writeToLog ("AudioEngine: Could not publish the native pad effect.");
    });
}

std::unique_ptr<juce::AudioProcessorEditor> AudioEngine::createPadEffectEditor (
    int trackId, int rackDeviceId, int pad, int effectIndex)
{
    auto* track = find (trackId);
    if (track == nullptr)
        return nullptr;
    for (auto& device : track->devices)
        if (device.id == rackDeviceId)
            if (auto* rack = dynamic_cast<DrumRackProcessor*> (device.node->getProcessor()))
                if (auto processor = rack->padEffectProcessor (pad, effectIndex);
                    processor != nullptr && processor->hasEditor())
                    return std::unique_ptr<juce::AudioProcessorEditor> (processor->createEditorAndMakeActive());
    return nullptr;
}

void AudioEngine::removeDevice (int trackId, int deviceId)
{
    auto* t = find (trackId);
    if (t == nullptr) return;

    static_cast<TrackAutomationProcessor*> (t->automationProcessor)->clearBindings();
    for (auto it = t->devices.begin(); it != t->devices.end(); ++it)
        if (it->id == deviceId)
        {
            seqGraph.removeNode (it->node->nodeID);
            t->devices.erase (it);
            break;
        }

    std::map<int, int> groupSizes;
    for (const auto& device : t->devices)
        if (device.groupId > 0)
            ++groupSizes[device.groupId];
    for (auto& device : t->devices)
        if (device.groupId > 0 && groupSizes[device.groupId] < 2)
            device.groupId = 0;

    rewire (*t);
}

bool AudioEngine::moveDevice (int trackId, int deviceId, int direction)
{
    if (direction != -1 && direction != 1)
        return false;

    auto* t = find (trackId);
    if (t == nullptr)
        return false;

    const auto device = std::find_if (t->devices.begin(), t->devices.end(),
        [deviceId] (const Device& candidate) { return candidate.id == deviceId; });
    if (device == t->devices.end())
        return false;

    const auto index = static_cast<std::ptrdiff_t> (device - t->devices.begin());
    const auto targetIndex = index + direction;
    if (targetIndex < 0 || targetIndex >= static_cast<std::ptrdiff_t> (t->devices.size()))
        return false;

    auto target = t->devices.begin() + targetIndex;
    if (device->instrument || target->instrument || device->groupId > 0 || target->groupId > 0)
        return false;

    std::iter_swap (device, target);
    rewire (*t);
    return true;
}

bool AudioEngine::reorderDevice (int trackId, int deviceId, int targetDeviceId, bool afterTarget)
{
    auto* t = find (trackId);
    if (t == nullptr || deviceId == targetDeviceId)
        return false;

    const auto source = std::find_if (t->devices.begin(), t->devices.end(),
        [deviceId] (const Device& candidate) { return candidate.id == deviceId; });
    const auto target = std::find_if (t->devices.begin(), t->devices.end(),
        [targetDeviceId] (const Device& candidate) { return candidate.id == targetDeviceId; });
    if (source == t->devices.end() || target == t->devices.end()
        || source->instrument || target->instrument
        || source->groupId > 0 || target->groupId > 0)
        return false;

    const auto sourceIndex = static_cast<std::ptrdiff_t> (source - t->devices.begin());
    const auto targetIndex = static_cast<std::ptrdiff_t> (target - t->devices.begin());
    auto insertIndex = targetIndex + (afterTarget ? 1 : 0);
    if (sourceIndex < insertIndex)
        --insertIndex;
    if (insertIndex == sourceIndex)
        return false;

    auto device = std::move (*source);
    t->devices.erase (source);
    t->devices.insert (t->devices.begin() + insertIndex, std::move (device));
    rewire (*t);
    return true;
}

bool AudioEngine::groupDevices (int trackId, const std::vector<int>& deviceIds)
{
    auto* t = find (trackId);
    if (t == nullptr || deviceIds.size() < 2)
        return false;

    const std::set<int> selected (deviceIds.begin(), deviceIds.end());
    if (selected.size() != deviceIds.size())
        return false;

    std::vector<std::size_t> indices;
    indices.reserve (deviceIds.size());
    for (const auto id : selected)
    {
        const auto found = std::find_if (t->devices.begin(), t->devices.end(),
            [id] (const Device& device) { return device.id == id; });
        if (found == t->devices.end())
            return false;
        indices.push_back (static_cast<std::size_t> (found - t->devices.begin()));
    }

    std::sort (indices.begin(), indices.end());
    if (indices.back() - indices.front() + 1 != indices.size())
        return false;
    if (std::any_of (indices.begin(), indices.end(),
                     [t] (std::size_t index) { return t->devices[index].instrument && index != 0; }))
        return false;

    for (std::size_t i = 0; i < t->devices.size(); ++i)
        if (indices.front() <= i && i <= indices.back()
            && t->devices[i].groupId > 0 && ! selected.contains (t->devices[i].id))
            return false;

    for (const auto& device : t->devices)
        if (device.groupId > 0 && selected.contains (device.id))
            for (const auto& member : t->devices)
                if (member.groupId == device.groupId && ! selected.contains (member.id))
                    return false;

    const int groupId = nextDeviceGroupId++;
    for (const auto index : indices)
        t->devices[index].groupId = groupId;

    return true;
}

bool AudioEngine::ungroupDevices (int trackId, const std::vector<int>& deviceIds)
{
    auto* t = find (trackId);
    if (t == nullptr || deviceIds.empty())
        return false;

    std::set<int> groupIds;
    for (const auto id : deviceIds)
        for (const auto& device : t->devices)
            if (device.id == id && device.groupId > 0)
                groupIds.insert (device.groupId);

    if (groupIds.empty())
        return false;

    for (auto& device : t->devices)
        if (groupIds.contains (device.groupId))
            device.groupId = 0;

    return true;
}

void AudioEngine::setDeviceBypassed (int trackId, int deviceId, bool bypassed)
{
    if (auto* t = find (trackId))
        for (std::size_t i = 0; i < t->devices.size(); ++i)
            if (t->devices[i].id == deviceId)
            {
                t->devices[i].node->setBypassed (bypassed);
                if (t->automationProcessor != nullptr)
                    static_cast<TrackAutomationProcessor*> (t->automationProcessor)
                        ->setManualBypassState (static_cast<int> (i), bypassed);
                break;
            }
}

bool AudioEngine::setChainMasterSidechainTrack (int targetTrackId, int deviceId, int sourceTrackId)
{
    auto* target = find (targetTrackId);
    if (target == nullptr)
        return false;
    for (auto& device : target->devices)
    {
        if (device.id != deviceId || device.node == nullptr)
            continue;
        if (auto* chain = dynamic_cast<ChainMasterProcessor*> (device.node->getProcessor()))
        {
            int resolvedSourceId = 0;
            if (sourceTrackId > 0 && sourceTrackId != targetTrackId && target->parentGroupId != sourceTrackId)
                if (const auto* source = find (sourceTrackId); source != nullptr && ! source->isMaster)
                    resolvedSourceId = sourceTrackId;

            if (chain->getSidechainSourceTrackId() != resolvedSourceId)
            {
                chain->setSidechainSourceTrackId (resolvedSourceId);
                rewireChainSidechains();
            }
            return true;
        }
    }
    return false;
}

int AudioEngine::chainMasterSidechainTrack (int targetTrackId, int deviceId) const
{
    if (const auto* target = find (targetTrackId))
        for (const auto& device : target->devices)
            if (device.id == deviceId && device.node != nullptr)
                if (const auto* chain = dynamic_cast<const ChainMasterProcessor*> (device.node->getProcessor()))
                    return chain->getSidechainSourceTrackId();
    return 0;
}

std::vector<int> AudioEngine::activeSidechainSourcesForTrack (int targetTrackId) const
{
    std::vector<int> sources;
    if (const auto* target = find (targetTrackId))
        for (const auto& device : target->devices)
            if (device.node != nullptr)
                if (const auto* chain = dynamic_cast<const ChainMasterProcessor*> (device.node->getProcessor()))
                {
                    const int srcId = chain->getSidechainSourceTrackId();
                    if (srcId > 0 && std::find (sources.begin(), sources.end(), srcId) == sources.end())
                        sources.push_back (srcId);
                }
    return sources;
}

std::vector<DeviceInfo> AudioEngine::devices (int trackId) const
{
    std::vector<DeviceInfo> out;
    if (auto* t = find (trackId))
        for (const auto& d : t->devices)
        {
            DeviceInfo info { d.id, d.name, d.pluginIdentifier, d.instrument, d.node->isBypassed(), d.groupId };
            if (auto* processor = d.node->getProcessor())
            {
                const auto parameters = processor->getParameters();
                for (int index = 0; index < parameters.size(); ++index)
                {
                    auto* parameter = parameters[index];
                    if (parameter == nullptr || ! parameter->isAutomatable())
                        continue;
                    info.automatableParameters.push_back (
                        { index, canonicalParameterId (parameter, index),
                          parameter->getName (64), parameter->getValue() });
                }
            }
            out.push_back (std::move (info));
        }
    return out;
}

juce::String AudioEngine::pluginParameterValueText (
    int trackId, const roll::AutomationTarget& target, double normalizedValue) const
{
    const auto* track = find (trackId);
    if (track == nullptr || target.type != roll::AutomationParameterType::PluginParameter)
        return {};

    int deviceIndex = 0;
    for (const auto& device : track->devices)
    {
        const bool matchesDevice = device.pluginIdentifier
                == juce::String::fromUTF8 (target.pluginIdentifier.c_str())
            && (target.deviceIndex < 0 || target.deviceIndex == deviceIndex);
        ++deviceIndex;
        if (! matchesDevice || device.node == nullptr)
            continue;

        auto* processor = device.node->getProcessor();
        if (processor == nullptr)
            return {};
        int parameterIndex = 0;
        for (auto* parameter : processor->getParameters())
        {
            if (parameter == nullptr || ! parameter->isAutomatable())
            {
                ++parameterIndex;
                continue;
            }
            const auto* hosted = dynamic_cast<const juce::HostedAudioProcessorParameter*> (parameter);
            const auto* parameterWithId =
                dynamic_cast<const juce::AudioProcessorParameterWithID*> (parameter);
            const auto parameterId = hosted != nullptr ? hosted->getParameterID()
                : parameterWithId != nullptr ? parameterWithId->paramID : juce::String();
            const bool matchesParameter = ! target.parameterId.empty()
                ? parameterId == juce::String::fromUTF8 (target.parameterId.c_str())
                : parameterIndex == target.parameterIndex;
            if (matchesParameter)
                return parameter->getText (static_cast<float> (
                    std::clamp (normalizedValue, 0.0, 1.0)), 48);
            ++parameterIndex;
        }
    }
    return {};
}

std::vector<PluginParameterGesture> AudioEngine::consumePluginParameterGestures()
{
    std::vector<PluginParameterGesture> gestures;
    for (auto& [trackId, track] : tracks)
        for (auto& device : track.devices)
        {
            if (device.node == nullptr)
                continue;
            auto* processor = device.node->getProcessor();
            if (processor == nullptr)
                continue;
            if (device.parameterObserver != nullptr)
                device.parameterObserver->drainEvents (
                    trackId, device.id, processor->getParameters().size(), gestures);
            if (auto* remote = dynamic_cast<RemotePluginProcessor*> (processor))
                for (const auto& event : remote->consumeParameterGestureEvents())
                {
                    auto kind = PluginParameterGesture::Kind::Started;
                    switch (event.kind)
                    {
                        case RemotePluginProcessor::ParameterGestureEvent::Kind::Started:
                            kind = PluginParameterGesture::Kind::Started;
                            break;
                        case RemotePluginProcessor::ParameterGestureEvent::Kind::Ended:
                            kind = PluginParameterGesture::Kind::Ended;
                            break;
                        case RemotePluginProcessor::ParameterGestureEvent::Kind::Touched:
                            kind = PluginParameterGesture::Kind::Touched;
                            break;
                    }
                    gestures.push_back ({ trackId, device.id, event.parameterIndex, kind });
                }
        }
    return gestures;
}

std::vector<PluginState> AudioEngine::getPluginStates (
    const std::vector<int>& trackIds, const std::vector<PluginState>& reusableStates,
    bool* stateCaptureSucceeded, juce::String* stateCaptureError)
{
    if (stateCaptureSucceeded != nullptr)
        *stateCaptureSucceeded = true;
    if (stateCaptureError != nullptr)
        stateCaptureError->clear();

    std::vector<PluginState> states;
    for (auto& [trackId, track] : tracks)
    {
        if (! trackIds.empty()
            && std::find (trackIds.begin(), trackIds.end(), trackId) == trackIds.end())
            continue;

        for (size_t order = 0; order < track.devices.size(); ++order)
        {
            const auto& device = track.devices[order];
            PluginState state;
            state.trackId = trackId;
            state.order = static_cast<int> (order);
            state.identifier = device.pluginIdentifier;
            state.bypassed = device.node->isBypassed();
            state.groupId = device.groupId;
            const auto reusable = std::find_if (reusableStates.begin(), reusableStates.end(),
                [trackId, &state] (const PluginState& candidate)
                {
                    return candidate.trackId == trackId
                        && candidate.identifier == state.identifier;
                });
            if (reusable != reusableStates.end())
                state.state = reusable->state;
            else if (auto* processor = device.node->getProcessor())
            {
                if (stateCaptureSucceeded != nullptr)
                {
                    if (auto* remote = dynamic_cast<RemotePluginProcessor*> (processor))
                    {
                        juce::String error;
                        if (! remote->captureLatestStateInformation (state.state, &error))
                        {
                            *stateCaptureSucceeded = false;
                            if (stateCaptureError != nullptr)
                                *stateCaptureError = device.name + ": " + error;
                            return states;
                        }
                    }
                    else
                        processor->getStateInformation (state.state);
                }
                else
                    processor->getStateInformation (state.state);
            }
            states.push_back (std::move (state));
        }
    }
    return states;
}

bool AudioEngine::restorePluginState (int trackId, int deviceId, const juce::MemoryBlock& state)
{
    if (auto* track = find (trackId))
        for (auto& device : track->devices)
            if (device.id == deviceId)
                if (auto* processor = device.node->getProcessor())
                {
                    if (device.parameterObserver != nullptr)
                        device.parameterObserver->setSuppressed (true);
                    if (state.getSize() > 0)
                        processor->setStateInformation (state.getData(), static_cast<int> (state.getSize()));
                    if (device.parameterObserver != nullptr)
                        device.parameterObserver->setSuppressed (false);
                    if (auto* remote = dynamic_cast<RemotePluginProcessor*> (processor);
                        remote != nullptr && remote->hasFailed())
                        return false;
                    if (auto* rack = dynamic_cast<DrumRackProcessor*> (processor))
                        return rack->stateRestoreSucceeded();
                    if (auto* sampler = dynamic_cast<SampleMasterProcessor*> (processor))
                    {
                        sampler->setProjectScale (currentProjectScale);
                        return sampler->stateRestoreSucceeded();
                    }
                    if (dynamic_cast<ChainMasterProcessor*> (processor) != nullptr)
                        rewireChainSidechains();
                    return true;
                }
    return false;
}

AudioEngine::IsolatedEditorResult AudioEngine::showIsolatedDeviceEditor (
    int trackId, int deviceId, int editorX, int editorY)
{
#if defined(_WIN32)
    auto* track = find (trackId);
    if (track == nullptr)
        return IsolatedEditorResult::notIsolated;

    for (auto& device : track->devices)
        if (device.id == deviceId)
            if (auto* remote = dynamic_cast<RemotePluginProcessor*> (device.node->getProcessor()))
            {
                if (! remote->hasEditor())
                    return IsolatedEditorResult::noEditor;
                return remote->showEditor (editorX, editorY) ? IsolatedEditorResult::opened
                                                              : IsolatedEditorResult::failed;
            }
#else
    juce::ignoreUnused (trackId, deviceId, editorX, editorY);
#endif

    return IsolatedEditorResult::notIsolated;
}

AudioEngine::IsolatedEditorResult AudioEngine::showIsolatedPadEffectEditor (
    int trackId, int rackDeviceId, int pad, int effectIndex, int editorX, int editorY)
{
#if defined(_WIN32)
    auto* track = find (trackId);
    if (track == nullptr)
        return IsolatedEditorResult::notIsolated;

    for (auto& device : track->devices)
        if (device.id == rackDeviceId)
            if (auto* rack = dynamic_cast<DrumRackProcessor*> (device.node->getProcessor()))
                if (auto processor = rack->padEffectProcessor (pad, effectIndex))
                    if (auto* remote = dynamic_cast<RemotePluginProcessor*> (processor.get()))
                    {
                        if (! remote->hasEditor())
                            return IsolatedEditorResult::noEditor;
                        return remote->showEditor (editorX, editorY) ? IsolatedEditorResult::opened
                                                                      : IsolatedEditorResult::failed;
                    }
#else
    juce::ignoreUnused (trackId, rackDeviceId, pad, effectIndex, editorX, editorY);
#endif

    return IsolatedEditorResult::notIsolated;
}

std::unique_ptr<juce::AudioProcessorEditor> AudioEngine::createDeviceEditor (int trackId, int deviceId)
{
    if (auto* t = find (trackId))
        for (auto& d : t->devices)
            if (d.id == deviceId)
            {
                auto* proc = d.node->getProcessor();
                if (proc->hasEditor())
                    return std::unique_ptr<juce::AudioProcessorEditor> (proc->createEditorAndMakeActive());
            }
    return nullptr;
}

juce::AudioProcessor* AudioEngine::deviceProcessor (int trackId, int deviceId) const
{
    if (const auto* t = find (trackId))
        for (const auto& d : t->devices)
            if (d.id == deviceId && d.node != nullptr)
                return d.node->getProcessor();
    return nullptr;
}

DeviceParameterBridge AudioEngine::deviceParameterBridge (int trackId, int deviceId) const
{
    DeviceParameterBridge bridge;
    auto* processor = deviceProcessor (trackId, deviceId);
    if (processor == nullptr)
        return bridge;

    const auto findParam = [processor] (const juce::String& targetId) -> juce::AudioProcessorParameter*
    {
        if (targetId.isEmpty())
            return nullptr;
        const auto params = processor->getParameters();
        for (int index = 0; index < params.size(); ++index)
        {
            auto* param = params[index];
            if (param != nullptr && canonicalParameterId (param, index) == targetId)
                return param;
        }
        return nullptr;
    };

    bridge.hasParameter = [findParam] (const juce::String& id) { return findParam (id) != nullptr; };
    bridge.getNormalized = [findParam] (const juce::String& id, float fallback)
    {
        if (auto* p = findParam (id))
            return p->getValue();
        return fallback;
    };
    bridge.getDefaultNormalized = [findParam] (const juce::String& id)
    {
        if (auto* p = findParam (id))
            return p->getDefaultValue();
        return 0.5f;
    };
    bridge.getValueText = [findParam] (const juce::String& id) -> juce::String
    {
        if (auto* p = findParam (id))
            return p->getCurrentValueAsText();
        return {};
    };
    bridge.beginGesture = [findParam] (const juce::String& id)
    {
        if (auto* p = findParam (id))
            p->beginChangeGesture();
    };
    bridge.setNormalized = [findParam] (const juce::String& id, float normalized)
    {
        if (auto* p = findParam (id))
            p->setValueNotifyingHost (normalized);
    };
    bridge.endGesture = [findParam] (const juce::String& id)
    {
        if (auto* p = findParam (id))
            p->endChangeGesture();
    };
    return bridge;
}

DeviceTelemetry AudioEngine::deviceTelemetry (int trackId, int deviceId) const
{
    DeviceTelemetry telemetry;
    const auto* track = find (trackId);
    if (track == nullptr)
        return telemetry;
    juce::AudioProcessor* processor = nullptr;
    for (const auto& device : track->devices)
        if (device.id == deviceId && device.node != nullptr)
        {
            telemetry.bypassed = device.node->isBypassed();
            processor = device.node->getProcessor();
            break;
        }
    if (processor == nullptr)
        return telemetry;

    if (const auto* harmonic = dynamic_cast<const HarmonicMasterProcessor*> (processor))
    {
        telemetry.outputLeft = harmonic->getOutputPeak (0);
        telemetry.outputRight = harmonic->getOutputPeak (1);
    }
    else if (const auto* comp = dynamic_cast<const CompMasterProcessor*> (processor))
    {
        telemetry.inputPeak = std::max (comp->inputPeak (0), comp->inputPeak (1));
        telemetry.outputLeft = comp->outputPeak (0);
        telemetry.outputRight = comp->outputPeak (1);
        telemetry.gainReductionDb = comp->gainReductionDb();
    }
    else if (const auto* utility = dynamic_cast<const UtilityProcessor*> (processor))
    {
        telemetry.outputLeft = utility->outputPeak (0);
        telemetry.outputRight = utility->outputPeak (1);
        telemetry.phase = static_cast<float> (
            std::fmod (utility->modulationPhase() / juce::MathConstants<double>::twoPi, 1.0));
    }
    else if (const auto* chain = dynamic_cast<const ChainMasterProcessor*> (processor))
    {
        telemetry.inputPeak = chain->sidechainLevel();
        telemetry.outputLeft = chain->outputLevel();
        telemetry.outputRight = chain->outputLevel();
        telemetry.gainReductionDb = -juce::Decibels::gainToDecibels (
            std::max (1.0f - chain->currentGainReduction(), 0.01f));
        telemetry.phase = chain->phase();
        for (int i = 0; i < 32; ++i)
            telemetry.trace[static_cast<std::size_t> (i)] = chain->envelopeValueAt (static_cast<float> (i) / 31.0f);
        telemetry.traceCount = 32;
    }
    else if (const auto* chorus = dynamic_cast<const ChorusMasterProcessor*> (processor))
    {
        telemetry.phase = chorus->phase();
        telemetry.outputLeft = chorus->getOutputPeak (0);
        telemetry.outputRight = chorus->getOutputPeak (1);
    }
    else if (const auto* eq = dynamic_cast<const EqMasterProcessor*> (processor))
    {
        telemetry.outputLeft = eq->getOutputPeak (0);
        telemetry.outputRight = eq->getOutputPeak (1);
    }
    else if (const auto* filter = dynamic_cast<const FilterMasterProcessor*> (processor))
    {
        telemetry.outputLeft = filter->getOutputPeak (0);
        telemetry.outputRight = filter->getOutputPeak (1);
    }
    else if (const auto* delay = dynamic_cast<const DelayMasterProcessor*> (processor))
    {
        telemetry.outputLeft = delay->getOutputPeakLeft();
        telemetry.outputRight = delay->getOutputPeakRight();
    }
    else if (const auto* echo = dynamic_cast<const EchoMasterProcessor*> (processor))
    {
        telemetry.outputLeft = echo->getOutputPeakLeft();
        telemetry.outputRight = echo->getOutputPeakRight();
    }
    else if (const auto* reverb = dynamic_cast<const ReverbMasterProcessor*> (processor))
    {
        telemetry.outputLeft = reverb->getOutputPeakLeft();
        telemetry.outputRight = reverb->getOutputPeakRight();
    }
    else if (const auto* meter = dynamic_cast<const MeterMasterProcessor*> (processor))
    {
        const auto snapshot = meter->copyMeterSnapshot();
        telemetry.outputLeft = snapshot.peak[0];
        telemetry.outputRight = snapshot.peak[1];
        telemetry.rmsLeft = snapshot.rms[0];
        telemetry.rmsRight = snapshot.rms[1];
        telemetry.dynamicRangeLeft = MeterMasterProcessor::dynamicRangeDb (snapshot.peak[0], snapshot.rms[0]);
        telemetry.dynamicRangeRight = MeterMasterProcessor::dynamicRangeDb (snapshot.peak[1], snapshot.rms[1]);
        telemetry.correlation = snapshot.correlation;
        telemetry.balance = snapshot.balance;
        telemetry.over = snapshot.over;
    }
    else if (auto* scope = dynamic_cast<ScopeMasterProcessor*> (processor))
    {
        std::array<ScopeMasterProcessor::ScopeColumn, 512> cols {};
        const int count = scope->copyScopeSnapshot (cols.data(), 512);
        const int envCount = count > 0 ? DeviceTelemetry::scopeEnvelopeBins : 0;
        telemetry.scopeEnvCount = envCount;
        if (count > 0)
        {
            for (int bin = 0; bin < DeviceTelemetry::scopeEnvelopeBins; ++bin)
            {
                const int startCol = bin * count / DeviceTelemetry::scopeEnvelopeBins;
                const int endCol = std::max (startCol + 1,
                    (bin + 1) * count / DeviceTelemetry::scopeEnvelopeBins);
                float maxL = 0.0f;
                float maxR = 0.0f;
                for (int idx = startCol; idx < std::min (endCol, count); ++idx)
                {
                    const auto& c = cols[static_cast<std::size_t> (idx)];
                    maxL = std::max (maxL, std::max (std::abs (c.minimum[0]), std::abs (c.maximum[0])));
                    maxR = std::max (maxR, std::max (std::abs (c.minimum[1]), std::abs (c.maximum[1])));
                }
                telemetry.scopeLeftEnv[static_cast<std::size_t> (bin)] = maxL;
                telemetry.scopeRightEnv[static_cast<std::size_t> (bin)] = maxR;
            }
            const int traceLimit = std::min (count, 32);
            telemetry.traceCount = traceLimit;
            for (int i = 0; i < traceLimit; ++i)
            {
                const int idx = i * count / traceLimit;
                const auto& c = cols[static_cast<std::size_t> (idx)];
                telemetry.trace[static_cast<std::size_t> (i)] = 0.5f * (
                    std::max (std::abs (c.minimum[0]), std::abs (c.maximum[0]))
                    + std::max (std::abs (c.minimum[1]), std::abs (c.maximum[1])));
            }
        }
        telemetry.outputLeft = scope->getOutputPeak (0);
        telemetry.outputRight = scope->getOutputPeak (1);
    }
    else if (const auto* drum = dynamic_cast<const DrumRackProcessor*> (processor))
    {
        telemetry.outputLeft = drum->getOutputPeak (0);
        telemetry.outputRight = drum->getOutputPeak (1);
        for (int i = 0; i < DrumRackProcessor::visiblePadCount; ++i)
        {
            const int pad = DrumRackProcessor::visiblePadIndices[static_cast<std::size_t> (i)];
            if (drum->padSampleLength (pad) > 0)
            {
                telemetry.drumLoadedMask |= (1u << pad);
                telemetry.drumPadNames[static_cast<std::size_t> (pad)] = drum->padName (pad);
            }
            telemetry.drumTriggerSeq[static_cast<std::size_t> (pad)] = drum->padTriggerSequence (pad);
        }
    }
    else if (const auto* sampler = dynamic_cast<const SampleMasterProcessor*> (processor))
    {
        telemetry.outputLeft = sampler->getOutputPeak (0);
        telemetry.outputRight = sampler->getOutputPeak (1);
    }
    return telemetry;
}

void AudioEngine::triggerDrumRackPad (int trackId, int deviceId, int pad)
{
    if (auto* drum = dynamic_cast<DrumRackProcessor*> (deviceProcessor (trackId, deviceId)))
        drum->triggerPad (pad);
}

bool AudioEngine::loadDrumRackPadSample (int trackId, int deviceId, int pad, const juce::File& file,
                                         juce::String& error)
{
    if (auto* drum = dynamic_cast<DrumRackProcessor*> (deviceProcessor (trackId, deviceId)))
        return drum->loadPadFromFile (pad, file, error);
    error = "Drum Master not found.";
    return false;
}
