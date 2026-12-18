#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "Scale.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

class SampleMasterProcessor final : public juce::AudioProcessor
{
public:
    static constexpr const char* pluginIdentifier = "MaXXXtudio.SampleMaster";
    static constexpr int maxVoices = 16;
    static constexpr int waveformPreviewBins = 256;

    enum class PlaybackMode
    {
        Classic = 0,
        OneShot = 1,
        MonoGlide = 2
    };

    struct PitchDetectionResult
    {
        bool valid = false;
        int midiNote = 60;
        float cents = 0.0f;
        float frequencyHz = 0.0f;
        float confidence = 0.0f;
    };

    struct SampleAsset
    {
        juce::File file;
        juce::String name;
        juce::AudioBuffer<float> buffer;
        double sampleRate = 44100.0;
        PitchDetectionResult detectedPitch;
        std::vector<std::pair<float, float>> waveformPeaks;
    };

    SampleMasterProcessor();
    ~SampleMasterProcessor() override = default;

    juce::AudioProcessorValueTreeState& getParameters() noexcept { return parameters; }
    const juce::AudioProcessorValueTreeState& getParameters() const noexcept { return parameters; }

    bool loadSampleFromFile (const juce::File& file, juce::String& error);
    bool loadSampleFromBuffer (juce::AudioBuffer<float> buffer,
                               double sampleRate,
                               const juce::String& name,
                               const juce::File& sourceFile = {});
    void clearSample();
    std::shared_ptr<const SampleAsset> currentSample() const;

    void setProjectScale (roll::Scale scale) noexcept;
    roll::Scale projectScale() const noexcept;
    bool isDetectedPitchInProjectScale() const;
    bool autoTuneRootToDetectedPitch();
    bool fitToProjectScale (bool snapToTonic = false);

    void triggerAudition (int midiNote, bool noteOn, float velocity = 0.85f);
    float currentNormalizedPlayhead() const noexcept
    {
        return playheadNormalized.load (std::memory_order_relaxed);
    }
    float getOutputPeak (int channel) const noexcept
    {
        return outputPeaks[static_cast<std::size_t> (std::clamp (channel, 0, 1))]
            .load (std::memory_order_relaxed);
    }
    bool stateRestoreSucceeded() const noexcept { return stateRestoreSucceededFlag; }

    static PitchDetectionResult detectPitch (const juce::AudioBuffer<float>& buffer, double sampleRate);
    static juce::String midiNoteName (int midiNote);
    static juce::String sampleFileLoadError (const juce::File& file);

    const juce::String getName() const override { return "Sample Master"; }
    void prepareToPlay (double sampleRate, int maximumExpectedSamplesPerBlock) override;
    void releaseResources() override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    bool acceptsMidi() const override { return true; }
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
    enum class EnvelopeStage
    {
        Idle,
        Attack,
        Decay,
        Sustain,
        Release
    };

    struct Voice
    {
        bool active = false;
        int originalMidiNote = -1;
        int midiChannel = 1;
        double targetPitchNote = 60.0;
        double currentPitchNote = 60.0;
        double playheadSamples = 0.0;
        float velocity = 1.0f;
        float envLevel = 0.0f;
        EnvelopeStage envStage = EnvelopeStage::Idle;
        bool oneShot = false;
        bool reverse = false;
        std::uint64_t age = 0;
    };

    struct AuditionEvent
    {
        int midiNote = 60;
        bool noteOn = false;
        float velocity = 0.85f;
    };

    struct BiquadFilter
    {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
        float a1 = 0.0f, a2 = 0.0f;
        float z1 = 0.0f, z2 = 0.0f;

        void setLowPass (double sampleRateHz, double cutoffHz, double resonance) noexcept;
        float process (float sample) noexcept;
        void reset() noexcept { z1 = z2 = 0.0f; }
    };

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void syncAssetForAudioThread();
    void drainAuditionQueue (juce::MidiBuffer& midi);
    void startVoice (int originalNote, int pitchedNote, int channel,
                     float velocity, bool monoGlide, bool oneShot, bool reverse,
                     int startSample, int endSample);
    void releaseVoice (int originalNote, int channel);
    static std::pair<float, float> sampleCubicStereo (const juce::AudioBuffer<float>& buffer,
                                                      double sampleIndex) noexcept;
    void setParameterNormalized (const juce::String& id, float plainValue);

    juce::AudioProcessorValueTreeState parameters;
    juce::AudioFormatManager formats;

    mutable juce::SpinLock sampleLock;
    std::shared_ptr<const SampleAsset> pendingAsset;
    std::shared_ptr<const SampleAsset> audioAsset;
    std::uint64_t pendingAssetVersion = 0;
    std::uint64_t audioAssetVersion = 0;

    std::atomic<int> projectScaleRoot { 0 };
    std::atomic<int> projectScaleMode { static_cast<int> (roll::Mode::Major) };

    static constexpr int auditionCapacity = 64;
    juce::AbstractFifo auditionFifo { auditionCapacity };
    std::array<AuditionEvent, auditionCapacity> auditionQueue {};

    std::array<Voice, maxVoices> voices {};
    std::array<int, maxVoices> monoHeldNotes {};
    int monoHeldCount = 0;
    std::uint64_t voiceCounter = 0;

    std::array<BiquadFilter, 2> outputFilter {};
    double outputSampleRate = 44100.0;
    double lastFilterCutoff = -1.0;
    double lastFilterRes = -1.0;
    std::atomic<float> playheadNormalized { -1.0f };
    std::array<std::atomic<float>, 2> outputPeaks {};
    bool stateRestoreSucceededFlag = true;
};
