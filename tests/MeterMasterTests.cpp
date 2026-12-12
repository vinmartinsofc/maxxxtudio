#include "AudioEngine.h"
#include "MeterMasterProcessor.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <cmath>

namespace
{
constexpr double testSampleRate = 48000.0;
constexpr int testBlockSize = 256;
constexpr double testFrequency = 1000.0;

void feedSine (MeterMasterProcessor& processor, float leftAmplitude,
               float rightAmplitude, double durationSeconds)
{
    const auto blockCount = static_cast<int> (std::ceil (
        durationSeconds * testSampleRate / testBlockSize));
    juce::AudioBuffer<float> block (2, testBlockSize);
    juce::MidiBuffer midi;
    auto phase = 0.0;
    const auto phaseIncrement = 2.0 * juce::MathConstants<double>::pi
                              * testFrequency / testSampleRate;

    for (int blockIndex = 0; blockIndex < blockCount; ++blockIndex)
    {
        for (int sample = 0; sample < testBlockSize; ++sample)
        {
            const auto value = static_cast<float> (std::sin (phase));
            phase += phaseIncrement;
            if (phase >= 2.0 * juce::MathConstants<double>::pi)
                phase -= 2.0 * juce::MathConstants<double>::pi;
            block.setSample (0, sample, value * leftAmplitude);
            block.setSample (1, sample, value * rightAmplitude);
        }
        processor.processBlock (block, midi);
    }
}

float toDb (float value)
{
    return juce::Decibels::gainToDecibels (value);
}
}

TEST_CASE ("Meter Master calibrates RMS to live sine peak and measures stereo image",
           "[meter-master]")
{
    MeterMasterProcessor stereo;
    stereo.prepareToPlay (testSampleRate, testBlockSize);
    feedSine (stereo, 0.5f, 0.5f, 2.0);
    const auto samePolarity = stereo.copyMeterSnapshot();

    CHECK (toDb (samePolarity.peak[0]) == Catch::Approx (-6.02f).margin (0.1f));
    CHECK (toDb (samePolarity.rms[0]) == Catch::Approx (-6.02f).margin (0.1f));
    CHECK (MeterMasterProcessor::dynamicRangeDb (samePolarity.peak[0],
                                                  samePolarity.rms[0])
           == Catch::Approx (0.0f).margin (0.5f));
    CHECK (samePolarity.correlation == Catch::Approx (1.0f).margin (0.001f));
    CHECK (samePolarity.balance == Catch::Approx (0.0f).margin (0.001f));

    MeterMasterProcessor fullScale;
    fullScale.prepareToPlay (testSampleRate, testBlockSize);
    feedSine (fullScale, 1.0f, 1.0f, 2.0);
    const auto fullScaleSine = fullScale.copyMeterSnapshot();
    CHECK (toDb (fullScaleSine.peak[0]) == Catch::Approx (0.0f).margin (0.1f));
    CHECK (toDb (fullScaleSine.rms[0]) == Catch::Approx (0.0f).margin (0.1f));
}

TEST_CASE ("Meter Master handles one-sided, inverted and over-level signals",
           "[meter-master]")
{
    MeterMasterProcessor leftOnly;
    leftOnly.prepareToPlay (testSampleRate, testBlockSize);
    feedSine (leftOnly, 0.5f, 0.0f, 2.0);
    const auto left = leftOnly.copyMeterSnapshot();
    CHECK (toDb (left.peak[0]) == Catch::Approx (-6.02f).margin (0.1f));
    CHECK (left.peak[1] == 0.0f);
    CHECK (left.rms[1] == 0.0f);
    CHECK (left.balance == Catch::Approx (-1.0f).margin (0.001f));
    CHECK (left.correlation == Catch::Approx (0.0f).margin (0.05f));

    MeterMasterProcessor inverted;
    inverted.prepareToPlay (testSampleRate, testBlockSize);
    feedSine (inverted, 0.5f, -0.5f, 2.0);
    const auto oppositePolarity = inverted.copyMeterSnapshot();
    CHECK (oppositePolarity.correlation == Catch::Approx (-1.0f).margin (0.001f));
    CHECK (oppositePolarity.balance == Catch::Approx (0.0f).margin (0.001f));

    MeterMasterProcessor over;
    over.prepareToPlay (testSampleRate, testBlockSize);
    feedSine (over, 1.5f, 1.5f, 2.0);
    const auto overLevel = over.copyMeterSnapshot();
    CHECK (toDb (overLevel.peak[0]) == Catch::Approx (3.52f).margin (0.1f));
    CHECK (toDb (overLevel.rms[0]) == Catch::Approx (3.52f).margin (0.1f));
    CHECK (overLevel.over);
    over.resetHolds();
    CHECK_FALSE (over.copyMeterSnapshot().over);
}

TEST_CASE ("Meter Master numeric holds stay at their maximum until reset",
           "[meter-master]")
{
    MeterMasterProcessor processor;
    processor.prepareToPlay (testSampleRate, testBlockSize);
    feedSine (processor, 0.8f, 0.8f, 1.5);
    const auto high = processor.copyMeterSnapshot();
    feedSine (processor, 0.2f, 0.2f, 2.0);
    const auto lower = processor.copyMeterSnapshot();

    CHECK (lower.peak[0] < high.peakHold[0]);
    CHECK (lower.peakHold[0] == high.peakHold[0]);
    CHECK (lower.rmsHold[0] == high.rmsHold[0]);

    processor.resetHolds();
    const auto reset = processor.copyMeterSnapshot();
    CHECK (reset.peakHold[0] == 0.0f);
    CHECK (reset.rmsHold[0] == 0.0f);
}

TEST_CASE ("Meter Master is registered as a native effect", "[meter-master]")
{
    CHECK (AudioEngine::isNativeEffectIdentifier (
        AudioEngine::meterMasterPluginIdentifier));
    AudioEngine engine;
    const auto deviceId = engine.addNativeEffect (
        AudioEngine::masterTrackId, AudioEngine::meterMasterPluginIdentifier);
    REQUIRE (deviceId != 0);
    const auto devices = engine.devices (AudioEngine::masterTrackId);
    CHECK (std::any_of (devices.begin(), devices.end(), [deviceId] (const auto& device)
    {
        return device.id == deviceId && device.name == "Meter Master";
    }));
}
