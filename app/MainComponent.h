#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "AudioEngine.h"
#include "AudioExportDialog.h"
#include "AudioClipEditor.h"
#include "AudioFileBrowser.h"
#include "ArrangementView.h"
#include "BrowserPanel.h"
#include "DeviceView.h"
#include "GrooveBrowser.h"
#include "PianoRollEditor.h"
#include "PluginScanner.h"
#include "ProjectFile.h"
#include "ProjectModel.h"
#include "ReferenceMasterWindow.h"
#include "RollModel.h"
#include "TaskRegistry.h"
#include "TaskStatusBar.h"
#include "ThemeBackground.h"
#include "Theme.h"
#include "TransportBar.h"
#include <array>
#include <functional>
#include <map>
#include <optional>
#include <thread>
#include <tuple>
#include <vector>

class MainComponent : public juce::Component, public juce::DragAndDropContainer,
                      public juce::KeyListener, public juce::MidiInputCallback,
                      public juce::AudioIODeviceCallback,
                      private juce::ChangeListener, private juce::Timer
{
public:
    explicit MainComponent (
        std::function<void (theme::ThemeColors::Variant)> onThemeVariantChanged = {},
        std::function<void (mx::MxTheme::PluginVariant)> onPluginThemeChanged = {});
    ~MainComponent() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    bool keyPressed (const juce::KeyPress&, juce::Component*) override;
    bool keyStateChanged (bool isKeyDown) override;
    void setMainWindow (juce::TopLevelWindow*);
    void updatePluginWindowZOrder();
    void openProjectFromFile (const juce::File&);
    void offerRecoveryBeforeOpening (std::function<void()> continueStartup);
    void requestClose (std::function<void()> onCloseApproved);
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    class ActionIndicator;
    class ComputerMidiIndicator;
    class SpectrumAnalyzer;
    class StereoImager;
    class LoudnessHistory;
    class LocatorAutomationPanel;
    class MixerView;
    class PluginWindow;
    class PluginWindowNavigator;
    struct PluginHistoryRestore;
    struct PluginCopyOperation;
    struct RecordingSession;
    struct ActiveParameterGesture
    {
        int trackId = 0, deviceId = 0, parameterIndex = -1;
    };
    struct PluginAutomationWriteState
    {
        int trackId = 0, deviceId = 0, parameterIndex = -1;
        roll::AutomationTarget target;
        double lastBeat = 0.0, lastValue = 0.0;
        bool hasBaseline = false, hasEnvelope = false, failed = false;
    };

    void startSimulatedTask();
    void applyThemeVariant (theme::ThemeColors::Variant);
    void applyPluginThemeVariant (mx::MxTheme::PluginVariant);
    void loadDevice (const juce::PluginDescription&, int trackId = -1, int insertionIndex = -1);
    void addNativeDrumRackToTrack (int trackId);
    juce::String addNativeEffectToTrack (
        int trackId, const juce::String& identifier = AudioEngine::utilityPluginIdentifier,
        int insertionIndex = -1);
    void duplicateSelectedTrack (int trackId);
    void transferDeviceToTrack (int sourceTrackId, int sourceDeviceId, int targetTrackId,
                                int insertionIndex, bool copy);
    void openDeviceEditor (int trackId, int deviceId);
    void updateActionIndicator();
    void updateMouseInteractionFeedback();
    void setBrowserVisible (bool);
    void setAudioBrowserVisible (bool);
    void setFavoritesVisible (bool);
    void setBrowserFocusMode (bool);
    void selectBrowserFocusTab (int);
    void toggleBrowserFocusMode();
    void setPianoRollVisible (bool);
    void loadAudioFile (const juce::File&, int trackId, double startBeat);
    void consolidateAudioRange (double startBeat, double endBeat, int firstTrack, int lastTrack);
    void freezeTrack (int trackId);
    void unfreezeTrack (int trackId);
    void flattenTrack (int trackId);
    void openAudioClipEditor (int trackId, int clipId);
    void openGrooveBrowser();
    void previewGroove (const roll::GrooveTemplate&);
    void stopGroovePreview();
    juce::String applyGrooveToSelectedClip (const roll::GrooveTemplate&);
    juce::String removeGrooveFromSelectedClip();
    void refreshAudioClipEditor();
    void publishAudioTrack (int trackId);
    bool selectedTrackSpan (double& start, double& end) const;
    void playSelectedTrack();
    void resumeFromPausedPosition();
    void seekTransport (double beats);
    double projectEndBeat() const;
    bool handleFollowKeyPress (const juce::KeyPress&);
    void setFollowArrangementEnabled (bool);
    bool handleTransportKeyPress (const juce::KeyPress&);
    void loopSelectedTrack();
    void closeWindowsOfTrack (int trackId);
    void closeWindowsOfRack (int trackId, int rackDeviceId);
    void closeWindowsOfPad (int trackId, int rackDeviceId, int pad);
    void showProjectMenu();
    void confirmCreateNewProject();
    void createNewProject();
    void showOptionsWindow (bool showShortcuts = false);
    void setBoostedWaveforms (bool enabled);
    void showMixer();
    void chooseProjectFile (bool open, std::function<void (bool)> onSaveComplete = {});
    double enabledArrangementEndBeat() const;
    void openAudioExportDialog();
    void chooseAudioExportFile (const AudioExportDialog::Result&);
    void chooseMidiClipExportFile (int trackId, int clipId);
    void startAudioRender (const juce::File&, const AudioExportDialog::Result&);
    void setAudioRenderUiEnabled (bool);
    void saveProject (const juce::File&, std::function<void (bool)> onComplete = {});
    void saveRecoverySnapshot();
    void loadProject (const juce::File&, bool recovering = false);
    void applyLoadedProject (const juce::File&, ProjectFileData, const std::shared_ptr<TaskScope>&,
                             bool recovering);
    void advanceProjectLoadTask();
    void finishProjectLoadTask();
    void restoreNextProjectPlugin();
    void loadProjectAudio (const ProjectFileData&);
    void setProjectStatus (const juce::String&);
    void observeWaveformProgress (const std::shared_ptr<const AudioFileData>&);
    void refreshDeviceView();
    void applyMixers();
    void applyScale();
    void applyLength();
    void deletePianoRollLocator (int id = -1);
    void onSelectionChanged();
    void showDetail (bool devices);
    void cycleFocus();
    void updateComputerMidiKeyboard();
    void restorePluginHistoryState (const std::vector<PluginState>&,
                                    const std::vector<int>& trackIds);
    void restoreNextPluginHistoryState();
    void finishPluginHistoryRestore();
    void copyDevicesToClipboard (int trackId, const std::vector<int>& deviceIds);
    void pasteDevicesToTrack (int trackId);
    void pasteNextDevice();
    void finishDeviceCopy();
    void addKeyListenerRecursively (juce::Component&);
    void removeKeyListenerRecursively (juce::Component&);
    void updatePluginWindowNavigator();
    void scrollPluginWindowsTo (int offset);
    juce::Point<int> nextPluginWindowPosition() const;
    std::vector<juce::Rectangle<int>> pluginWindowBounds() const;
    void setComputerMidiKeyboardEnabled (bool);
    void showComputerMidiStatus (const juce::String&, const juce::String&, bool noteHeld);
    void hideComputerMidiStatus();
    void releaseComputerMidiNotes();
    void requestMidiLearn (int trackId, MidiMappingTarget);
    void clearMidiMapping (int trackId, MidiMappingTarget);
    void handlePluginParameterGesture (int trackId, int deviceId, int parameterIndex,
                                       bool gestureIsStarting);
    void samplePluginAutomation (int trackId, int deviceId, int parameterIndex);
    void finishPluginAutomationRecording (bool discard);
    void handleMidiMessageOnMessageThread (int channel, MidiMappingMessageType,
                                           int number, int value, bool noteOn);
    void applyMidiMapping (const MidiMapping&, int value, bool noteOn);
    void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage&) override;
    void audioDeviceIOCallbackWithContext (const float* const*, int, float* const*, int, int,
                                           const juce::AudioIODeviceCallbackContext&) override;
    void audioDeviceAboutToStart (juce::AudioIODevice*) override;
    void audioDeviceStopped() override;
    bool startRecording (bool loopWasEnabled);
    void finishRecording (bool discard = false);
    void captureRecordedMidiEvent (int pitch, int channel, int velocity, double beat, bool noteOn);
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    juce::String deviceSummary (int trackId) const;

    TaskRegistry taskRegistry;
    juce::ThreadPool projectFilePool { 1 };
    AudioEngine engine;
    PluginScanner scanner { engine.formats(), taskRegistry };
    ProjectModel project;
    RollModel model;

    ThemeBackground themeBackground;
    TransportBar transport { engine.graph() };
    TaskStatusBar taskStatusBar { taskRegistry };
    BrowserPanel browser { scanner };
    AudioFileBrowser audioBrowser { engine.audioFormats() };
    ArrangementView arrangement { project };
    PianoRollEditor editor { model };
    AudioClipEditor audioClipEditor;
    DeviceView deviceView { taskRegistry };

    // Clip panel.
    juce::TextButton clipTab { "Clip" }, deviceTab { "Devices" }, mixerTab { "Mixer" };
    juce::TextButton focusAudioTab { "Audio Files" }, focusFavoritesTab { "Favorites" },
                     focusPluginsTab { "Plugins" }, focusNativeTab { "MaXXXtudio" },
                     focusRestoreButton { "Restore layout" };
    juce::Label scaleCaption { {}, "Scale" }, lengthCaption { {}, "Size" }, gridCaption { {}, "Grid" };
    juce::ComboBox rootBox, modeBox, lengthBox;
    juce::TextButton scaleButton { "Scale" }, highlightButton { "Highlight (K)" }, foldButton { "Fold" }, foldScaleButton { "Scale Fold" },
                     drawButton { "Draw (B)" }, snapButton { "Snap" }, previewButton { "Preview" },
                     groovesButton { "Grooves..." };
    std::unique_ptr<juce::TooltipWindow> tooltipWindow;
    juce::Label gridLabel;
    std::vector<juce::Component*> clipControls;

    juce::TopLevelWindow* mainWindow = nullptr;
    std::map<int, std::unique_ptr<PluginWindow>> windows;
    struct PendingMidiLearn
    {
        int trackId = 0;
        MidiMappingTarget target = MidiMappingTarget::TrackVolume;
    };
    std::optional<PendingMidiLearn> pendingMidiLearn;
    std::map<std::pair<int, int>, int> lastMidiButtonValues;
    std::unique_ptr<PluginWindowNavigator> pluginWindowNavigator;
    std::shared_ptr<PluginHistoryRestore> pluginHistoryRestore;
    std::shared_ptr<PluginCopyOperation> pluginCopyOperation;
    std::vector<PluginState> copiedPluginStates;
    std::map<std::tuple<int, int, int, int>, int> padEffectWindowIds;
    std::map<int, std::tuple<int, int, int>> padEffectWindowOwners;
    std::map<std::string, std::shared_ptr<const AudioFileData>> audioAssets;
    std::unique_ptr<juce::FileChooser> projectFileChooser;
    std::unique_ptr<juce::FileChooser> audioExportChooser;
    std::unique_ptr<juce::FileChooser> midiExportChooser;
    std::unique_ptr<class OptionsWindow> optionsWindow;
    std::function<void (theme::ThemeColors::Variant)> onThemeVariantChanged;
    std::function<void (mx::MxTheme::PluginVariant)> onPluginThemeChanged;
    std::unique_ptr<GrooveBrowserWindow> grooveBrowserWindow;
    std::unique_ptr<ReferenceMasterWindow> referenceMasterWindow;
    juce::File currentProjectFile;
    double nextRecoverySaveTime = 0.0;
    double mouseInteractionFeedbackStartMs = 0.0;
    double mouseInteractionHoverStartMs = 0.0;
    juce::Point<int> mouseInteractionFeedbackPosition;
    juce::Point<int> mouseInteractionHoverPosition;
    juce::Component* mouseInteractionHoverTarget = nullptr;
    bool mouseInteractionHovering = false;
    bool mouseInteractionFeedbackActive = false;
    bool mouseInteractionFeedbackVisible = false;
    std::shared_ptr<TaskScope> projectLoadTask;
    std::vector<PluginState> pendingProjectPlugins;
    std::vector<std::pair<PluginState, int>> loadedProjectPlugins;
    size_t nextProjectPlugin = 0;
    int projectLoadToken = 0, projectGeneration = 0;
    int missingProjectPlugins = 0;
    bool waitingForProjectPluginScan = false, restoringProjectPlugins = false;
    std::shared_ptr<std::atomic<bool>> lifetimeToken { std::make_shared<std::atomic<bool>> (true) };
    std::unique_ptr<RecordingSession> recordingSession;
    std::vector<ActiveParameterGesture> activeParameterGestures;
    std::vector<PluginAutomationWriteState> pluginAutomationWriteStates;
    std::atomic<RecordingSession*> activeRecordingSession { nullptr };
    std::atomic<std::uint64_t> activeRecordingGeneration { 0 }, nextRecordingGeneration { 1 };
    std::atomic<int> recordingCallbacksInFlight { 0 };
    std::array<std::atomic<float>, 2> liveAudioInputPeaks {};
    bool audioFinalizationInProgress = false;
    bool automationRecordingActive = false, automationOnlyRecording = false;
    bool automationHistoryEditOwned = false;
    std::unique_ptr<ActionIndicator> actionIndicator;
    std::unique_ptr<ComputerMidiIndicator> computerMidiIndicator;
    std::unique_ptr<LocatorAutomationPanel> locatorAutomationPanel;
    std::unique_ptr<MixerView> mixerView;
    std::jthread taskSimulationThread;
    int nextPluginCascadeIndex = 0;
    int nextPadEffectWindowId = -1;
    int pluginWindowScrollOffset = 0, pluginWindowScrollRange = 0;
    bool pluginWindowZOrderUpdatePending = false;
    std::uintptr_t pluginNavigatorForegroundWindow = 0;
    int previewLoadToken = 0;
    std::shared_ptr<const AudioFileData> currentAudioPreview;
    bool audioPreviewPaused = false;
    int pendingAudioLoads = 0, pendingPreviewLoads = 0;
    bool scanningPlugins = false;
    bool projectFileOperationInProgress = false;
    bool recoverySaveInProgress = false;
    bool trackDuplicationInProgress = false;
    bool pluginHistoryRestoreInProgress = false;
    bool pluginCopyInProgress = false;
    bool audioRenderInProgress = false;
    size_t projectLoadWorkTotal = 0, projectLoadWorkDone = 0;
    juce::String scanMessage;

    bool showingDevices = false;
    bool showingMixer = false;
    bool followArrangement = false;
    bool createFadesOnClipEdges = false;
    bool boostWaveforms = false;
    bool audioClipEditorOpen = false;
    bool pianoRollVisible = true;
    bool pianoRollMaximized = false;
    bool browserFocusMode = false;
    int browserFocusTab = 0;
    bool suppressSongStartOnce = false;
    bool pendingArrangementSeek = false;
    bool transportPaused = false;
    double pendingArrangementSeekBeat = 0.0;
    double arrangementRatio = 0.42;
    int arrangementHeight = -1;
    double transportPosition = 0.0;
    double pausedPosition = 0.0;
    double displayedBpm = 120.0;
    juce::Rectangle<int> splitterRect;
    int rightTop = 0, rightHeight = 1;
    int splitterDragOffset = 0;
    bool draggingSplitter = false, draggingBrowserSplitter = false;
    bool hoveringSplitter = false, hoveringBrowserSplitter = false;
    std::uint64_t lastLo = 0, lastHi = 0;
    std::array<bool, 15> computerMidiKeyDown {}, computerMidiNoteActive {};
    std::array<int, 15> computerMidiKeyPitch {}, computerMidiTrackIds {};
    std::array<bool, 4> computerMidiControlKeyDown {};
    bool groovePreviewAudioActive = false;
    juce::String lastComputerMidiNote;
    bool computerMidiModeKeyDown = false, computerMidiKeyboardEnabled = false;
    bool remoteTransportSpaceKeyDown = false;
    int computerMidiOctaveOffset = 0, computerMidiVelocity = 100;
    int browserWidth = 300;
    juce::Rectangle<int> browserSplitterRect;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
