#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>
#include <cstdint>

class PanMasterProcessor final : public juce::AudioProcessor
{
public:
    static constexpr const char* pluginIdentifier = "MaXXXtudio.PanMaster";
    static constexpr int patternStepCount = 8;

    PanMasterProcessor();

    juce::AudioProcessorValueTreeState& getParameters() { return parameters; }
    float getCurrentPan() const { return currentPan.load (std::memory_order_relaxed); }
    float getCurrentPhase() const { return currentPhase.load (std::memory_order_relaxed); }
    float getInputEnvelope() const { return inputEnvelope.load (std::memory_order_relaxed); }
    int getTriggerCount() const { return triggerCount.load (std::memory_order_relaxed); }
    void setParameterValue (const juce::String&, float);
    void resetParametersToDefaults();
    void triggerManual();

    const juce::String getName() const override { return "Pan Master"; }
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    double getTailLengthSeconds() const override { return 0.0; }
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
    float getParameter (const char*) const;
    float nextRandomPosition();
    void registerTrigger();

    juce::AudioProcessorValueTreeState parameters;
    std::array<std::atomic<float>*, patternStepCount> stepParameters {};
    double sampleRate = 44100.0;
    double phase = 0.0;
    float smoothedPan = 0.0f;
    float randomPan = 0.0f;
    float envelope = 0.0f;
    std::array<float, 2> detectorLowpass {};
    std::uint32_t randomState = 0x6d2b79f5u;
    int triggerDividerCount = 0;
    bool pingPongRight = false;
    bool detectorWasAbove = false;
    std::atomic<bool> manualTriggerRequested { false };
    std::atomic<float> currentPan { 0.0f };
    std::atomic<float> currentPhase { 0.0f };
    std::atomic<float> inputEnvelope { 0.0f };
    std::atomic<int> triggerCount { 0 };
};
