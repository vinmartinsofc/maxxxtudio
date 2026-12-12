#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>
#include <vector>

class ReverbMasterProcessor final : public juce::AudioProcessor
{
public:
    static constexpr const char* pluginIdentifier = "MaXXXtudio.ReverbMaster";

    ReverbMasterProcessor();

    juce::AudioProcessorValueTreeState& getParameters() { return parameters; }
    void setParameterValue (const juce::String& id, float value);
    void resetParametersToDefaults();
    juce::String getPresetName() const { return presetName; }
    void setPresetName (const juce::String& name) { presetName = name; }
    float getOutputPeakLeft() const { return outputPeaks[0].load (std::memory_order_relaxed); }
    float getOutputPeakRight() const { return outputPeaks[1].load (std::memory_order_relaxed); }
    float getInputPeak (int channel) const
    {
        return inputPeaks[static_cast<std::size_t> (channel < 0 ? 0 : channel > 1 ? 1 : channel)]
            .load (std::memory_order_relaxed);
    }
    float getWetPeak (int channel) const
    {
        return wetPeaks[static_cast<std::size_t> (channel < 0 ? 0 : channel > 1 ? 1 : channel)]
            .load (std::memory_order_relaxed);
    }

    const juce::String getName() const override { return "Reverb Master"; }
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
    struct DelayLine
    {
        void prepare (std::size_t capacity);
        void reset();
        float read (std::size_t delaySamples) const;
        void write (float sample);

        std::vector<float> samples;
        std::size_t writeIndex = 0;
    };

    struct CombLine
    {
        void prepare (std::size_t capacity);
        void reset();
        float process (float input, std::size_t delaySamples,
                       float feedback, float dampingCoefficient);

        DelayLine line;
        float filterState = 0.0f;
    };

    struct AllpassLine
    {
        void prepare (std::size_t capacity);
        void reset();
        float process (float input, std::size_t delaySamples, float gain);

        DelayLine line;
    };

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    float getParameter (const char* id) const;

    juce::AudioProcessorValueTreeState parameters;
    std::array<std::array<CombLine, 4>, 2> combLines;
    std::array<std::array<AllpassLine, 2>, 2> allpassLines;
    std::array<std::vector<float>, 2> predelayBuffers;
    std::array<std::atomic<float>, 2> outputPeaks { 0.0f, 0.0f };
    std::array<std::atomic<float>, 2> inputPeaks { 0.0f, 0.0f };
    std::array<std::atomic<float>, 2> wetPeaks { 0.0f, 0.0f };
    std::size_t predelayWriteIndex = 0;
    double sampleRate = 44100.0;
    juce::String presetName;
};
