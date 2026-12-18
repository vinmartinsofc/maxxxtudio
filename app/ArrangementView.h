#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Icons.h"
#include "IconActionButton.h"
#include "ProjectModel.h"
#include "Theme.h"
#include <functional>
#include <memory>
#include <utility>
#include <vector>

struct AudioFileData;

// Arrangement view: track headers, loop ruler, and clips on the timeline.
class ArrangementView : public juce::Component, private juce::ChangeListener, private juce::Timer
{
public:
    struct AutomationParameterChoice
    {
        roll::AutomationTarget target;
        juce::String label;
    };

    struct LiveMixerValues
    {
        float gain = 1.0f;
        float pan = 0.0f;
        bool muted = false;
    };

    struct LiveInputValues
    {
        float left = 0.0f, right = 0.0f;
        bool active = false;
    };

    enum class RecordingIndicatorState { None, CountIn, Audio, Midi };

    struct LiveMidiRecordingPreview
    {
        bool active = false;
        int trackId = -1;
        double startBeat = 0.0;
        double currentBeat = 0.0;
        double endBeat = 0.0;
        std::vector<roll::Note> notes;
    };

    explicit ArrangementView (ProjectModel&);
    ~ArrangementView() override;

    std::function<void (double beats)>  onSeek;
    std::function<float (int trackId)>  meterProvider;
    std::function<std::pair<float, float> (int trackId)> trackStereoPeakProvider;
    std::function<std::pair<float, float> (int trackId)> trackStereoRmsProvider;
    std::function<LiveInputValues (int trackId)> liveInputProvider;
    std::function<RecordingIndicatorState (int trackId)> recordingIndicatorProvider;
    std::function<LiveMidiRecordingPreview()> liveMidiRecordingProvider;
    std::function<bool()> playbackStateProvider;
    std::function<bool()> computerMidiKeyboardEnabledProvider;
    std::function<void()> onMasterPeakReset;
    std::function<void (int trackId)> onTrackPeakReset;
    std::function<std::pair<float, float>()> masterStereoPeakProvider;
    std::function<juce::String (int)>   deviceSummary;
    std::function<bool (const juce::String& pluginIdentifier, int trackId)> canAcceptPluginDrop;
    std::function<void (const juce::String& pluginIdentifier, int trackId, double beats)> onPluginDropped;
    std::function<bool (int sourceTrackId, int sourceDeviceId, int targetTrackId, bool copy)>
        canAcceptDeviceDrop;
    std::function<void (int sourceTrackId, int sourceDeviceId, int targetTrackId, bool copy)>
        onDeviceDropped;
    std::function<bool (const juce::File&, int trackId)> canAcceptAudioDrop;
    std::function<void (const juce::File&, int trackId, double beats)> onAudioDropped;
    std::function<bool (const juce::File&, juce::Point<int> screenPosition)> onAudioDropIntercept;
    std::function<bool (const juce::String&, juce::Point<int> screenPosition)> onPluginDropIntercept;
    std::function<bool (const juce::File&, juce::Point<int> screenPosition, bool active)>
        onAudioDropHover;
    std::function<bool (const juce::String&, juce::Point<int> screenPosition, bool active)>
        onPluginDropHover;
    std::function<void (const juce::File&, int trackId, double beats)> onMidiDropped;
    std::function<void (int trackId, int clipId)> onMidiClipExportRequested;
    std::function<void (const juce::File&)> onLocateAudioFileRequested;
    std::function<void (int trackId, int clipId)> onAudioClipDoubleClicked;
    std::function<void (int trackId)> onTrackDuplicateRequested;
    std::function<void (int trackId)> onFreezeTrackRequested;
    std::function<void (int trackId)> onUnfreezeTrackRequested;
    std::function<void (int trackId)> onFlattenTrackRequested;
    std::function<LiveMixerValues (int trackId)> liveMixerProvider;
    std::function<void (int trackId, MidiMappingTarget)> onMidiLearnRequested;
    std::function<void (int trackId, MidiMappingTarget)> onMidiMappingClearRequested;
    std::function<std::vector<AutomationParameterChoice> (int trackId)> automationParametersProvider;
    std::function<juce::String (int trackId, const roll::AutomationTarget&, double normalizedValue)>
        automationParameterValueTextProvider;
    std::function<void (double startBeat, double endBeat, int firstTrack, int lastTrack)> onConsolidateRequested;
    std::function<void()> onGridChanged;
    std::function<void()> onAutomationModeChanged;
    std::function<void (bool)> onLoopToggleRequested;
    std::function<void (double beats)> onLocatorLaunchRequested;
    std::function<void (double beats)> onArrangementSeekRequested;
    std::function<void (double beats)> onInsertMarkerChanged;
    std::function<void (const juce::String&, icons::Icon, bool active, int holdMilliseconds)> onInteractionChanged;

