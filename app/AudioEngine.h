#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Arrangement.h"
#include "PluginState.h"
#include "Scale.h"
#include "Sequencer.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <utility>
#include <vector>

enum class AudioExportFormat
{
    Wav,
    Flac,
    Mp3
};

struct AudioExportOptions
{
    AudioExportFormat format = AudioExportFormat::Wav;
    int bitsPerSample = 24;
    int mp3BitrateKbps = 320;
    int flacCompressionLevel = 5;
    double startBeat = 0.0;
    bool normalize = false;
};

// Current block data, written by the graph and read by tracks (same audio thread).
struct BlockShared
{
    roll::BlockPlan plan;
    bool playing = false;
    bool flush = false;       // Release all notes in this block (pause, stop, seek).
};

class FeedbackDelayBuffer;
class SendGainProcessor;

// MIDI source for one track: plays its notes and merges in preview MIDI.
class TrackSource : public juce::AudioProcessor
{
public:
    explicit TrackSource (const BlockShared& s);

    void publishNotes (const std::vector<roll::Note>& notes);
    void preview (int pitch, bool on, float velocity = 0.8f);
    void activeMask (std::uint64_t& lo, std::uint64_t& hi) const { lo = maskLo; hi = maskHi; }

    const juce::String getName() const override { return "Track MIDI"; }
    void prepareToPlay (double sampleRate, int) override;
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return true; }
    double getTailLengthSeconds() const override { return 0.0; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

    static constexpr size_t maxNotes = 8192;

private:
    const BlockShared& shared;
    roll::Sequencer sequencer;
    std::vector<roll::MidiEvent> events;
    std::vector<roll::Note> localNotes, pendingNotes;
    juce::SpinLock notesLock;
    unsigned notesVersion = 0, localVersion = 0;
    juce::MidiMessageCollector previewCollector;
    juce::MidiBuffer previewBuffer;
    std::atomic<std::uint64_t> maskLo { 0 }, maskHi { 0 };
};

// Track volume / pan / mute (stereo).
class TrackMixer : public juce::AudioProcessor
{
public:
    explicit TrackMixer (const BlockShared&);
    void set (float gain, float pan, bool muted, bool controlMuted);
    void setAutomation (const std::vector<roll::AutomationEnvelope>&);
    float liveGain() const { return liveGainValue.load (std::memory_order_relaxed); }
    float livePan() const { return livePanValue.load (std::memory_order_relaxed); }
    bool liveMute() const { return liveMuteValue.load (std::memory_order_relaxed); }
    float peak() const { return peakLevel; }
    float peakLeft() const { return peakLeftLevel.load (std::memory_order_relaxed); }
    float peakRight() const { return peakRightLevel.load (std::memory_order_relaxed); }
    float rmsLeft() const { return rmsLeftLevel.load (std::memory_order_relaxed); }
    float rmsRight() const { return rmsRightLevel.load (std::memory_order_relaxed); }
    float rms() const { return rmsLevel.load (std::memory_order_relaxed); }
    void resetPeak();

    const juce::String getName() const override { return "Track Mixer"; }
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

private:
    void updateMeters (float peakNow, float peakLeftNow, float peakRightNow,
                       double sumSquares, std::size_t sampleCount,
                       const std::array<double, 2>& channelSumSquares,
                       const std::array<std::size_t, 2>& channelSampleCounts,
                       int numChannels, int numSamples);

    const BlockShared& shared;
    std::atomic<float> targetGain { 1.0f }, targetPan { 0.0f }, peakLevel { 0.0f },
                        peakLeftLevel { 0.0f }, peakRightLevel { 0.0f }, rmsLevel { 0.0f },
                        rmsLeftLevel { 0.0f }, rmsRightLevel { 0.0f };
    std::atomic<bool> mute { false }, controlMute { false };
    juce::SpinLock automationLock;
    std::vector<roll::AutomationEnvelope> pendingAutomation, localAutomation;
    std::uint64_t pendingAutomationVersion = 0, localAutomationVersion = 0;
    std::atomic<float> liveGainValue { 1.0f }, livePanValue { 0.0f };
    std::atomic<bool> liveMuteValue { false };
    float currentGain = 1.0f;
};

