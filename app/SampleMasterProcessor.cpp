#include "SampleMasterProcessor.h"
#include "SampleMasterEditor.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
constexpr std::int64_t maximumSampleFrames = 48000LL * 60LL * 10LL;

std::vector<std::pair<float, float>> buildWaveformPeaks (const juce::AudioBuffer<float>& buffer, int bins)
{
    std::vector<std::pair<float, float>> peaks;
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    if (numSamples <= 0 || numChannels <= 0 || bins <= 0)
        return peaks;

    peaks.resize (static_cast<std::size_t> (bins), { 0.0f, 0.0f });
    for (int bin = 0; bin < bins; ++bin)
    {
        const int start = static_cast<int> (static_cast<std::int64_t> (bin) * numSamples / bins);
        const int end = std::max (start + 1,
            static_cast<int> (static_cast<std::int64_t> (bin + 1) * numSamples / bins));
        float minVal = 1.0f;
        float maxVal = -1.0f;
        for (int s = start; s < std::min (end, numSamples); ++s)
        {
            float mono = 0.0f;
            for (int ch = 0; ch < numChannels; ++ch)
                mono += buffer.getSample (ch, s);
            mono /= static_cast<float> (numChannels);
            minVal = std::min (minVal, mono);
            maxVal = std::max (maxVal, mono);
        }
        if (minVal > maxVal)
            minVal = maxVal = 0.0f;
        peaks[static_cast<std::size_t> (bin)] = { minVal, maxVal };
    }
    return peaks;
}
} // namespace

void SampleMasterProcessor::BiquadFilter::setLowPass (
    double sampleRateHz, double cutoffHz, double resonance) noexcept
{
    const double safeRate = std::max (8000.0, sampleRateHz);
    const double clampedCutoff = std::clamp (cutoffHz, 20.0, safeRate * 0.46);
    const double q = std::max (0.1, resonance);
    const double omega = juce::MathConstants<double>::twoPi * clampedCutoff / safeRate;
    const double sinW = std::sin (omega);
    const double cosW = std::cos (omega);
    const double alpha = sinW / (2.0 * q);
    const double invA0 = 1.0 / (1.0 + alpha);

    b0 = static_cast<float> (((1.0 - cosW) * 0.5) * invA0);
    b1 = static_cast<float> ((1.0 - cosW) * invA0);
    b2 = b0;
    a1 = static_cast<float> ((-2.0 * cosW) * invA0);
    a2 = static_cast<float> ((1.0 - alpha) * invA0);
}

float SampleMasterProcessor::BiquadFilter::process (float sample) noexcept
{
    const float out = b0 * sample + z1;
    z1 = b1 * sample - a1 * out + z2;
    z2 = b2 * sample - a2 * out;
    return out;
}

juce::AudioProcessorValueTreeState::ParameterLayout SampleMasterProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID ("gain_db", 1), "Gain",
        juce::NormalisableRange<float> (-48.0f, 12.0f, 0.1f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID ("pan", 1), "Pan",
        juce::NormalisableRange<float> (-1.0f, 1.0f, 0.01f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterInt> (
        juce::ParameterID ("root_note", 1), "Root Note", 0, 127, 60));
    params.push_back (std::make_unique<juce::AudioParameterInt> (
        juce::ParameterID ("transpose", 1), "Transpose", -24, 24, 0));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID ("fine_cents", 1), "Fine Tune",
        juce::NormalisableRange<float> (-50.0f, 50.0f, 0.1f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID ("start_norm", 1), "Start",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.0005f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID ("end_norm", 1), "End",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.0005f), 1.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID ("loop_start_norm", 1), "Loop Start",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.0005f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID ("loop_end_norm", 1), "Loop End",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.0005f), 1.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID ("attack_ms", 1), "Attack",
        juce::NormalisableRange<float> (0.5f, 5000.0f, 0.1f, 0.30f), 2.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID ("decay_ms", 1), "Decay",
        juce::NormalisableRange<float> (5.0f, 5000.0f, 0.1f, 0.30f), 250.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID ("sustain", 1), "Sustain",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.005f), 1.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID ("release_ms", 1), "Release",
        juce::NormalisableRange<float> (5.0f, 5000.0f, 0.1f, 0.30f), 60.0f));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID ("playback_mode", 1), "Mode",
        juce::StringArray { "Classic", "One-Shot", "Mono Glide" }, 0));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID ("glide_ms", 1), "Glide",
        juce::NormalisableRange<float> (0.0f, 1000.0f, 0.5f, 0.35f), 40.0f));
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID ("loop_enabled", 1), "Loop", false));
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID ("reverse", 1), "Reverse", false));
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID ("scale_lock", 1), "Scale Lock", false));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID ("vel_sens", 1), "Velocity",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.75f));
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID ("filter_enabled", 1), "Filter", false));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID ("filter_cutoff", 1), "Cutoff",
        juce::NormalisableRange<float> (40.0f, 20000.0f, 1.0f, 0.30f), 16000.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID ("filter_res", 1), "Resonance",
        juce::NormalisableRange<float> (0.5f, 8.0f, 0.01f, 0.50f), 0.707f));

    return { params.begin(), params.end() };
}

