#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>

class FilterMasterProcessor final : public juce::AudioProcessor
{
public:
    static constexpr const char* pluginIdentifier = "MaXXXtudio.FilterMaster";
    static constexpr int filterCount = 4;
    static constexpr int spectrumBufferSize = 1024;

    FilterMasterProcessor();

    juce::AudioProcessorValueTreeState& getParameters() noexcept { return parameters; }
    void setParameterValue (const juce::String&, float);
    float getParameterValue (const juce::String&) const noexcept;
    bool copySpectrumSnapshot (float* destination, int capacity) const noexcept;
    float getOutputPeak (int channel) const noexcept
    {
        return outputPeaks[static_cast<std::size_t> (std::clamp (channel, 0, 1))]
            .load (std::memory_order_relaxed);
    }

    const juce::String getName() const override { return "Filter Master"; }
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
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
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

private:
    struct Biquad
    {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
        float a1 = 0.0f, a2 = 0.0f;
        float z1 = 0.0f, z2 = 0.0f;

        void setCoefficients (float, float, float, float, float) noexcept;
        float process (float) noexcept;
        void reset() noexcept { z1 = z2 = 0.0f; }
    };

    struct FilterState
    {
        std::array<std::array<Biquad, 4>, 2> sections;
    };

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void updateFilterCoefficients (int filter, float cutoff, float q,
                                   float gainDb, int type, int slope) noexcept;
    float processFilter (int filter, int channel, float sample,
                         float driveGain, int sections) noexcept;
    juce::AudioProcessorValueTreeState parameters;
    std::array<FilterState, filterCount> filters;
    std::array<std::atomic<float>, spectrumBufferSize> spectrumSamples {};
    std::array<std::atomic<float>, 2> outputPeaks {};
    std::atomic<int> spectrumWritePosition { 0 };
    double sampleRate = 44100.0;
    double lfoPhase = 0.0;
    float envelope = 0.0f;
};