// Main graph: owns the transport clock.
class SequencerGraph : public juce::AudioProcessorGraph
{
public:
    static constexpr int visualizationSampleCount = 1024;

    SequencerGraph();
    ~SequencerGraph() override;

    // ---- message thread ----
    void setPlaying (bool p)       { playing = p; }
    bool isPlaying() const         { return playing; }
    void setMetronomeEnabled (bool enabled) { metronomeEnabled = enabled; }
    bool isMetronomeEnabled() const { return metronomeEnabled.load(); }
    void setMetronomeGain (float gain) { metronomeGain.store (std::clamp (gain, 0.0f, 1.0f)); }
    float getMetronomeGain() const { return metronomeGain.load(); }
    void rewind()                  { rewindRequested = true; }
    void seek (double beats)       { seekTarget = beats; seekRequested = true; }
    void setBpm (double b)         { bpm = b; }
    double getBpm() const          { return bpm; }
    void setLoop (bool l)          { loopEnabled = l; }
    bool isLoop() const            { return loopEnabled; }
    void setLoopRegion (double s, double e) { loopStart = s; loopEnd = e; }
    void setFeedbackBuffers (
        std::shared_ptr<const std::vector<std::shared_ptr<FeedbackDelayBuffer>>> buffers)
    {
        feedbackBuffers.store (std::move (buffers), std::memory_order_release);
    }
    double positionBeats() const   { return positionAtomic; }
    double audioCpuCurrent() const { return audioCpuCurrentValue.load (std::memory_order_relaxed); }
    double audioCpuAverage() const { return audioCpuAverageValue.load (std::memory_order_relaxed); }
    bool copyVisualizationSamples (std::array<float, visualizationSampleCount>& left,
                                   std::array<float, visualizationSampleCount>& right,
                                   double& sampleRate) const noexcept;
    const BlockShared& sharedBlock() const { return shared; }

    // ---- audio thread ----
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessorGraph::processBlock;

private:
    void publishVisualizationSamples (const juce::AudioBuffer<float>&) noexcept;

    roll::TransportClock clock;
    class TransportPlayHead;
    std::unique_ptr<TransportPlayHead> transportPlayHead;
    BlockShared shared;
    bool wasPlaying = false;
    std::atomic<bool>   playing { false }, rewindRequested { false }, seekRequested { false }, loopEnabled { true };
    std::atomic<bool> metronomeEnabled { false };
    std::atomic<float> metronomeGain { 1.0f };
    std::atomic<double> bpm { 120.0 }, loopStart { 0.0 }, loopEnd { 16.0 }, seekTarget { 0.0 }, positionAtomic { 0.0 };
    std::atomic<double> playHeadPosition { 0.0 };
    std::atomic<double> audioCpuCurrentValue { 0.0 }, audioCpuAverageValue { 0.0 };
    std::array<std::atomic<float>, visualizationSampleCount> visualizationLeft {}, visualizationRight {};
    std::atomic<int> visualizationWritePosition { 0 };
    std::atomic<std::uint64_t> visualizationSequence { 0 };
    std::atomic<std::shared_ptr<const std::vector<std::shared_ptr<FeedbackDelayBuffer>>>>
        feedbackBuffers;
    std::atomic<double> visualizationSampleRate { 44100.0 };
    int clickSamplesRemaining = 0;
    double clickPhase = 0.0, clickPhaseStep = 0.0;
    double freeMetronomeBeatPhase = 1.0;
    std::int64_t freeMetronomeBeatNumber = 0;
    float clickEnvelope = 0.0f, clickEnvelopeDecay = 0.0f;
};

struct DeviceInfo
{
    int  id = 0;
    juce::String name;
    juce::String pluginIdentifier;
    bool isInstrument = false;
    bool isBypassed = false;
    int groupId = 0;
    struct Parameter
    {
        int index = -1;
        juce::String id, name;
        float value = 0.0f;
    };
    std::vector<Parameter> automatableParameters;
};

