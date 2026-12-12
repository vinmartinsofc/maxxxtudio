#include "MeterMasterProcessor.h"

#include "MeterMasterEditor.h"
#include <algorithm>
#include <cmath>
#include <memory>

namespace
{
constexpr double peakReleaseSeconds = 0.45;
constexpr double rmsSmoothingSeconds = 0.30;
constexpr double stereoSmoothingSeconds = 0.25;
constexpr float minimumDisplayLevel = 1.0e-6f;
}

MeterMasterProcessor::MeterMasterProcessor()
    : juce::AudioProcessor (BusesProperties()
          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
}

bool MeterMasterProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto input = layouts.getMainInputChannelSet();
    return input == layouts.getMainOutputChannelSet()
        && (input == juce::AudioChannelSet::mono()
            || input == juce::AudioChannelSet::stereo());
}

void MeterMasterProcessor::prepareToPlay (double newSampleRate, int)
{
    sampleRate = std::max (1.0, newSampleRate);
    rmsCalibrationGain = juce::Decibels::decibelsToGain (kRmsCalibrationDb);
    peakLevels.fill (0.0f);
    rmsPowers.fill (0.0f);
    peakHoldLevels.fill (0.0f);
    rmsHoldLevels.fill (0.0f);
    smoothedCrossPower = 0.0;
    smoothedLeftPower = 0.0;
    smoothedRightPower = 0.0;
    resetRequested.store (false, std::memory_order_relaxed);
    overLevelLatched = false;
    publishSnapshot();
}

void MeterMasterProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                         juce::MidiBuffer&)
{
    const auto inputChannels = std::min (buffer.getNumChannels(),
                                         getTotalNumInputChannels());
    const auto numSamples = buffer.getNumSamples();
    if (numSamples <= 0)
        return;

    for (int channel = inputChannels; channel < buffer.getNumChannels(); ++channel)
        buffer.clear (channel, 0, numSamples);

    if (inputChannels <= 0)
        return;

    if (resetRequested.exchange (false, std::memory_order_relaxed))
    {
        peakHoldLevels.fill (0.0f);
        rmsHoldLevels.fill (0.0f);
        overLevelLatched = false;
    }

    std::array<float, channelCount> blockPeaks {};
    std::array<double, channelCount> blockPowers {};
    double blockCrossPower = 0.0;
    double blockLeftPower = 0.0;
    double blockRightPower = 0.0;
    const auto* left = buffer.getReadPointer (0);
    const auto* right = inputChannels > 1 ? buffer.getReadPointer (1) : left;

    for (int sample = 0; sample < numSamples; ++sample)
    {
        const auto l = left[sample];
        const auto r = right[sample];
        const std::array<float, channelCount> values {
            l, r, (l + r) * 0.5f, (l - r) * 0.5f
        };
        for (std::size_t channel = 0; channel < values.size(); ++channel)
        {
            const auto value = values[channel];
            blockPeaks[channel] = std::max (blockPeaks[channel], std::abs (value));
            blockPowers[channel] += static_cast<double> (value) * value;
        }
        blockCrossPower += static_cast<double> (l) * r;
        blockLeftPower += static_cast<double> (l) * l;
        blockRightPower += static_cast<double> (r) * r;
    }

    const auto peakRelease = std::exp (-static_cast<double> (numSamples)
                                       / (peakReleaseSeconds * sampleRate));
    const auto rmsSmoothing = std::exp (-static_cast<double> (numSamples)
                                        / (rmsSmoothingSeconds * sampleRate));
    const auto stereoSmoothing = std::exp (-static_cast<double> (numSamples)
                                           / (stereoSmoothingSeconds * sampleRate));
    for (std::size_t channel = 0; channel < channelCount; ++channel)
    {
        const auto blockRmsPower = blockPowers[channel] / static_cast<double> (numSamples);
        peakLevels[channel] = std::max (blockPeaks[channel], peakLevels[channel]
                                                            * static_cast<float> (peakRelease));
        rmsPowers[channel] = static_cast<float> (
            rmsPowers[channel] * rmsSmoothing + blockRmsPower * (1.0 - rmsSmoothing));
        const auto rms = std::sqrt (std::max (0.0f, rmsPowers[channel]))
                       * rmsCalibrationGain;
        peakHoldLevels[channel] = std::max (peakHoldLevels[channel], blockPeaks[channel]);
        rmsHoldLevels[channel] = std::max (rmsHoldLevels[channel], rms);
    }

    overLevelLatched = overLevelLatched || blockPeaks[0] > 1.0f || blockPeaks[1] > 1.0f;
    const auto inverseSampleCount = 1.0 / static_cast<double> (numSamples);
    smoothedCrossPower = smoothedCrossPower * stereoSmoothing
                       + blockCrossPower * inverseSampleCount * (1.0 - stereoSmoothing);
    smoothedLeftPower = smoothedLeftPower * stereoSmoothing
                      + blockLeftPower * inverseSampleCount * (1.0 - stereoSmoothing);
    smoothedRightPower = smoothedRightPower * stereoSmoothing
                       + blockRightPower * inverseSampleCount * (1.0 - stereoSmoothing);
    publishSnapshot();
}

