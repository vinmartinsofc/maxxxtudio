#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "AudioEngine.h"
#include "Icons.h"
#include "Theme.h"
#include "ToolbarIconButton.h"
#include <functional>

class ToolbarVolumeSliderLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPosition, float minSliderPosition, float maxSliderPosition,
                           juce::Slider::SliderStyle, juce::Slider&) override;
};

class BpmValueLabel final : public juce::Label
{
public:
    std::function<void (double)> onVerticalDrag;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    juce::Point<int> dragStartPosition;
    double dragStartBpm = 120.0;
    bool dragging = false;
};

// Transport bar: play/pause, stop, loop, BPM, and position (bar.beat.sixteenth).
class TransportBar : public juce::Component, private juce::Timer
{
public:
    explicit TransportBar (SequencerGraph&);
    ~TransportBar() override;

    void togglePlay();
    void stop();
    void setRecording (bool);
    void cancelCountIn();
    void resumeFromPosition (double beats);
    void setLoopEnabled (bool);
    bool isCountInActive() const noexcept { return countInActive; }
    std::function<void (bool)> onLoopToggled;
    std::function<void (bool)> onBrowserToggled;
    std::function<void (bool)> onFileBrowserToggled;
    std::function<void (bool)> onFavoritesToggled;
    std::function<void (bool)> onPianoRollToggled;
    std::function<void (bool)> onComputerMidiKeyboardToggled;
    std::function<void (bool)> onFollowToggled;
    std::function<void (double beats)> onPosition;   // Called about 30 times per second with the playhead.
    std::function<void()> onGoToStart, onGoToEnd;
    std::function<void (double bpm)> onBpmChanged;
    std::function<void()> onBeforePlay;
    std::function<void()> onBeforePause, onBeforeStop;
    std::function<bool (bool loopWasEnabled)> onRecordStart;
    std::function<void()> onRecordStop;
    void setBrowserVisible (bool);
    void setFileBrowserVisible (bool);
    void setFavoritesVisible (bool);
    void setPianoRollVisible (bool);
    void setComputerMidiKeyboardEnabled (bool);
    void setFollowEnabled (bool);
    juce::Rectangle<int> computerMidiIndicatorBounds() const noexcept { return midiStatusBounds; }
    void setBpm (double);
    void setMetronomeState (bool enabled, float gain);

    void paint (juce::Graphics&) override;
    void resized() override;
    std::function<void()> onProjectMenu;
    std::function<void()> onOptionsMenu;

private:
    class CpuTooltipButton final : public juce::TextButton
    {
    public:
        CpuTooltipButton () : juce::TextButton ("") {}
        void paintButton (juce::Graphics&, bool, bool) override {}
    };

    void timerCallback() override;
    void updateButtons();
    void updateRecordControls();
    void beginCountIn (bool wasPlaying);
    void finishCountIn();
    void restoreCountInMetronome();
    void updateCountInDisplay (double remainingBeats);

    SequencerGraph& graph;
    ToolbarIconButton playButton { icons::IconId::Play, "Play" };
    ToolbarIconButton stopButton { icons::IconId::Stop, "Stop" };
    ToolbarIconButton recordButton { icons::IconId::Record, "Record" };
    juce::ComboBox countInSelector;
    ToolbarIconButton startButton { icons::IconId::Rewind, "Go to Start" };
    ToolbarIconButton endButton { icons::IconId::Forward, "Go to End" };
    ToolbarIconButton projectButton { icons::IconId::ProjectMenu, "Project" };
    ToolbarIconButton optionsButton { icons::IconId::Settings, "Options" };
    ToolbarIconButton metronomeButton { icons::IconId::Metronome, "Metronome" };
    ToolbarVolumeSliderLookAndFeel metronomeVolumeLookAndFeel;
    juce::Slider metronomeVolumeSlider;
    ToolbarIconButton loopButton { icons::IconId::Loop, "Loop" };
    ToolbarIconButton browserButton { icons::IconId::VstPlugins, "VST Plugins" };
    ToolbarIconButton fileBrowserButton { icons::IconId::FileBrowser, "Audio" };
    ToolbarIconButton favoritesButton { icons::IconId::Favorites, "Favorites" };
    ToolbarIconButton pianoRollButton { icons::IconId::PianoRoll, "Piano Roll" },
                      computerKeyboardButton { icons::IconId::MidiKeyboard, "Computer MIDI Keyboard" };
    ToolbarIconButton followButton { icons::IconId::Follow, "Follow Arrangement" };
    BpmValueLabel bpmLabel;
    juce::Label positionLabel, bpmCaption { {}, "BPM" };
    juce::Rectangle<int> bpmDisplayBounds;
    juce::Rectangle<int> cpuMeterBounds;
    juce::Rectangle<int> midiStatusBounds;
    CpuTooltipButton cpuTooltipArea;
    double displayedCpuAverage = 0.0;
    double lastPosition = -1.0, lastBpm = -1.0;
    bool recording = false, countInActive = false;
    bool countInWasPlaying = false, countInLoopWasEnabled = false;
    bool countInMetronomeWasEnabled = false;
    double countInStartBeat = 0.0, countInRemainingBeats = 0.0;
    double countInLastUpdateSeconds = 0.0;
    int countInBeats = 4, activeCountInBeats = 0, displayedCountInBeat = 0;
};