struct DeviceTelemetry
{
    float outputLeft = 0.0f;
    float outputRight = 0.0f;
    float rmsLeft = 0.0f;
    float rmsRight = 0.0f;
    float dynamicRangeLeft = 0.0f;
    float dynamicRangeRight = 0.0f;
    float inputPeak = 0.0f;
    float gainReductionDb = 0.0f;
    float phase = 0.0f;
    float correlation = 0.0f;
    float balance = 0.0f;
    bool over = false;
    bool bypassed = false;
    std::uint32_t drumLoadedMask = 0;
    std::uint32_t drumTriggeredMask = 0;
    std::array<std::uint32_t, 15> drumTriggerSeq {};
    std::array<juce::String, 15> drumPadNames {};
    static constexpr int scopeEnvelopeBins = 64;
    std::array<float, 32> trace {};
    int traceCount = 0;
    std::array<float, scopeEnvelopeBins> scopeLeftEnv {};
    std::array<float, scopeEnvelopeBins> scopeRightEnv {};
    int scopeEnvCount = 0;
};

struct DeviceParameterBridge
{
    std::function<bool (const juce::String& id)> hasParameter;
    std::function<float (const juce::String& id, float fallback)> getNormalized;
    std::function<float (const juce::String& id)> getDefaultNormalized;
    std::function<juce::String (const juce::String& id)> getValueText;
    std::function<void (const juce::String& id)> beginGesture;
    std::function<void (const juce::String& id, float normalized)> setNormalized;
    std::function<void (const juce::String& id)> endGesture;
};

struct PluginParameterGesture
{
    enum class Kind { Started, Ended, Touched };
    int trackId = 0;
    int deviceId = 0;
    int parameterIndex = -1;
    Kind kind = Kind::Started;
};

struct WaveformColumn
{
    float peak = 0.0f;
    float centroid = 0.0f;
    float flatness = 0.0f;
};

struct WaveformPeakRms
{
    float minimum = 0.0f;
    float maximum = 0.0f;
    float rms = 0.0f;
    std::uint32_t sampleCount = 0;
};

struct WaveformCacheLevel
{
    int blockSize = 0;
    int channelCount = 0;
    std::array<std::vector<WaveformPeakRms>, 2> channels;
};

class WaveformPyramid final
{
public:
    static constexpr int levelCount = 4;

    std::shared_ptr<const WaveformCacheLevel> getLevel (int index) const noexcept;
    int getRevision() const noexcept;
    void publishLevel (int index, std::shared_ptr<const WaveformCacheLevel> level);
    void setUpdateCallback (std::function<void()> callback);

private:
    std::array<std::shared_ptr<const WaveformCacheLevel>, levelCount> levels;
    std::atomic<int> revision { 0 };
    std::mutex callbackMutex;
    std::function<void()> updateCallback;
};

std::array<int, WaveformPyramid::levelCount> waveformBlockSizesForDuration (
    double durationSeconds) noexcept;
WaveformCacheLevel buildWaveformLevel (const juce::AudioBuffer<float>& samples,
                                       int blockSize);
WaveformCacheLevel reduceWaveformLevel (const WaveformCacheLevel& source,
                                        int targetBlockSize);

struct AudioFileData
{
    juce::File file;
    std::shared_ptr<juce::AudioBuffer<float>> samples;
    std::shared_ptr<WaveformPyramid> waveformPyramid;
    std::vector<roll::WaveformRange> waveform;
    std::vector<float> waveformRms;
    std::vector<WaveformColumn> waveformColumns;
    std::vector<float> spectrum;
    int spectrumColumns = 0;
    int spectrumRows = 0;
    std::vector<double> transientSeconds;
    double sampleRate = 0.0;
    double durationSeconds = 0.0;
    int sourceChannelCount = 0;
    std::uint64_t sourceFileSize = 0;
    std::int64_t sourceFileModifiedMilliseconds = 0;
    double estimatedBpm = 0.0;
    juce::String estimatedKey;
};

