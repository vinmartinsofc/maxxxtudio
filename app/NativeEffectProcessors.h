#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

class UtilityProcessor final : public juce::AudioProcessor
{
public:
    static constexpr const char* pluginIdentifier = "MaXXXtudio.Utility";
    static constexpr float minimumRateHz = 0.01f;
    static constexpr float maximumRateHz = 100.0f;

    UtilityProcessor();
    static float rateFromNormalized (float normalized)
    {
        return minimumRateHz * std::pow (maximumRateHz / minimumRateHz,
                                         std::clamp (normalized, 0.0f, 1.0f));
    }
    static float normalizedFromRate (float rate)
    {
        const auto clampedRate = std::clamp (rate, minimumRateHz, maximumRateHz);
        return std::log (clampedRate / minimumRateHz)
             / std::log (maximumRateHz / minimumRateHz);
    }
    static float migrateLegacyRate (float normalized)
    {
        const auto oldRate = 0.05f + std::clamp (normalized, 0.0f, 1.0f) * 9.95f;
        return normalizedFromRate (oldRate);
    }
    double modulationPhase() const { return currentLfoPhase.load (std::memory_order_relaxed); }
    float outputPeak (int channel) const
    {
        return channel >= 0 && channel < 2
             ? outputPeaks[static_cast<std::size_t> (channel)].load (std::memory_order_relaxed)
             : 0.0f;
    }
    float getOutputPeak (int channel) const noexcept
    {
        return outputPeaks[static_cast<std::size_t> (std::clamp (channel, 0, 1))]
            .load (std::memory_order_relaxed);
    }
    juce::String getPresetName() const { return presetName; }
    void setPresetName (const juce::String& name) { presetName = name; }
    const juce::String getName() const override { return "Volume Master"; }
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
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
    double sampleRate = 44100.0;
    float dcPreviousInput[2] {};
    float dcPreviousOutput[2] {};
    float bassLowpass[2] {};
    std::atomic<double> currentLfoPhase { 0.0 };
    std::array<std::atomic<float>, 2> outputPeaks {};
    juce::String presetName;
};

class CompMasterProcessor final : public juce::AudioProcessor
{
public:
    static constexpr const char* pluginIdentifier = "MaXXXtudio.CompMaster";
    static constexpr int scopeBufferSize = 8192;
    struct ScopeColumn
    {
        float minimum = 0.0f, maximum = 0.0f, gainReductionDb = 0.0f;
    };
    CompMasterProcessor();
    const juce::String getName() const override { return "Comp Master"; }
    void prepareToPlay (double newSampleRate, int) override;
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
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

    int copyScopeSnapshot (ScopeColumn* destination, int capacity) const;
    float inputPeak (int channel) const;
    float outputPeak (int channel) const;
    float inputRms (int channel) const;
    float outputRms (int channel) const;
    float outputPeakHold() const { return outputPeakHoldValue.load (std::memory_order_relaxed); }
    void resetVisualization();
    float gainReductionDb() const { return gainReduction.load (std::memory_order_relaxed); }
    juce::String getPresetName() const { return presetName; }
    void setPresetName (const juce::String& name) { presetName = name; }
    void selectABState (int slot);
    int activeABSlot() const { return activeAB; }

private:
    double sampleRate = 44100.0;
    int scopeDivider = 1;
    int scopeCounter = 0;
    std::atomic<int> scopeWritePosition { 0 };
    std::atomic<int> scopeAvailable { 0 };
    std::atomic<unsigned int> scopeResetRequested { 0 };
    std::atomic<unsigned int> scopeResetCompleted { 0 };
    float envelope = 0.0f;
    float scopeMinimum = 0.0f, scopeMaximum = 0.0f;
    float scopeGainReduction = 0.0f;
    std::unique_ptr<std::atomic<float>[]> scopeMinimums, scopeMaximums;
    std::unique_ptr<std::atomic<float>[]> scopeGainReductions;
    std::array<std::atomic<float>, 2> inputPeaks {}, outputPeaks {};
    std::array<std::atomic<float>, 2> inputRmsValues {}, outputRmsValues {};
    std::atomic<float> outputPeakHoldValue { 0.0f };
    std::atomic<float> gainReduction { 0.0f };
    std::array<std::array<float, 11>, 2> abState {};
    int activeAB = 0;
    juce::String presetName;
};

class ChainMasterProcessor final : public juce::AudioProcessor
{
public:
    static constexpr const char* pluginIdentifier = "MaXXXtudio.ChainMaster";

    ChainMasterProcessor();
    const juce::String getName() const override { return "Chain Master"; }
    void prepareToPlay (double newSampleRate, int) override;
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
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

    juce::AudioProcessorValueTreeState parameters;

    void setSidechainSourceTrackId (int trackId) noexcept
    {
        sidechainSourceTrackId.store (std::max (0, trackId), std::memory_order_release);
    }
    int getSidechainSourceTrackId() const noexcept
    {
        return sidechainSourceTrackId.load (std::memory_order_acquire);
    }

    std::function<std::vector<std::pair<int, juce::String>>()> sidechainSourcesProvider;
    std::function<void (int sourceTrackId)> onSidechainSourceSelected;

    float envelopeValueAt (float normalizedTime) const noexcept;
    float phase() const noexcept { return displayPhase.load (std::memory_order_relaxed); }
    float currentGainReduction() const noexcept { return displayGainReduction.load (std::memory_order_relaxed); }
    float inputLevel() const noexcept { return inputPeak.load (std::memory_order_relaxed); }
    float outputLevel() const noexcept { return outputPeak.load (std::memory_order_relaxed); }
    float sidechainLevel() const noexcept { return sidechainPeak.load (std::memory_order_relaxed); }

private:
    enum class Stage { Idle, Attack, Decay, Sustain, Release };

