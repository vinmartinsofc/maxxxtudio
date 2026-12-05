#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

class DelayMasterProcessor final : public juce::AudioProcessor
{
public:
    static constexpr const char* pluginIdentifier = "MaXXXtudio.DelayMaster";

    DelayMasterProcessor();

    juce::AudioProcessorValueTreeState& getParameters() { return parameters; }
    float getOutputPeak() const
    {
        const auto left = getOutputPeakLeft();
        const auto right = getOutputPeakRight();
        return left > right ? left : right;
    }
    float getOutputPeakLeft() const { return outputPeaks[0].load (std::memory_order_relaxed); }
    float getOutputPeakRight() const { return outputPeaks[1].load (std::memory_order_relaxed); }
    void setParameterValue (const juce::String& id, float value);
    void resetParametersToDefaults();
    void applyTap (double intervalMilliseconds);

    const juce::String getName() const override { return "Delay Master"; }
    void prepareToPlay (double sampleRate, int maximumExpectedSamplesPerBlock) override;
    void releaseResources() override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    float getParameter (const char* id) const;
    double getTempoForBlock() const;

    juce::AudioProcessorValueTreeState parameters;
    std::array<std::vector<float>, 2> delayLines;
    std::array<float, 2> lowPassState {};
    std::array<float, 2> highPassInput {};
    std::array<float, 2> highPassState {};
    std::array<float, 2> lofiHeld {};
    std::array<double, 2> currentDelaySamples {};
    std::size_t writeIndex = 0;
    double sampleRate = 44100.0;
    double modulationPhase = 0.0;
    double lofiPhase = 0.0;
    std::uint64_t silentInputSamples = 0;
    std::array<std::atomic<float>, 2> outputPeaks { 0.0f, 0.0f };
};