SampleMasterProcessor::SampleMasterProcessor()
    : juce::AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "SampleMasterParams", createParameterLayout())
{
    formats.registerBasicFormats();
}

juce::String SampleMasterProcessor::midiNoteName (int midiNote)
{
    static constexpr std::array<const char*, 12> names {{
        "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
    }};
    const int clamped = std::clamp (midiNote, 0, 127);
    return juce::String (names[static_cast<std::size_t> (clamped % 12)])
         + juce::String (clamped / 12 - 2);
}

juce::String SampleMasterProcessor::sampleFileLoadError (const juce::File& file)
{
    if (! file.existsAsFile())
        return "Sample file not found.";
    const auto extension = file.getFileExtension().toLowerCase();
    if (extension != ".wav" && extension != ".wave" && extension != ".aif"
        && extension != ".aiff" && extension != ".flac" && extension != ".ogg")
        return "Unsupported audio format.";
    return {};
}

SampleMasterProcessor::PitchDetectionResult SampleMasterProcessor::detectPitch (
    const juce::AudioBuffer<float>& buffer, double sampleRate)
{
    PitchDetectionResult result;
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    if (numSamples < 512 || numChannels <= 0 || ! std::isfinite (sampleRate) || sampleRate < 8000.0)
        return result;

    // Pick the loudest 2048-sample analysis window (up to 4096 samples) to avoid leading silence/tails.
    const int windowSize = std::min (numSamples, std::max (1024, static_cast<int> (std::lround (sampleRate * 0.06))));
    const int hop = std::max (128, windowSize / 4);
    int bestOffset = 0;
    double bestEnergy = 0.0;

    for (int offset = 0; offset + windowSize <= numSamples; offset += hop)
    {
        double energy = 0.0;
        for (int s = 0; s < windowSize; ++s)
        {
            float mono = 0.0f;
            for (int ch = 0; ch < numChannels; ++ch)
                mono += buffer.getSample (ch, offset + s);
            mono /= static_cast<float> (numChannels);
            energy += static_cast<double> (mono) * mono;
        }
        if (energy > bestEnergy)
        {
            bestEnergy = energy;
            bestOffset = offset;
        }
    }

    const double rms = std::sqrt (bestEnergy / std::max (1, windowSize));
    if (rms < 1.0e-4)
        return result;

    std::vector<float> monoWindow (static_cast<std::size_t> (windowSize), 0.0f);
    for (int s = 0; s < windowSize; ++s)
    {
        float sum = 0.0f;
        for (int ch = 0; ch < numChannels; ++ch)
            sum += buffer.getSample (ch, bestOffset + s);
        monoWindow[static_cast<std::size_t> (s)] = sum / static_cast<float> (numChannels);
    }

    const int minTau = std::max (2, static_cast<int> (std::floor (sampleRate / 1500.0)));
    const int maxTau = std::min (windowSize / 2, static_cast<int> (std::ceil (sampleRate / 40.0)));
    if (maxTau <= minTau + 2)
        return result;

    // YIN cumulative mean normalized difference function.
    std::vector<double> diff (static_cast<std::size_t> (maxTau + 1), 0.0);
    std::vector<double> cmndf (static_cast<std::size_t> (maxTau + 1), 1.0);
    const int frameLen = windowSize - maxTau;
    if (frameLen < 64)
        return result;

    double runningSum = 0.0;
    for (int tau = 1; tau <= maxTau; ++tau)
    {
        double sum = 0.0;
        for (int i = 0; i < frameLen; ++i)
        {
            const double d = static_cast<double> (monoWindow[static_cast<std::size_t> (i)])
                           - static_cast<double> (monoWindow[static_cast<std::size_t> (i + tau)]);
            sum += d * d;
        }
        diff[static_cast<std::size_t> (tau)] = sum;
        runningSum += sum;
        cmndf[static_cast<std::size_t> (tau)] = runningSum > 1.0e-12
            ? sum * static_cast<double> (tau) / runningSum : 1.0;
    }

    int bestTau = -1;
    double bestCmndf = 1.0;
    constexpr double yinThreshold = 0.15;
    for (int tau = minTau; tau <= maxTau; ++tau)
    {
        const double val = cmndf[static_cast<std::size_t> (tau)];
        if (val < yinThreshold)
        {
            while (tau + 1 <= maxTau && cmndf[static_cast<std::size_t> (tau + 1)] < cmndf[static_cast<std::size_t> (tau)])
                ++tau;
            bestTau = tau;
            bestCmndf = cmndf[static_cast<std::size_t> (tau)];
            break;
        }
    }

    if (bestTau < 0)
    {
        for (int tau = minTau; tau <= maxTau; ++tau)
        {
            const double val = cmndf[static_cast<std::size_t> (tau)];
            if (val < bestCmndf)
            {
                bestCmndf = val;
                bestTau = tau;
            }
        }
    }

    if (bestTau < minTau || bestCmndf > 0.30)
        return result;

    // Parabolic interpolation around bestTau.
    double refinedTau = static_cast<double> (bestTau);
    if (bestTau > 1 && bestTau < maxTau)
    {
        const double s0 = cmndf[static_cast<std::size_t> (bestTau - 1)];
        const double s1 = cmndf[static_cast<std::size_t> (bestTau)];
        const double s2 = cmndf[static_cast<std::size_t> (bestTau + 1)];
        const double denom = 2.0 * (2.0 * s1 - s2 - s0);
        if (std::abs (denom) > 1.0e-9)
            refinedTau += std::clamp ((s2 - s0) / denom, -0.5, 0.5);
    }

    const double freq = sampleRate / std::max (1.0, refinedTau);
    if (! std::isfinite (freq) || freq < 35.0 || freq > 1600.0)
        return result;

    const double exactMidi = 69.0 + 12.0 * std::log2 (freq / 440.0);
    const int nearestMidi = std::clamp (static_cast<int> (std::lround (exactMidi)), 0, 127);
    const float cents = std::clamp (static_cast<float> ((exactMidi - nearestMidi) * 100.0), -50.0f, 50.0f);

    result.valid = true;
    result.midiNote = nearestMidi;
    result.cents = cents;
    result.frequencyHz = static_cast<float> (freq);
    result.confidence = std::clamp (static_cast<float> (1.0 - bestCmndf), 0.0f, 1.0f);
    return result;
}

