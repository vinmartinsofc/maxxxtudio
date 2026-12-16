#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>
#include <vector>

class ChorusMasterProcessor final : public juce::AudioProcessor
{
public:
    static constexpr const char* pluginIdentifier = "MaXXXtudio.ChorusMaster";

    ChorusMasterProcessor();

    juce::AudioProcessorValueTreeState& getParameters() noexcept { return parameters; }
    void setParameterValue (const juce::String&, float);
    float phase() const noexcept { return displayPhase.load (std::memory_order_relaxed); }
    float getOutputPeak (int channel) const noexcept
    {
        return outputPeaks[static_cast<std::size_t> (std::clamp (channel, 0, 1))]
            .load (std::memory_order_relaxed);
    }

    const juce::String getName() const override { return "Chorus Master"; }
    void prepareToPlay (double, int) override;
    void releaseResources() override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }
    bool isBusesLayoutSupported (const BusesLayout&) const override;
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
    float readDelay (int channel, double delaySamples) const noexcept;

    juce::AudioProcessorValueTreeState parameters;
    const std::atomic<float>* rateParameter = nullptr;
    const std::atomic<float>* depthParameter = nullptr;
    const std::atomic<float>* delayParameter = nullptr;
    const std::atomic<float>* widthParameter = nullptr;
    const std::atomic<float>* feedbackParameter = nullptr;
    const std::atomic<float>* mixParameter = nullptr;
    const std::atomic<float>* rateModeParameter = nullptr;
    const std::atomic<float>* divisionParameter = nullptr;
    const std::atomic<float>* modeParameter = nullptr;
    const std::atomic<float>* bypassParameter = nullptr;
    std::array<std::vector<float>, 2> delayLines;
    juce::SmoothedValue<float> rate, depth, delay, width, feedback, mix, active;
    std::size_t writeIndex = 0;
    double sampleRate = 44100.0;
    double lfoPhase = 0.0;
    std::atomic<float> displayPhase { 0.0f };
    std::array<std::atomic<float>, 2> outputPeaks {};
};
