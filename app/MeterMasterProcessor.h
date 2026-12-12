#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>
#include <cstdint>

class MeterMasterProcessor final : public juce::AudioProcessor
{
public:
    static constexpr const char* pluginIdentifier = "MaXXXtudio.MeterMaster";
    static constexpr std::size_t channelCount = 4;
    static constexpr float kRmsCalibrationDb = 3.01f;

    struct MeterSnapshot
    {
        std::array<float, channelCount> peak {};
        std::array<float, channelCount> rms {};
        std::array<float, channelCount> peakHold {};
        std::array<float, channelCount> rmsHold {};
        float correlation = 0.0f;
        float balance = 0.0f;
        bool over = false;
    };

    MeterMasterProcessor();

    const juce::String getName() const override { return "Meter Master"; }
    void prepareToPlay (double sampleRate, int maximumExpectedSamplesPerBlock) override;
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

    MeterSnapshot copyMeterSnapshot() const noexcept;
    void resetHolds() noexcept;
    static float dynamicRangeDb (float livePeak, float calibratedRms) noexcept;

private:
    void publishSnapshot() noexcept;

    double sampleRate = 44100.0;
    float rmsCalibrationGain = 1.41421356f;
    std::array<float, channelCount> peakLevels {};
    std::array<float, channelCount> rmsPowers {};
    std::array<float, channelCount> peakHoldLevels {};
    std::array<float, channelCount> rmsHoldLevels {};
    double smoothedCrossPower = 0.0;
    double smoothedLeftPower = 0.0;
    double smoothedRightPower = 0.0;
    std::atomic<bool> resetRequested { false };
    std::array<std::atomic<float>, channelCount> publishedPeak {};
    std::array<std::atomic<float>, channelCount> publishedRms {};
    std::array<std::atomic<float>, channelCount> publishedPeakHold {};
    std::array<std::atomic<float>, channelCount> publishedRmsHold {};
    std::atomic<float> publishedCorrelation { 0.0f };
    std::atomic<float> publishedBalance { 0.0f };
    std::atomic<bool> publishedOver { false };
    bool overLevelLatched = false;
};