struct AudioClipPlayback
{
    double startBeat = 0.0;
    double lengthBeats = 0.0;
    double sourceBpm = 120.0;
    double sourceOffsetSeconds = 0.0;
    double fadeInBeats = 0.0;
    double fadeOutBeats = 0.0;
    double fadeInCurve = 0.0;
    double fadeOutCurve = 0.0;
    double pitchSemitones = 0.0;
    double gainDb = 0.0;
    int warpMode = 0;
    std::shared_ptr<const AudioFileData> source;
    bool warpEnabled = true;
    bool reverse = false;
    std::vector<roll::AutomationEnvelope> automation;
    double durationSeconds = 0.0;
    double sourceLoopStartSeconds = 0.0;
    double sourceLoopEndSeconds = 0.0;
    std::vector<roll::AudioWarpMarker> warpMarkers;
};

class TrackAudioSource : public juce::AudioProcessor
{
public:
    explicit TrackAudioSource (const BlockShared&);
    void publishClips (const std::vector<AudioClipPlayback>&);
    const juce::String getName() const override { return "Track Audio"; }
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

private:
    struct WarpGrain
    {
        bool active = false;
        double readPosition = 0.0;
        int ageSamples = 0;
        int grainSize = 2048;
    };

    struct ClipStretchState
    {
        const AudioFileData* sourcePtr = nullptr;
        double startBeat = -1.0;
        double lastEndBeat = -1.0;
        double timelineSourcePos = 0.0;
        int activeWarpMode = -1;
        bool reverse = false;
        std::array<WarpGrain, 2> grains {};
    };

    const BlockShared& shared;
    juce::SpinLock clipsLock;
    std::vector<AudioClipPlayback> pendingClips, localClips;
    std::vector<ClipStretchState> pendingStretchStates, localStretchStates;
    std::uint64_t pendingVersion = 0, localVersion = 0;
};

class AudioPreviewSource : public juce::AudioProcessor
{
public:
    AudioPreviewSource();
    void play (std::shared_ptr<const AudioFileData>, double startPositionSeconds = 0.0);
    void pause();
    void resume();
    void seek (double positionSeconds);
    void stop();
    double getPositionSeconds() const
    {
        return positionRequestVersion.load() != appliedPositionRequestVersion.load()
            ? requestedPositionSeconds.load() : playheadSeconds.load();
    }
    bool isPlaying() const { return playing.load(); }
    void setGain (float gain) { targetGain.store (std::clamp (gain, 0.0f, 1.0f)); }
    const juce::String getName() const override { return "Audio Preview"; }
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

private:
    juce::SpinLock sourceLock;
    std::shared_ptr<const AudioFileData> pendingSource, localSource;
    std::uint64_t pendingVersion = 0, localVersion = 0;
    std::atomic<bool> playing { false };
    std::atomic<bool> hasSource { false };
    std::atomic<double> requestedPositionSeconds { 0.0 }, playheadSeconds { 0.0 };
    std::atomic<std::uint64_t> positionRequestVersion { 0 }, appliedPositionRequestVersion { 0 };
    std::uint64_t localPositionRequestVersion = 0;
    std::atomic<float> targetGain { 0.5f };
    float currentGain = 0.5f;
    double positionSamples = 0.0;
};

class AudioEngine : private juce::ChangeListener
{
public:
    enum class IsolatedEditorResult { notIsolated, opened, noEditor, failed };
    static double estimateAudioBpm (const juce::AudioBuffer<float>&, double sampleRate);
    static double extractBpmFromFileName (const juce::String& fileNameWithoutExtension);
    std::function<void (int trackId, int deviceId, const juce::String& pluginName,
                        const juce::String& failureReason)> onPluginCrashed;