    void setPlayhead (double beats);
    void clearInsertMarker();
    double getPlayhead() const noexcept { return playhead; }
    double activeEditBeat() const noexcept { return hasInsertMarker ? insertMarkerBeat : playhead; }
    void scrollToBeat (double beats);
    void setBpm (double beatsPerMinute);
    void setLoopEnabled (bool on);
    void setGridBeat (double beats);
    bool getTimeSelectionStart (double& startBeat) const;
    bool getTimeSelectionRange (double& startBeat, double& endBeat) const;
    bool hasSelectionToDuplicate() const;
    bool getAutomationMode() const noexcept { return automationMode; }
    void duplicateSelection();
    void refresh();                       // recria os cabecalhos
    bool areTrackHeadersVisible() const noexcept { return trackHeadersVisible; }
    void setTopControlsHeight (int height);
    void refreshWaveformAppearance();
    void refreshMidiMappingInfo();
    void grabFocus();
    void toggleAutomationMode();
    void toggleAutomationModeFromKey();
    void selectPluginAutomationParameter (int trackId, const roll::AutomationTarget&);
    void recordTouchedPluginParameter (int trackId, const roll::AutomationTarget&);
    void selectSendAutomationParameter (int sourceTrackId, int targetReturnId, double value);
    void selectAudioClipAutomationParameter (
        int trackId, int clipId, roll::AutomationParameterType type, double value);
    void zoom (double factor);
    double gridBeats() const
    {
        if (gridBeat <= 0.0)
            return 0.0;
        return (! adaptiveGridEnabled && tripletGridEnabled) ? gridBeat * (2.0 / 3.0) : gridBeat;
    }
    bool isAdaptiveGridEnabled() const noexcept { return adaptiveGridEnabled; }
    bool isTripletGridEnabled() const noexcept { return tripletGridEnabled; }
    double snapBeat (double beat) const;
    void setAdaptiveGrid (bool enabled);
    void toggleTripletGrid();
    void setAudioDataProvider (
        std::function<std::shared_ptr<const AudioFileData> (const std::string&)> provider);
    void navigateLocator (bool forward);
    void addLocatorAtPlayhead();
    void deleteSelectedLocator();
    static juce::Colour colourFor (int trackId);
    static juce::Colour colourFor (const roll::Track&);
    static juce::String displayNameFor (const roll::Track&);
    IconActionButton& locatorPreviousControl() noexcept { return locatorPreviousButton; }
    IconActionButton& locatorSetControl() noexcept { return locatorSetButton; }
    IconActionButton& locatorNextControl() noexcept { return locatorNextButton; }
    juce::TextButton& locatorDeleteControl() noexcept { return locatorDeleteButton; }
    IconActionButton& locatorOverflowControl() noexcept { return locatorOverflowButton; }
    juce::TextButton& automationTargetControl() noexcept { return automationTargetButton; }
    juce::TextButton& automationModeControl() noexcept { return automationModeButton; }
    juce::Label& automationStatusControl() noexcept { return automationStatusLabel; }

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int headerWidth = 264, collapsedHeaderWidth = 32, overviewHeight = 20,
                         rulerHeight = 36, timeRulerHeight = 24, trackHeight = 108,
                         masterArrangementHeight = trackHeight,
                         collapsedTrackHeight = 24;

private:
    class Lanes;
    class Ruler;
    class TimeRuler;
    class Overview;
    class Header;
    class MasterHeader;
    friend class Lanes;
    friend class Ruler;
    friend class TimeRuler;
    friend class Overview;
    friend class Header;
    friend class MasterHeader;

    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void syncPositions();
    void updateSizes (bool sync = true);
    void updateLocatorControls();
    void showLocatorAutomationMenu();
    void zoomAt (double factor, double anchorBeat, int anchorScreenX);
    void zoomToTimeSelection (double startBeat, double endBeat);
    void zoomToProject();
    void undoZoom();
    void updateAdaptiveGrid();
    void setAutomationMode (bool enabled);
    void selectMixerAutomationParameter (int trackId, roll::AutomationParameterType);
    void updateAutomationStatus();
    void showAutomationTargetMenu();
    void updateAutomationTargetButton();
    void toggleTrackHeaders();
    int trackPaneWidth() const noexcept
    {
        return trackHeadersVisible ? headerWidth : collapsedHeaderWidth;
    }
    void selectTrackFromHeader (int trackId, juce::ModifierKeys modifiers);
    int rowTop (int row) const;
    int rowHeight (int row) const;
    int masterRowHeight() const noexcept;
    int rowAt (int y) const;
    int rowInsertionIndexAt (int y) const;
    void toggleTrackCollapsed (int trackId);
    ProjectModel& project;
    double pixelsPerBeat = 22.0;          // Pixels per beat.
    double playhead = 0.0;
    bool hasInsertMarker = false;
    double insertMarkerBeat = 0.0;
    double bpm = 120.0;
    bool loopEnabled = true;
    double gridBeat = 0.25;
    double lastGridBeat = 0.25;
    bool adaptiveGridEnabled = false;
    bool tripletGridEnabled = false;
    bool followPlayback = false;
    juce::Point<int> lastViewportPosition;
    juce::Point<int> followRequestedPosition;
    bool followScrollPending = false;
    bool zoomedToTimeSelection = false;
    struct ZoomSnapshot { double pixelsPerBeat = 0.0; int x = 0, y = 0; };
    std::vector<ZoomSnapshot> zoomHistory;
    bool restoringZoom = false;
    std::function<std::shared_ptr<const AudioFileData> (const std::string&)> audioDataProvider;