bool SampleMasterProcessor::loadSampleFromFile (const juce::File& file, juce::String& error)
{
    error = sampleFileLoadError (file);
    if (error.isNotEmpty())
        return false;

    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples <= 0 || reader->sampleRate <= 0.0)
    {
        error = "Could not read sample audio.";
        return false;
    }

    const auto numSamples = static_cast<int> (std::min<std::int64_t> (
        reader->lengthInSamples, maximumSampleFrames));
    const int numChannels = std::clamp (static_cast<int> (reader->numChannels), 1, 2);
    juce::AudioBuffer<float> buffer (numChannels, numSamples);
    if (! reader->read (&buffer, 0, numSamples, 0, true, numChannels > 1))
    {
        error = "Failed to decode sample audio.";
        return false;
    }

    return loadSampleFromBuffer (std::move (buffer), reader->sampleRate, file.getFileName(), file);
}

bool SampleMasterProcessor::loadSampleFromBuffer (juce::AudioBuffer<float> buffer,
                                                  double sampleRate,
                                                  const juce::String& name,
                                                  const juce::File& sourceFile)
{
    if (buffer.getNumSamples() <= 0 || buffer.getNumChannels() <= 0
        || ! std::isfinite (sampleRate) || sampleRate <= 0.0)
        return false;

    auto asset = std::make_shared<SampleAsset>();
    asset->file = sourceFile;
    asset->name = name.isNotEmpty() ? name : "Sample";
    asset->sampleRate = sampleRate;
    asset->buffer = std::move (buffer);
    asset->detectedPitch = detectPitch (asset->buffer, asset->sampleRate);
    asset->waveformPeaks = buildWaveformPeaks (asset->buffer, waveformPreviewBins);

    {
        const juce::SpinLock::ScopedLockType lock (sampleLock);
        pendingAsset = std::move (asset);
        ++pendingAssetVersion;
    }
    return true;
}

void SampleMasterProcessor::clearSample()
{
    const juce::SpinLock::ScopedLockType lock (sampleLock);
    pendingAsset.reset();
    ++pendingAssetVersion;
}

std::shared_ptr<const SampleMasterProcessor::SampleAsset> SampleMasterProcessor::currentSample() const
{
    const juce::SpinLock::ScopedLockType lock (sampleLock);
    return pendingAsset;
}

void SampleMasterProcessor::setProjectScale (roll::Scale scale) noexcept
{
    projectScaleRoot.store (scale.root(), std::memory_order_relaxed);
    projectScaleMode.store (static_cast<int> (scale.mode()), std::memory_order_relaxed);
}

roll::Scale SampleMasterProcessor::projectScale() const noexcept
{
    return roll::Scale (projectScaleRoot.load (std::memory_order_relaxed),
                        static_cast<roll::Mode> (projectScaleMode.load (std::memory_order_relaxed)));
}

bool SampleMasterProcessor::isDetectedPitchInProjectScale() const
{
    const auto asset = currentSample();
    if (asset == nullptr || ! asset->detectedPitch.valid)
        return true;

    const int rootNote = static_cast<int> (std::lround (
        parameters.getRawParameterValue ("root_note")->load()));
    const int transpose = static_cast<int> (std::lround (
        parameters.getRawParameterValue ("transpose")->load()));
    // Effective pitch class when playing C3 (60): detected - root + 60 + transpose
    const int effectiveC3Pitch = asset->detectedPitch.midiNote - rootNote + 60 + transpose;
    return projectScale().contains (effectiveC3Pitch);
}