    struct Biquad
    {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
        float z1 = 0.0f, z2 = 0.0f;

        void reset() noexcept { z1 = z2 = 0.0f; }
        void setLowpass (double sampleRateHz, double cutoffHz, double q) noexcept;
        void setHighpass (double sampleRateHz, double cutoffHz, double q) noexcept;
        float process (float x) noexcept
        {
            const float y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };

    struct LinkwitzRiley4Channel
    {
        Biquad lp1, lp2, hp1, hp2;
        void reset() noexcept { lp1.reset(); lp2.reset(); hp1.reset(); hp2.reset(); }
        void setCutoff (double sampleRateHz, double cutoffHz) noexcept;
        void split (float x, float& lowOut, float& highOut) noexcept
        {
            lowOut = lp2.process (lp1.process (x));
            highOut = hp2.process (hp1.process (x));
        }
    };

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void updateCrossoverFilters (double sampleRateHz, float lowHz, float highHz) noexcept;

    double sampleRate = 44100.0;
    std::atomic<int> sidechainSourceTrackId { 0 };
    Stage stage = Stage::Idle;
    float envGain = 1.0f;
    float stageStartGain = 1.0f;
    int stageSamples = 0;
    float sidechainEnvelope = 0.0f;
    bool gateActive = false;
    std::int64_t lastSyncBeat = -1;

    float cachedLowHz = -1.0f, cachedHighHz = -1.0f;
    double cachedRate = 0.0;
    std::array<LinkwitzRiley4Channel, 2> lowSplits {}, highSplits {};

    std::atomic<float> displayPhase { 0.0f }, displayGainReduction { 0.0f };
    std::atomic<float> inputPeak { 0.0f }, outputPeak { 0.0f }, sidechainPeak { 0.0f };
};

class EqMasterProcessor final : public juce::AudioProcessor
{
public:
    static constexpr const char* pluginIdentifier = "MaXXXtudio.EqMaster";
    static constexpr int bandCount = 8;
    static constexpr int analyzerBufferSize = 8192;
    static constexpr int analyzerRingBufferSize = analyzerBufferSize * 2;
    static constexpr int analyzerHopSize = 1536;

    EqMasterProcessor();
    const juce::String getName() const override { return "EQ Master"; }
    void prepareToPlay (double newSampleRate, int) override;
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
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
    void selectABState (int slot);
    int activeABSlot() const { return activeAB; }
    int copyAnalyzerSnapshot (bool postEq, float* destination, int capacity) const;
    int copyAnalyzerSnapshotAt (bool postEq, float* destination, int capacity,
                                std::uint64_t endSampleCount) const;
    std::uint64_t analyzerSamplesWritten() const noexcept
    {
        return analyzerTotalSamples.load (std::memory_order_acquire);
    }
    std::uint64_t analyzerResetGeneration() const noexcept
    {
        return analyzerResetCount.load (std::memory_order_acquire);
    }
    float analyzerSampleRateHz() const noexcept
    {
        return analyzerSampleRate.load (std::memory_order_acquire);
    }
    bool waitForAnalyzerWorkerSignal (int timeoutMilliseconds)
    {
        return analyzerDataAvailable.wait (timeoutMilliseconds);
    }
    void wakeAnalyzerWorker() { analyzerDataAvailable.signal(); }
    void resetAnalyzer();
    float getOutputPeak (int channel) const noexcept
    {
        return outputPeaks[static_cast<std::size_t> (std::clamp (channel, 0, 1))]
            .load (std::memory_order_relaxed);
    }
    juce::String getPresetName() const { return presetName; }
    void setPresetName (const juce::String& name) { presetName = name; }

private:
    struct BiquadState { double x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0; };
    struct CachedBiquad { double b0 = 0.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0; };

    double sampleRate = 44100.0;
    std::array<std::array<std::array<BiquadState, 2>, 4>, bandCount> states {};
    std::array<int, bandCount> lastFilterTypes {};
    std::array<int, bandCount> lastFilterSlopes {};
    std::array<std::array<CachedBiquad, 4>, bandCount> cachedCoefficients {};
    std::array<int, bandCount> cachedStageCounts {};
    std::array<float, bandCount> lastNormalizedFrequencies {};
    std::array<float, bandCount> lastNormalizedGains {};
    std::array<float, bandCount> lastNormalizedQualities {};
    std::array<bool, bandCount> cachedCoefficientsValid {};
    std::array<std::array<float, bandCount * 6 + 3>, 2> abState {};
    int activeAB = 0;
    std::atomic<float> analyzerSampleRate { 44100.0f };
    std::array<std::atomic<float>, analyzerRingBufferSize> analyzerPre {}, analyzerPost {};
    std::atomic<int> analyzerWritePosition { 0 };
    std::atomic<std::uint64_t> analyzerTotalSamples { 0 };
    std::atomic<std::uint64_t> analyzerResetCount { 0 };
    std::atomic<std::uint64_t> nextAnalyzerNotification { analyzerBufferSize };
    juce::WaitableEvent analyzerDataAvailable;
    std::array<std::atomic<float>, 2> outputPeaks {};
    juce::String presetName;
};

inline constexpr const char* nativePadEffectFormatName = "MaXXXtudio Native";
std::unique_ptr<juce::AudioProcessor> createNativeAudioEffectProcessor (
    const juce::String& identifier);
juce::PluginDescription createNativeAudioEffectDescription (
    const juce::String& identifier, const juce::AudioProcessor& processor);