    std::unique_ptr<Lanes> lanes;
    std::unique_ptr<Ruler> ruler;
    std::unique_ptr<TimeRuler> timeRuler;
    std::unique_ptr<Overview> overview;
    std::vector<std::unique_ptr<Header>> headers;
    std::unique_ptr<MasterHeader> masterHeader;
    juce::Viewport viewport;
    juce::Component headerHolder, rulerHolder, timeRulerHolder;
    juce::Label timeReadout;
    IconActionButton headerToggleButton { icons::IconId::ChevronLeft, "Hide track headers" };
    IconActionButton addTrackButton { icons::IconId::Plus, "Add MIDI track", "MIDI", 12.0f },
                     addAudioTrackButton { icons::IconId::Plus, "Add audio track", "Audio", 12.0f },
                     addReturnTrackButton { icons::IconId::Plus, "Add return track", "Return", 12.0f };
    IconActionButton locatorPreviousButton { icons::IconId::ChevronLeft, "Previous locator", {}, 16.0f },
                     locatorSetButton { icons::IconId::Plus, "Add locator", {}, 16.0f },
                     locatorNextButton { icons::IconId::ChevronRight, "Next locator", {}, 16.0f },
                     locatorOverflowButton { icons::IconId::ChevronDown, "More locator actions" };
    juce::TextButton locatorDeleteButton { "Del" };
    juce::TextButton automationModeButton { "A" }, automationTargetButton { "Volume" };
    juce::Label automationStatusLabel;
    roll::AutomationTarget automationTarget;
    bool automationMode = false;
    bool automationModeKeyDown = false;
    bool trackHeadersVisible = true;
    int topControlsHeight = 0;
    int automationTargetTrackId = -1, lastSelectedTrackId = -1;
    std::vector<std::pair<int, roll::AutomationTarget>> recentlyTouchedPluginParameters;
    int trackReorderSourceId = -1;
    int trackReorderDropIndex = -1;
    int trackReorderGroupTargetId = -1;
    int trackSelectionAnchorId = -1;
};
