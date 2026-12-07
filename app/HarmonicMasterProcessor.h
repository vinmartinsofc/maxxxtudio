#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>

class HarmonicMasterProcessor final : public juce::AudioProcessor
{
public:
    static constexpr const char* pluginIdentifier = "MaXXXtudio.HarmonicMaster";

    HarmonicMasterProcessor();

    juce::AudioProcessorValueTreeState& getParameters() { return parameters; }
    float getInputPeak (int channel) const;
    float getOutputPeak (int channel) const;
    float getEffectActivity() const { return effectActivity.load (std::memory_order_relaxed); }
    bool inputOverloaded() const { return inputClip.load (std::memory_order_relaxed); }
    bool outputOverloaded() const { return outputClip.load (std::memory_order_relaxed); }
    void clearInputMeterPeaks() noexcept;
    void clearOutputMeterPeaks() noexcept;
    void setParameterValue (const juce::String&, float);
    void resetParametersToDefaults();

    const juce::String getName() const override { return "Harmonic Master"; }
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

    static float shapeSample (float input, float curve);

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    float getParameter (const char*) const;
    float processEffect (float sample, float drive, float normalization) const;

    juce::AudioProcessorValueTreeState parameters;
    std::array<juce::dsp::LinkwitzRileyFilter<float>, 2> lowBandFilters;
    std::array<juce::dsp::LinkwitzRileyFilter<float>, 2> upperBandFilters;
    std::array<juce::dsp::LinkwitzRileyFilter<float>, 2> lowBandPhaseAlignmentFilters;
    std::array<std::atomic<float>, 2> inputPeaks {}, outputPeaks {};
    std::atomic<float> effectActivity { 0.0f };
    std::atomic<bool> inputClip { false }, outputClip { false };
};