    static constexpr int masterTrackId = 0;
    static constexpr const char* drumRackPluginIdentifier = "MaXXXtudio.DrumRack";
    static constexpr const char* sampleMasterPluginIdentifier = "MaXXXtudio.SampleMaster";
    static constexpr const char* utilityPluginIdentifier = "MaXXXtudio.Utility";
    static constexpr const char* harmonicMasterPluginIdentifier = "MaXXXtudio.HarmonicMaster";
    static constexpr const char* compMasterPluginIdentifier = "MaXXXtudio.CompMaster";
    static constexpr const char* chainMasterPluginIdentifier = "MaXXXtudio.ChainMaster";
    static constexpr const char* chorusMasterPluginIdentifier = "MaXXXtudio.ChorusMaster";
    static constexpr const char* eqMasterPluginIdentifier = "MaXXXtudio.EqMaster";
    static constexpr const char* delayMasterPluginIdentifier = "MaXXXtudio.DelayMaster";
    static constexpr const char* echoMasterPluginIdentifier = "MaXXXtudio.EchoMaster";
    static constexpr const char* reverbMasterPluginIdentifier = "MaXXXtudio.ReverbMaster";
    static constexpr const char* scopeMasterPluginIdentifier = "MaXXXtudio.ScopeMaster";
    static constexpr const char* filterMasterPluginIdentifier = "MaXXXtudio.FilterMaster";
    static constexpr const char* meterMasterPluginIdentifier = "MaXXXtudio.MeterMaster";
    static bool isNativeEffectIdentifier (const juce::String& identifier)
    {
        return identifier == utilityPluginIdentifier
            || identifier == harmonicMasterPluginIdentifier
            || identifier == compMasterPluginIdentifier
            || identifier == chainMasterPluginIdentifier
            || identifier == chorusMasterPluginIdentifier
            || identifier == eqMasterPluginIdentifier
            || identifier == delayMasterPluginIdentifier
            || identifier == echoMasterPluginIdentifier
            || identifier == reverbMasterPluginIdentifier
            || identifier == scopeMasterPluginIdentifier
            || identifier == filterMasterPluginIdentifier
            || identifier == meterMasterPluginIdentifier;
    }
    static bool isNativeInstrumentIdentifier (const juce::String& identifier)
    {
        return identifier == drumRackPluginIdentifier
            || identifier == sampleMasterPluginIdentifier;
    }

    class DeviceParameterObserver;

    AudioEngine();
    ~AudioEngine();

    SequencerGraph& graph()                    { return seqGraph; }
    juce::AudioPluginFormatManager& formats()  { return formatManager; }
    juce::AudioDeviceManager& audioDeviceManager() { return deviceManager; }
    const juce::AudioFormatManager& audioFormats() const { return audioFormatManager; }

    // Tracks
    void addTrack (int trackId, roll::TrackType type = roll::TrackType::Midi);
    void setTrackType (int trackId, roll::TrackType type);
    void removeTrack (int trackId);
    void publishNotes (int trackId, const std::vector<roll::Note>& notes);
    void publishAudioClips (int trackId, const std::vector<AudioClipPlayback>& clips);
    void setTrackFrozen (int trackId, bool frozen);
    void setMixer (int trackId, float gain, float pan, bool muted);
    void setMixer (int trackId, float gain, float pan, bool muted, bool controlMuted);
    void setTrackSends (int trackId, const std::vector<roll::TrackSend>& sends,
                        bool preFaderSends);
    void setTrackAutomation (int trackId, const std::vector<roll::AutomationEnvelope>&);
    void setPluginAutomationOverride (int trackId, int deviceId, int parameterIndex, bool enabled);
    void setTrackRouting (int trackId, roll::TrackOutputRouting routing, int parentGroupId = 0);
    void setMasterMixer (float gain, float pan, bool muted = false);
    void resetPeak (int trackId);
    void previewNote (int trackId, int pitch, bool on, float velocity = 0.8f);
    void activeMask (int trackId, std::uint64_t& lo, std::uint64_t& hi) const;
    float mixerGain (int trackId) const;
    float mixerPan (int trackId) const;
    bool mixerMuted (int trackId) const;
    double trackTailLengthSeconds (int trackId) const;
    float peak (int trackId) const;
    std::pair<float, float> peakStereo (int trackId) const;
    std::pair<float, float> rmsStereo (int trackId) const;
    float rms (int trackId) const;
    float masterPeak() const;
    std::pair<float, float> masterPeakStereo() const;