void SampleMasterProcessor::setParameterNormalized (const juce::String& id, float plainValue)
{
    if (auto* param = parameters.getParameter (id))
    {
        const float norm = param->convertTo0to1 (plainValue);
        param->beginChangeGesture();
        param->setValueNotifyingHost (norm);
        param->endChangeGesture();
    }
}

bool SampleMasterProcessor::autoTuneRootToDetectedPitch()
{
    const auto asset = currentSample();
    if (asset == nullptr || ! asset->detectedPitch.valid)
        return false;

    setParameterNormalized ("root_note", static_cast<float> (asset->detectedPitch.midiNote));
    setParameterNormalized ("fine_cents", std::clamp (-asset->detectedPitch.cents, -50.0f, 50.0f));
    setParameterNormalized ("transpose", 0.0f);
    return true;
}

bool SampleMasterProcessor::fitToProjectScale (bool snapToTonic)
{
    const auto asset = currentSample();
    if (asset == nullptr || ! asset->detectedPitch.valid)
        return false;

    const auto scale = projectScale();
    const int detected = asset->detectedPitch.midiNote;
    const int rootNote = static_cast<int> (std::lround (
        parameters.getRawParameterValue ("root_note")->load()));

    // First ensure fine tune zeroes out cent drift.
    setParameterNormalized ("fine_cents", std::clamp (-asset->detectedPitch.cents, -50.0f, 50.0f));

    if (snapToTonic)
    {
        // Set Root Note directly to the detected note so C (or the project tonic) plays in tune.
        // Additionally shift transpose so C3 (60) matches the project's scale root pitch class.
        setParameterNormalized ("root_note", static_cast<float> (detected));
        int tonicShift = scale.root() % 12;
        if (tonicShift > 6)
            tonicShift -= 12;
        setParameterNormalized ("transpose", static_cast<float> (std::clamp (tonicShift, -24, 24)));
        return true;
    }

    // Shift transpose by the smallest semitone offset so playing the sample's note lands in scale.
    const int effectiveAtC3 = detected - rootNote + 60;
    const int offset = scale.nearestSemitoneOffset (effectiveAtC3);
    setParameterNormalized ("transpose", static_cast<float> (std::clamp (offset, -24, 24)));
    return true;
}

void SampleMasterProcessor::triggerAudition (int midiNote, bool noteOn, float velocity)
{
    const int clamped = std::clamp (midiNote, 0, 127);
    const auto scope = auditionFifo.write (1);
    if (scope.blockSize1 >= 1)
        auditionQueue[static_cast<std::size_t> (scope.startIndex1)] = { clamped, noteOn, velocity };
    else if (scope.blockSize2 >= 1)
        auditionQueue[static_cast<std::size_t> (scope.startIndex2)] = { clamped, noteOn, velocity };
}

void SampleMasterProcessor::drainAuditionQueue (juce::MidiBuffer& midi)
{
    const int ready = auditionFifo.getNumReady();
    if (ready <= 0)
        return;

    const auto scope = auditionFifo.read (ready);
    for (int i = 0; i < scope.blockSize1; ++i)
    {
        const auto& ev = auditionQueue[static_cast<std::size_t> (scope.startIndex1 + i)];
        midi.addEvent (ev.noteOn ? juce::MidiMessage::noteOn (16, ev.midiNote, ev.velocity)
                                 : juce::MidiMessage::noteOff (16, ev.midiNote), 0);
    }
    for (int i = 0; i < scope.blockSize2; ++i)
    {
        const auto& ev = auditionQueue[static_cast<std::size_t> (scope.startIndex2 + i)];
        midi.addEvent (ev.noteOn ? juce::MidiMessage::noteOn (16, ev.midiNote, ev.velocity)
                                 : juce::MidiMessage::noteOff (16, ev.midiNote), 0);
    }
}

void SampleMasterProcessor::syncAssetForAudioThread()
{
    if (sampleLock.tryEnter())
    {
        if (pendingAssetVersion != audioAssetVersion)
        {
            audioAsset = pendingAsset;
            audioAssetVersion = pendingAssetVersion;
            for (auto& voice : voices)
                voice = {};
            monoHeldCount = 0;
        }
        sampleLock.exit();
    }
}

void SampleMasterProcessor::prepareToPlay (double sampleRate, int)
{
    outputSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    for (auto& voice : voices)
        voice = {};
    monoHeldCount = 0;
    for (auto& filter : outputFilter)
        filter.reset();
    lastFilterCutoff = -1.0;
    lastFilterRes = -1.0;
    playheadNormalized.store (-1.0f, std::memory_order_relaxed);
    for (auto& peak : outputPeaks)
        peak.store (0.0f, std::memory_order_relaxed);
}

void SampleMasterProcessor::releaseResources()
{
    for (auto& voice : voices)
        voice = {};
    monoHeldCount = 0;
    for (auto& filter : outputFilter)
        filter.reset();
    playheadNormalized.store (-1.0f, std::memory_order_relaxed);
}

double SampleMasterProcessor::getTailLengthSeconds() const
{
    return static_cast<double> (parameters.getRawParameterValue ("release_ms")->load()) * 0.001;
}

