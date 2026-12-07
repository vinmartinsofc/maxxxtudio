#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>
#include <vector>

class EchoMasterProcessor final : public juce::AudioProcessor
{
public:
    static constexpr const char* pluginIdentifier = "MaXXXtudio.EchoMaster";
    static constexpr int tapCount = 16;

    EchoMasterProcessor();

    juce::AudioProcessorValueTreeState& getParameters() { return parameters; }
    void setParameterValue (const juce::String&, float);
    void applyTap (double intervalMilliseconds);
    juce::StringArray getSavedRhythmPatternNames();
    bool saveRhythmPattern (const juce::String& name);
    bool loadRhythmPattern (const juce::String& name);
    float getInputPeakLeft() const { return inputPeaks[0].load (std::memory_order_relaxed); }
    float getInputPeakRight() const { return inputPeaks[1].load (std::memory_order_relaxed); }
    float getOutputPeakLeft() const { return outputPeaks[0].load (std::memory_order_relaxed); }
    float getOutputPeakRight() const { return outputPeaks[1].load (std::memory_order_relaxed); }

    const juce::String getName() const override { return "Echo Master"; }
    void prepareToPlay (double, int) override;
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
    enum RealtimeParameter
    {
        modeParam, styleParam, syncParam, tempoParam, delayParam, delayRightParam,
        divisionParam, divisionRightParam, feedbackParam, mixParam, saturationParam,
        inputGainParam, outputGainParam, lowCutParam, highCutParam, widthParam,
        offsetParam, accentParam, balanceParam, feedbackMixParam, feedbackBalanceParam,
        primeParam, repeatCountParam, patternLengthParam, warpParam, gridParam,
        rhythmShapeParam, panShapeParam, diffusionAmountParam, diffusionSizeParam,
        wobbleDepthParam, wobbleRateParam, wobbleShapeParam,
        lowEqGainParam, lowEqDecayParam, midEqGainParam, midEqDecayParam,
        highEqGainParam, highEqDecayParam, realtimeParameterCount
    };
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    float getParameter (const juce::String&) const;
    float getRealtimeParameter (RealtimeParameter) const noexcept;
    double getTempoForBlock() const;
    float readDelay (int channel, double delaySamples) const noexcept;
    float applyDiffusion (int channel, float input) noexcept;
    float applyTone (int channel, float input, float repeatDecay) noexcept;

    juce::AudioProcessorValueTreeState parameters;
    std::array<const std::atomic<float>*, realtimeParameterCount> realtimeParameters {};
    std::array<const std::atomic<float>*, tapCount> tapTimeParameters {};
    std::array<const std::atomic<float>*, tapCount> tapLevelParameters {};
    std::array<std::vector<float>, 2> delayLines;
    std::array<std::array<std::vector<float>, 4>, 2> diffusionLines;
    std::array<std::array<std::size_t, 4>, 2> diffusionIndices {};
    std::array<float, 2> lowCutState {}, highCutInput {}, highCutState {};
    std::array<float, 2> lowBandState {}, midBandState {};
    std::size_t writeIndex = 0;
    std::uint64_t processedSamples = 0;
    double sampleRate = 44100.0;
    double wobblePhase = 0.0;
    std::uint32_t randomState = 0x6d2b79f5u;
    float randomCurrent = 0.0f;
    std::array<std::atomic<float>, 2> inputPeaks { 0.0f, 0.0f };
    std::array<std::atomic<float>, 2> outputPeaks { 0.0f, 0.0f };
};