    // Track devices (plugins): the instrument always comes first, followed by effects.
    void addDevice (int trackId, const juce::PluginDescription&,
                    std::function<void (const juce::String& error, int deviceId)> onDone,
                    int insertionIndex = -1, bool allowDuplicate = false);
    int addDrumRack (int trackId);
    int addSampleMaster (int trackId);
    void setProjectScale (roll::Scale scale);
    int addUtility (int trackId);
    int addNativeEffect (int trackId, const juce::String& identifier, int insertionIndex = -1,
                         bool allowDuplicate = false);
    void addPadEffect (int trackId, int rackDeviceId, int pad,
                       const juce::PluginDescription&, std::function<void (const juce::String&)> onDone);
    void addNativePadEffect (int trackId, int rackDeviceId, int pad,
                             const juce::String& identifier,
                             std::function<void (const juce::String&)> onDone);
    std::unique_ptr<juce::AudioProcessorEditor> createPadEffectEditor (int trackId, int rackDeviceId,
                                                                       int pad, int effectIndex);
    void loadAudioFileAsync (
        const juce::File&,
        std::function<void (const juce::String&, std::shared_ptr<const AudioFileData>)>,
        bool includeWaveformAnalysis = false);
    void analyzeAudioFileAsync (const juce::File&, std::function<void (const juce::String&, std::shared_ptr<const AudioFileData>)>);
    void previewAudio (std::shared_ptr<const AudioFileData> source,
                       double startPositionSeconds = 0.0);
    void pauseAudioPreview();
    void resumeAudioPreview();
    void seekAudioPreview (double positionSeconds);
    void stopAudioPreview();
    double getAudioPreviewPositionSeconds() const;
    bool isAudioPreviewPlaying() const;
    void setAudioPreviewGain (float gain);
    bool beginOfflineRender (juce::String& error);
    bool beginOfflineRender (juce::String& error, double requestedSampleRate);
    bool beginOfflineTrackRender (int trackId, juce::String& error);
    juce::Result renderMaster (const juce::File&,
                               double durationSeconds,
                               const AudioExportOptions&,
                               std::function<void (double)> onProgress,
                               std::function<bool()> shouldCancel);
    juce::Result renderMasterToWav (const juce::File&,
                                   double durationSeconds,
                                   std::function<void (double)> onProgress,
                                   std::function<bool()> shouldCancel);
    juce::Result renderTrackRange (double startBeat,
                                   double lengthBeats,
                                   juce::AudioBuffer<float>& destination,
                                   std::function<void (double)> onProgress,
                                   std::function<bool()> shouldCancel);
    double offlineRenderSampleRate() const { return offlineRenderRate; }
    void finishOfflineRender();
    bool canAcceptPlugin (int trackId, const juce::PluginDescription&) const;
    void removeDevice (int trackId, int deviceId);
    bool moveDevice (int trackId, int deviceId, int direction);
    bool reorderDevice (int trackId, int deviceId, int targetDeviceId, bool afterTarget);
    bool groupDevices (int trackId, const std::vector<int>& deviceIds);
    bool ungroupDevices (int trackId, const std::vector<int>& deviceIds);
    void setDeviceBypassed (int trackId, int deviceId, bool bypassed);
    bool setChainMasterSidechainTrack (int targetTrackId, int deviceId, int sourceTrackId);
    int chainMasterSidechainTrack (int targetTrackId, int deviceId) const;
    std::vector<int> activeSidechainSourcesForTrack (int targetTrackId) const;
    std::vector<DeviceInfo> devices (int trackId) const;
    juce::String pluginParameterValueText (int trackId, const roll::AutomationTarget&,
                                           double normalizedValue) const;
    std::vector<PluginParameterGesture> consumePluginParameterGestures();
    std::vector<PluginState> getPluginStates (
        const std::vector<int>& trackIds = {},
        const std::vector<PluginState>& reusableStates = {},
        bool* stateCaptureSucceeded = nullptr,
        juce::String* stateCaptureError = nullptr);
    bool restorePluginState (int trackId, int deviceId, const juce::MemoryBlock&);
    IsolatedEditorResult showIsolatedDeviceEditor (int trackId, int deviceId,
                                                    int editorX = -1, int editorY = -1);
    IsolatedEditorResult showIsolatedPadEffectEditor (int trackId, int rackDeviceId,
                                                       int pad, int effectIndex,
                                                       int editorX = -1, int editorY = -1);
    std::unique_ptr<juce::AudioProcessorEditor> createDeviceEditor (int trackId, int deviceId);
    juce::AudioProcessor* deviceProcessor (int trackId, int deviceId) const;
    DeviceParameterBridge deviceParameterBridge (int trackId, int deviceId) const;
    DeviceTelemetry deviceTelemetry (int trackId, int deviceId) const;
    void triggerDrumRackPad (int trackId, int deviceId, int pad);
    bool loadDrumRackPadSample (int trackId, int deviceId, int pad, const juce::File& file,
                                juce::String& error);
    void saveAudioDeviceSettings();

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    struct Device
    {
        int id;
        juce::AudioProcessorGraph::Node::Ptr node;
        juce::String name, pluginIdentifier;
        bool instrument;
        int groupId = 0;
        std::shared_ptr<DeviceParameterObserver> parameterObserver;
    };
    struct TrackNodes
    {
        struct SendNode
        {
            int targetTrackId = 0;
            juce::AudioProcessorGraph::Node::Ptr node;
            SendGainProcessor* processor = nullptr;
            std::shared_ptr<FeedbackDelayBuffer> feedbackBuffer;
        };
        juce::AudioProcessorGraph::Node::Ptr source, mixer, preMixerOutput;
        juce::AudioProcessorGraph::Node::Ptr automationNode;
        juce::AudioProcessorGraph::Node::Ptr freezeSource;
        TrackSource* sourcePtr = nullptr;
        TrackAudioSource* audioSourcePtr = nullptr;
        TrackAudioSource* freezeSourcePtr = nullptr;
        TrackMixer*  mixerPtr = nullptr;
        juce::AudioProcessor* automationProcessor = nullptr;
        std::vector<roll::AutomationEnvelope> automation;
        bool audioTrack = false;
        bool frozen = false;
        bool isMaster = false;
        bool isGroup = false;
        bool isReturn = false;
        bool preFaderSends = false;
        int parentGroupId = 0;
        roll::TrackOutputRouting routing = roll::TrackOutputRouting::Master;
        std::vector<Device> devices;
        std::vector<roll::TrackSend> sends;
        std::vector<SendNode> sendNodes;
    };