std::pair<float, float> SampleMasterProcessor::sampleCubicStereo (
    const juce::AudioBuffer<float>& buffer, double sampleIndex) noexcept
{
    const int numSamples = buffer.getNumSamples();
    if (numSamples <= 0)
        return { 0.0f, 0.0f };

    const int i1 = std::clamp (static_cast<int> (std::floor (sampleIndex)), 0, numSamples - 1);
    const int i0 = std::max (0, i1 - 1);
    const int i2 = std::min (numSamples - 1, i1 + 1);
    const int i3 = std::min (numSamples - 1, i1 + 2);
    const float mu = static_cast<float> (std::clamp (sampleIndex - i1, 0.0, 1.0));

    const auto hermite = [mu] (float y0, float y1, float y2, float y3) noexcept -> float
    {
        const float c0 = y1;
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * mu + c2) * mu + c1) * mu + c0;
    };

    const float* left = buffer.getReadPointer (0);
    const float l = hermite (left[i0], left[i1], left[i2], left[i3]);
    if (buffer.getNumChannels() == 1)
        return { l, l };

    const float* right = buffer.getReadPointer (1);
    const float r = hermite (right[i0], right[i1], right[i2], right[i3]);
    return { l, r };
}

void SampleMasterProcessor::startVoice (
    int originalNote, int pitchedNote, int channel, float velocity,
    bool monoGlide, bool oneShot, bool reverse, int startSample, int endSample)
{
    if (monoGlide)
    {
        // Push onto held stack (avoid duplicates).
        bool alreadyHeld = false;
        for (int i = 0; i < monoHeldCount; ++i)
            if (monoHeldNotes[static_cast<std::size_t> (i)] == originalNote)
                alreadyHeld = true;
        if (! alreadyHeld && monoHeldCount < maxVoices)
            monoHeldNotes[static_cast<std::size_t> (monoHeldCount++)] = originalNote;

        auto& voice = voices[0];
        if (voice.active && voice.envStage != EnvelopeStage::Release && monoHeldCount > 1)
        {
            voice.originalMidiNote = originalNote;
            voice.midiChannel = channel;
            voice.targetPitchNote = static_cast<double> (pitchedNote);
            voice.velocity = velocity;
            return;
        }
        voice = {};
        voice.active = true;
        voice.originalMidiNote = originalNote;
        voice.midiChannel = channel;
        voice.targetPitchNote = static_cast<double> (pitchedNote);
        voice.currentPitchNote = static_cast<double> (pitchedNote);
        voice.playheadSamples = reverse ? static_cast<double> (endSample) : static_cast<double> (startSample);
        voice.velocity = velocity;
        voice.envLevel = 0.0f;
        voice.envStage = EnvelopeStage::Attack;
        voice.oneShot = false;
        voice.reverse = reverse;
        voice.age = ++voiceCounter;
        return;
    }

    // Find idle voice, or steal oldest releasing / oldest active voice.
    int chosen = -1;
    for (int i = 0; i < maxVoices; ++i)
    {
        if (! voices[static_cast<std::size_t> (i)].active)
        {
            chosen = i;
            break;
        }
    }
    if (chosen < 0)
    {
        std::uint64_t oldestAge = std::numeric_limits<std::uint64_t>::max();
        int oldestReleasing = -1;
        std::uint64_t oldestReleasingAge = std::numeric_limits<std::uint64_t>::max();
        for (int i = 0; i < maxVoices; ++i)
        {
            const auto& v = voices[static_cast<std::size_t> (i)];
            if (v.envStage == EnvelopeStage::Release && v.age < oldestReleasingAge)
            {
                oldestReleasingAge = v.age;
                oldestReleasing = i;
            }
            if (v.age < oldestAge)
            {
                oldestAge = v.age;
                chosen = i;
            }
        }
        if (oldestReleasing >= 0)
            chosen = oldestReleasing;
    }

    auto& voice = voices[static_cast<std::size_t> (chosen)];
    voice = {};
    voice.active = true;
    voice.originalMidiNote = originalNote;
    voice.midiChannel = channel;
    voice.targetPitchNote = static_cast<double> (pitchedNote);
    voice.currentPitchNote = static_cast<double> (pitchedNote);
    voice.playheadSamples = reverse ? static_cast<double> (endSample) : static_cast<double> (startSample);
    voice.velocity = velocity;
    voice.envLevel = 0.0f;
    voice.envStage = EnvelopeStage::Attack;
    voice.oneShot = oneShot;
    voice.reverse = reverse;
    voice.age = ++voiceCounter;
}