MeterMasterProcessor::MeterSnapshot MeterMasterProcessor::copyMeterSnapshot() const noexcept
{
    MeterSnapshot result;
    for (std::size_t channel = 0; channel < channelCount; ++channel)
    {
        result.peak[channel] = publishedPeak[channel].load (std::memory_order_relaxed);
        result.rms[channel] = publishedRms[channel].load (std::memory_order_relaxed);
        result.peakHold[channel] = publishedPeakHold[channel].load (std::memory_order_relaxed);
        result.rmsHold[channel] = publishedRmsHold[channel].load (std::memory_order_relaxed);
    }
    result.correlation = publishedCorrelation.load (std::memory_order_relaxed);
    result.balance = publishedBalance.load (std::memory_order_relaxed);
    result.over = publishedOver.load (std::memory_order_relaxed);
    return result;
}

float MeterMasterProcessor::dynamicRangeDb (float livePeak, float calibratedRms) noexcept
{
    // Uses the live block-peak envelope (450 ms release) minus calibrated RMS
    // from the 300 ms one-pole mean-square smoothing window.
    const auto peakDb = juce::Decibels::gainToDecibels (
        std::max (livePeak, minimumDisplayLevel));
    const auto rmsDb = juce::Decibels::gainToDecibels (
        std::max (calibratedRms, minimumDisplayLevel));
    return peakDb - rmsDb;
}

void MeterMasterProcessor::resetHolds() noexcept
{
    resetRequested.store (true, std::memory_order_relaxed);
    for (std::size_t channel = 0; channel < channelCount; ++channel)
    {
        publishedPeakHold[channel].store (0.0f, std::memory_order_relaxed);
        publishedRmsHold[channel].store (0.0f, std::memory_order_relaxed);
    }
    publishedOver.store (false, std::memory_order_relaxed);
}

void MeterMasterProcessor::publishSnapshot() noexcept
{
    for (std::size_t channel = 0; channel < channelCount; ++channel)
    {
        publishedPeak[channel].store (peakLevels[channel], std::memory_order_relaxed);
        publishedRms[channel].store (std::sqrt (std::max (0.0f, rmsPowers[channel]))
                                         * rmsCalibrationGain,
                                     std::memory_order_relaxed);
        publishedPeakHold[channel].store (peakHoldLevels[channel], std::memory_order_relaxed);
        publishedRmsHold[channel].store (rmsHoldLevels[channel], std::memory_order_relaxed);
    }

    const auto totalPower = smoothedLeftPower + smoothedRightPower;
    const auto correlationDenominator = std::sqrt (smoothedLeftPower * smoothedRightPower);
    const auto correlation = correlationDenominator > 1.0e-12
        ? static_cast<float> (smoothedCrossPower / correlationDenominator) : 0.0f;
    const auto balance = totalPower > 1.0e-12
        ? static_cast<float> ((smoothedRightPower - smoothedLeftPower) / totalPower) : 0.0f;
    publishedCorrelation.store (std::clamp (correlation, -1.0f, 1.0f),
                                std::memory_order_relaxed);
    publishedBalance.store (std::clamp (balance, -1.0f, 1.0f),
                            std::memory_order_relaxed);
    publishedOver.store (overLevelLatched, std::memory_order_relaxed);
}

juce::AudioProcessorEditor* MeterMasterProcessor::createEditor()
{
    return createMeterMasterEditor (*this);
}
