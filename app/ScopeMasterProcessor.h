#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>
#include <cstdint>

class ScopeMasterProcessor final : public juce::AudioProcessor
{
public:
    static constexpr const char* pluginIdentifier = "MaXXXtudio.ScopeMaster";
    static constexpr int scopeBufferSize = 2048;
    static constexpr int scopeColumnsPerSecond = 256;

    struct ScopeColumn
    {
        std::array<float, 2> minimum {};
        std::array<float, 2> maximum {};
    };

    ScopeMasterProcessor();

    const juce::String getName() const override { return "Scope Master"; }
    void prepareToPlay (double sampleRate, int maximumExpectedSamplesPerBlock) override;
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
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

    int copyScopeSnapshot (ScopeColumn* destination, int capacity) const;
    float consumePeak (int channel)
    {
        return peakLevels[channel <= 0 ? 0u : 1u].exchange (0.0f, std::memory_order_relaxed);
    }

private:
    void publishScopeColumn();

    double sampleRate = 44100.0;
    int samplesPerColumn = 172;
    int samplesInColumn = 0;
    std::uint64_t totalColumnsWritten = 0;
    std::array<float, 2> columnMinimum {};
    std::array<float, 2> columnMaximum {};
    std::array<std::array<std::atomic<float>, 2>, scopeBufferSize> minimums {};
    std::array<std::array<std::atomic<float>, 2>, scopeBufferSize> maximums {};
    std::array<std::atomic<std::uint32_t>, scopeBufferSize> columnVersions {};
    std::atomic<std::uint64_t> publishedColumnsWritten { 0 };
    std::array<std::atomic<float>, 2> peakLevels { 0.0f, 0.0f };
};