void SampleMasterProcessor::releaseVoice (int originalNote, int channel)
{
    const int mode = static_cast<int> (std::lround (
        parameters.getRawParameterValue ("playback_mode")->load()));
    if (mode == static_cast<int> (PlaybackMode::MonoGlide))
    {
        for (int i = 0; i < monoHeldCount; ++i)
        {
            if (monoHeldNotes[static_cast<std::size_t> (i)] == originalNote)
            {
                for (int j = i; j + 1 < monoHeldCount; ++j)
                    monoHeldNotes[static_cast<std::size_t> (j)] =
                        monoHeldNotes[static_cast<std::size_t> (j + 1)];
                --monoHeldCount;
                break;
            }
        }
        auto& voice = voices[0];
        if (! voice.active)
            return;
        if (monoHeldCount > 0)
        {
            const int fallbackOriginal = monoHeldNotes[static_cast<std::size_t> (monoHeldCount - 1)];
            const bool scaleLock = parameters.getRawParameterValue ("scale_lock")->load() >= 0.5f;
            const int fallbackPitched = scaleLock ? projectScale().snapMidiNote (fallbackOriginal)
                                                  : fallbackOriginal;
            voice.originalMidiNote = fallbackOriginal;
            voice.targetPitchNote = static_cast<double> (fallbackPitched);
        }
        else
        {
            voice.envStage = EnvelopeStage::Release;
        }
        return;
    }

    for (auto& voice : voices)
    {
        if (voice.active && ! voice.oneShot && voice.originalMidiNote == originalNote
            && voice.midiChannel == channel && voice.envStage != EnvelopeStage::Release)
            voice.envStage = EnvelopeStage::Release;
    }
}

void SampleMasterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    buffer.clear();
    syncAssetForAudioThread();
    drainAuditionQueue (midi);

    const int numSamples = buffer.getNumSamples();
    if (numSamples <= 0)
        return;

    const auto asset = audioAsset;
    if (asset == nullptr || asset->buffer.getNumSamples() <= 0)
    {
        playheadNormalized.store (-1.0f, std::memory_order_relaxed);
        for (auto& peak : outputPeaks)
            peak.store (0.0f, std::memory_order_relaxed);
        return;
    }

    const int totalFrames = asset->buffer.getNumSamples();
    const float startNorm = std::clamp (parameters.getRawParameterValue ("start_norm")->load(), 0.0f, 0.995f);
    const float endNorm = std::clamp (parameters.getRawParameterValue ("end_norm")->load(),
                                      startNorm + 0.002f, 1.0f);
    const int startSample = std::clamp (static_cast<int> (std::lround (startNorm * (totalFrames - 1))),
                                        0, std::max (0, totalFrames - 2));
    const int endSample = std::clamp (static_cast<int> (std::lround (endNorm * (totalFrames - 1))),
                                      startSample + 1, totalFrames - 1);

    const float loopStartNorm = std::clamp (
        parameters.getRawParameterValue ("loop_start_norm")->load(), startNorm, endNorm - 0.001f);
    const float loopEndNorm = std::clamp (
        parameters.getRawParameterValue ("loop_end_norm")->load(), loopStartNorm + 0.001f, endNorm);
    const double loopStartSample = static_cast<double> (loopStartNorm * (totalFrames - 1));
    const double loopEndSample = static_cast<double> (loopEndNorm * (totalFrames - 1));
    const double loopLength = std::max (2.0, loopEndSample - loopStartSample);

    const int modeIndex = static_cast<int> (std::lround (
        parameters.getRawParameterValue ("playback_mode")->load()));
    const bool oneShot = modeIndex == static_cast<int> (PlaybackMode::OneShot);
    const bool monoGlide = modeIndex == static_cast<int> (PlaybackMode::MonoGlide);
    const bool loopEnabled = ! oneShot && parameters.getRawParameterValue ("loop_enabled")->load() >= 0.5f;
    const bool reverse = parameters.getRawParameterValue ("reverse")->load() >= 0.5f;
    const bool scaleLock = parameters.getRawParameterValue ("scale_lock")->load() >= 0.5f;

    const double rootNote = static_cast<double> (parameters.getRawParameterValue ("root_note")->load());
    const double transpose = static_cast<double> (parameters.getRawParameterValue ("transpose")->load());
    const double fineCents = static_cast<double> (parameters.getRawParameterValue ("fine_cents")->load());
    const float velSens = parameters.getRawParameterValue ("vel_sens")->load();

    const float gainLinear = juce::Decibels::decibelsToGain (
        parameters.getRawParameterValue ("gain_db")->load(), -48.0f);
    const float pan = std::clamp (parameters.getRawParameterValue ("pan")->load(), -1.0f, 1.0f);
    const float panAngle = (pan + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
    const float leftPan = std::cos (panAngle) * juce::MathConstants<float>::sqrt2;
    const float rightPan = std::sin (panAngle) * juce::MathConstants<float>::sqrt2;

    const double attackSeconds = std::max (0.0005,
        static_cast<double> (parameters.getRawParameterValue ("attack_ms")->load()) * 0.001);
    const double decaySeconds = std::max (0.005,
        static_cast<double> (parameters.getRawParameterValue ("decay_ms")->load()) * 0.001);
    const float sustainLevel = std::clamp (parameters.getRawParameterValue ("sustain")->load(), 0.0f, 1.0f);
    const double releaseSeconds = std::max (0.005,
        static_cast<double> (parameters.getRawParameterValue ("release_ms")->load()) * 0.001);
    const float attackStep = static_cast<float> (1.0 / (attackSeconds * outputSampleRate));
    const float decayCoeff = static_cast<float> (1.0 - std::exp (-3.0 / (decaySeconds * outputSampleRate)));
    const float releaseStep = static_cast<float> (1.0 / (releaseSeconds * outputSampleRate));

    const double glideSeconds = static_cast<double> (
        parameters.getRawParameterValue ("glide_ms")->load()) * 0.001;
    const double glideCoeff = glideSeconds <= 0.0005
        ? 1.0 : 1.0 - std::exp (-4.0 / (glideSeconds * outputSampleRate));

    const double baseRateRatio = asset->sampleRate / std::max (8000.0, outputSampleRate);
    const auto activeScale = projectScale();

    auto midiIt = midi.cbegin();
    const auto midiEnd = midi.cend();
    float* outL = buffer.getWritePointer (0);
    float* outR = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;

    std::uint64_t newestActiveAge = 0;
    double newestPlayhead = -1.0;

    for (int sample = 0; sample < numSamples; ++sample)
    {
        while (midiIt != midiEnd && (*midiIt).samplePosition <= sample)
        {
            const auto msg = (*midiIt).getMessage();
            if (msg.isNoteOff())
            {
                releaseVoice (msg.getNoteNumber(), msg.getChannel());
            }
            else if (msg.isNoteOn())
            {
                const int incomingNote = msg.getNoteNumber();
                const int pitchedNote = scaleLock ? activeScale.snapMidiNote (incomingNote)
                                                  : incomingNote;
                const float vel = msg.getFloatVelocity();
                startVoice (incomingNote, pitchedNote, msg.getChannel(), vel,
                            monoGlide, oneShot, reverse, startSample, endSample);
            }
            else if (msg.isAllNotesOff() || msg.isAllSoundOff())
            {
                for (auto& v : voices)
                    if (v.active)
                        v.envStage = EnvelopeStage::Release;
                monoHeldCount = 0;
            }
            ++midiIt;
        }

        float mixL = 0.0f;
        float mixR = 0.0f;
        for (auto& voice : voices)
        {
            if (! voice.active)
                continue;

            if (monoGlide && std::abs (voice.currentPitchNote - voice.targetPitchNote) > 1.0e-5)
                voice.currentPitchNote += (voice.targetPitchNote - voice.currentPitchNote) * glideCoeff;
            else
                voice.currentPitchNote = voice.targetPitchNote;

            // Update ADSR envelope.
            switch (voice.envStage)
            {
                case EnvelopeStage::Idle:
                    voice.active = false;
                    continue;
                case EnvelopeStage::Attack:
                    voice.envLevel += attackStep;
                    if (voice.envLevel >= 1.0f)
                    {
                        voice.envLevel = 1.0f;
                        voice.envStage = voice.oneShot ? EnvelopeStage::Sustain : EnvelopeStage::Decay;
                    }
                    break;
                case EnvelopeStage::Decay:
                    voice.envLevel += (sustainLevel - voice.envLevel) * decayCoeff;
                    if (std::abs (voice.envLevel - sustainLevel) < 1.0e-4f)
                    {
                        voice.envLevel = sustainLevel;
                        voice.envStage = EnvelopeStage::Sustain;
                    }
                    break;
                case EnvelopeStage::Sustain:
                    if (! voice.oneShot)
                        voice.envLevel = sustainLevel;
                    break;
                case EnvelopeStage::Release:
                    voice.envLevel -= releaseStep;
                    if (voice.envLevel <= 0.0f)
                    {
                        voice.envLevel = 0.0f;
                        voice.active = false;
                        voice.envStage = EnvelopeStage::Idle;
                        continue;
                    }
                    break;
            }

            if (voice.playheadSamples < startSample || voice.playheadSamples > endSample)
            {
                voice.active = false;
                voice.envStage = EnvelopeStage::Idle;
                continue;
            }

            auto [sL, sR] = sampleCubicStereo (asset->buffer, voice.playheadSamples);

            // Short seam crossfade when looping to prevent clicks.
            if (loopEnabled && loopLength > 128.0)
            {
                constexpr double fadeSamples = 64.0;
                if (! voice.reverse && voice.playheadSamples > loopEndSample - fadeSamples
                    && voice.playheadSamples <= loopEndSample)
                {
                    const double t = (voice.playheadSamples - (loopEndSample - fadeSamples)) / fadeSamples;
                    const double wrappedPos = loopStartSample + (voice.playheadSamples - loopEndSample);
                    const auto [wL, wR] = sampleCubicStereo (
                        asset->buffer, std::clamp (wrappedPos, loopStartSample, loopEndSample));
                    const float mix = static_cast<float> (std::clamp (t, 0.0, 1.0));
                    sL = sL * (1.0f - mix) + wL * mix;
                    sR = sR * (1.0f - mix) + wR * mix;
                }
            }

            // One-shot boundary fade-out (5ms) to avoid clicks at clip end.
            float boundaryFade = 1.0f;
            if (voice.oneShot)
            {
                const double distToEnd = voice.reverse
                    ? (voice.playheadSamples - startSample)
                    : (endSample - voice.playheadSamples);
                const double fadeFrames = std::min (256.0, std::max (8.0, (endSample - startSample) * 0.05));
                if (distToEnd < fadeFrames)
                    boundaryFade = static_cast<float> (std::clamp (distToEnd / fadeFrames, 0.0, 1.0));
            }

            const float velGain = (1.0f - velSens) + velSens * voice.velocity;
            const float voiceGain = voice.envLevel * velGain * boundaryFade * gainLinear;
            mixL += sL * voiceGain * leftPan;
            mixR += sR * voiceGain * rightPan;

            if (voice.age >= newestActiveAge)
            {
                newestActiveAge = voice.age;
                newestPlayhead = voice.playheadSamples;
            }

            const double semitones = (voice.currentPitchNote - rootNote) + transpose + fineCents * 0.01;
            const double step = baseRateRatio * std::pow (2.0, semitones / 12.0);
            voice.playheadSamples += voice.reverse ? -step : step;

            if (loopEnabled)
            {
                if (! voice.reverse && voice.playheadSamples >= loopEndSample)
                    voice.playheadSamples = loopStartSample + std::fmod (
                        voice.playheadSamples - loopStartSample, loopLength);
                else if (voice.reverse && voice.playheadSamples <= loopStartSample)
                    voice.playheadSamples = loopEndSample - std::fmod (
                        loopStartSample - voice.playheadSamples, loopLength);
            }
            else if ((! voice.reverse && voice.playheadSamples > endSample)
                     || (voice.reverse && voice.playheadSamples < startSample))
            {
                voice.active = false;
                voice.envStage = EnvelopeStage::Idle;
            }
        }

        outL[sample] = mixL;
        if (outR != nullptr)
            outR[sample] = mixR;
    }

    // Drain any trailing MIDI events past numSamples.
    while (midiIt != midiEnd)
    {
        const auto msg = (*midiIt).getMessage();
        if (msg.isNoteOff())
            releaseVoice (msg.getNoteNumber(), msg.getChannel());
        ++midiIt;
    }

    if (parameters.getRawParameterValue ("filter_enabled")->load() >= 0.5f)
    {
        const double cutoff = static_cast<double> (
            parameters.getRawParameterValue ("filter_cutoff")->load());
        const double res = static_cast<double> (
            parameters.getRawParameterValue ("filter_res")->load());
        if (std::abs (cutoff - lastFilterCutoff) > 0.05 || std::abs (res - lastFilterRes) > 1.0e-4)
        {
            for (auto& filter : outputFilter)
                filter.setLowPass (outputSampleRate, cutoff, res);
            lastFilterCutoff = cutoff;
            lastFilterRes = res;
        }
        for (int sample = 0; sample < numSamples; ++sample)
        {
            outL[sample] = outputFilter[0].process (outL[sample]);
            if (outR != nullptr)
                outR[sample] = outputFilter[1].process (outR[sample]);
        }
    }

    float peakL = 0.0f;
    float peakR = 0.0f;
    for (int sample = 0; sample < numSamples; ++sample)
    {
        peakL = std::max (peakL, std::abs (outL[sample]));
        peakR = std::max (peakR, std::abs (outR != nullptr ? outR[sample] : outL[sample]));
    }
    outputPeaks[0].store (peakL, std::memory_order_relaxed);
    outputPeaks[1].store (peakR, std::memory_order_relaxed);
    playheadNormalized.store (
        newestPlayhead >= 0.0 && totalFrames > 1
            ? static_cast<float> (std::clamp (newestPlayhead / (totalFrames - 1), 0.0, 1.0))
            : -1.0f,
        std::memory_order_relaxed);
}

juce::AudioProcessorEditor* SampleMasterProcessor::createEditor()
{
    return new SampleMasterEditor (*this);
}

void SampleMasterProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::XmlElement root ("SampleMaster");
    root.setAttribute ("version", 1);
    const auto asset = currentSample();
    if (asset != nullptr && asset->file != juce::File())
        root.setAttribute ("file", asset->file.getFullPathName());

    auto paramsState = parameters.copyState();
    if (auto paramsXml = paramsState.createXml())
        root.addChildElement (paramsXml.release());

    copyXmlToBinary (root, destData);
}

void SampleMasterProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    stateRestoreSucceededFlag = true;
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml == nullptr || ! xml->hasTagName ("SampleMaster"))
    {
        stateRestoreSucceededFlag = false;
        return;
    }

    if (auto* paramsXml = xml->getChildByName (parameters.state.getType()))
        parameters.replaceState (juce::ValueTree::fromXml (*paramsXml));

    const auto filePath = xml->getStringAttribute ("file");
    if (filePath.isNotEmpty())
    {
        juce::String error;
        if (! loadSampleFromFile (juce::File (filePath), error))
            stateRestoreSucceededFlag = false;
    }
    else
    {
        clearSample();
    }
}