    TrackNodes* find (int trackId);
    const TrackNodes* find (int trackId) const;
    int installNativeInstrument (int trackId, const juce::String& name,
                                 const juce::String& identifier,
                                 std::unique_ptr<juce::AudioProcessor> processor);
    juce::String failedPluginName() const;
    bool beginOfflineRenderInternal (juce::String& error, int captureTrackId,
                                     double requestedSampleRate = 0.0);
    void rewire (TrackNodes&);
    void rewireSends (TrackNodes&);
    void updateFeedbackInputs();
    void rewireMaster();
    void rewireChainSidechains();
    void clearConnectionsOf (juce::AudioProcessorGraph::NodeID);
    void clearOutputConnectionsOf (juce::AudioProcessorGraph::NodeID);

    juce::AudioDeviceManager deviceManager;
    juce::AudioPluginFormatManager formatManager;
    juce::AudioFormatManager audioFormatManager;
    juce::ThreadPool audioLoadPool { 1 };
    SequencerGraph seqGraph;
    juce::AudioProcessorPlayer player;
    juce::AudioProcessorGraph::Node::Ptr outputNode;
    juce::AudioProcessorGraph::Node::Ptr previewNode;
    juce::AudioProcessorGraph::Node::Ptr offlineCaptureNode;
    juce::AudioProcessor* offlineCaptureProcessor = nullptr;
    AudioPreviewSource* previewSourcePtr = nullptr;
    std::map<int, TrackNodes> tracks;
    std::set<std::pair<int, std::string>> pendingPluginLoads;
    int nextDeviceId = 1, nextDeviceGroupId = 1;
    bool offlineRenderActive = false, previousLoopEnabled = true, previousMetronomeEnabled = false;
    double previousPosition = 0.0;
    float previousMetronomeGain = 1.0f;
    double offlineRenderRate = 44100.0;
    int offlineRenderBlockSize = 512;
    roll::Scale currentProjectScale { 0, roll::Mode::Major };
};
