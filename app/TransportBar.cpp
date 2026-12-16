#include "TransportBar.h"
#include <cmath>

namespace
{
juce::Colour toolbarActiveColour()
{
    return theme::accent();
}
}

void BpmValueLabel::mouseDown (const juce::MouseEvent& event)
{
    dragStartPosition = event.getScreenPosition();
    dragStartBpm = getText().getDoubleValue();
    dragging = false;
    juce::Label::mouseDown (event);
}

void BpmValueLabel::mouseDrag (const juce::MouseEvent& event)
{
    if (! dragging
        && std::abs (event.getScreenPosition().y - dragStartPosition.y) >= 3)
    {
        dragging = true;
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    }

    if (dragging)
    {
        constexpr double bpmPerPixel = 0.25;
        const double delta = static_cast<double> (dragStartPosition.y - event.getScreenPosition().y)
                           * bpmPerPixel;
        if (onVerticalDrag)
            onVerticalDrag (dragStartBpm + delta);
        return;
    }

    juce::Label::mouseDrag (event);
}

void BpmValueLabel::mouseUp (const juce::MouseEvent& event)
{
    dragging = false;
    setMouseCursor (juce::MouseCursor::NormalCursor);
    juce::Label::mouseUp (event);
}

void ToolbarVolumeSliderLookAndFeel::drawLinearSlider (
    juce::Graphics& graphics, int x, int y, int width, int height,
    float sliderPosition, float minSliderPosition, float maxSliderPosition,
    juce::Slider::SliderStyle style, juce::Slider& slider)
{
    juce::ignoreUnused (minSliderPosition, maxSliderPosition);
    if (style != juce::Slider::LinearHorizontal)
        return;

    const auto left = static_cast<float> (x) + 4.0f;
    const auto right = static_cast<float> (x + width) - 4.0f;
    const auto centreY = static_cast<float> (y) + static_cast<float> (height) * 0.5f;
    const auto track = juce::Rectangle<float> (left, centreY - 1.0f,
                                                std::max (0.0f, right - left), 2.0f);
    const auto enabled = slider.isEnabled();
    const auto colour = enabled ? theme::accent() : theme::textTertiary();
    graphics.setColour (colour.withAlpha (enabled ? 0.38f : 0.2f));
    graphics.fillRoundedRectangle (track, 1.0f);

    const auto active = track.withWidth (
        std::clamp (sliderPosition - left, 0.0f, track.getWidth()));
    graphics.setColour (colour);
    graphics.fillRoundedRectangle (active, 1.0f);

    constexpr float thumbSize = 9.0f;
    const auto thumb = juce::Rectangle<float> (
        sliderPosition - thumbSize * 0.5f, centreY - thumbSize * 0.5f,
        thumbSize, thumbSize);
    graphics.setColour (theme::control());
    graphics.fillEllipse (thumb);
    graphics.setColour (colour);
    graphics.drawEllipse (thumb, 1.5f);
}

TransportBar::TransportBar (SequencerGraph& g) : graph (g)
{
    addAndMakeVisible (playButton);
    addAndMakeVisible (stopButton);
    addAndMakeVisible (recordButton);
    addAndMakeVisible (countInSelector);
    addAndMakeVisible (startButton);
    addAndMakeVisible (endButton);
    addAndMakeVisible (projectButton);
    addAndMakeVisible (optionsButton);
    addAndMakeVisible (metronomeButton);
    addAndMakeVisible (metronomeVolumeSlider);
    for (auto* b : std::initializer_list<juce::Component*> {
             &playButton, &stopButton, &recordButton, &startButton, &endButton })
        b->setMouseClickGrabsKeyboardFocus (false);
    metronomeButton.setMouseClickGrabsKeyboardFocus (false);
    projectButton.setMouseClickGrabsKeyboardFocus (false);
    optionsButton.setMouseClickGrabsKeyboardFocus (false);
    projectButton.setTooltip ("Project: open, create, save, or export the session");
    projectButton.onClick = [this] { if (onProjectMenu) onProjectMenu(); };
    optionsButton.setTooltip ("Preferences: audio, plugins, interface, and other settings (Ctrl+,)");
    optionsButton.onClick = [this] { if (onOptionsMenu) onOptionsMenu(); };
    metronomeButton.setTooltip ("Metronome: toggle and adjust click volume");
    metronomeButton.setClickingTogglesState (true);
    metronomeButton.setToggleState (graph.isMetronomeEnabled(), juce::dontSendNotification);
    metronomeButton.onClick = [this] { graph.setMetronomeEnabled (metronomeButton.getToggleState()); };
    metronomeVolumeSlider.setName ("Metronome Volume");
    metronomeVolumeSlider.setTooltip ("Metronome Volume");
    metronomeVolumeSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    metronomeVolumeSlider.setLookAndFeel (&metronomeVolumeLookAndFeel);
    metronomeVolumeSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    metronomeVolumeSlider.setRange (0.0, 1.0, 0.01);
    metronomeVolumeSlider.setValue (graph.getMetronomeGain(), juce::dontSendNotification);
    metronomeVolumeSlider.setColour (juce::Slider::thumbColourId, toolbarActiveColour());
    metronomeVolumeSlider.setColour (juce::Slider::trackColourId, toolbarActiveColour());
    metronomeVolumeSlider.onValueChange = [this]
    {
        graph.setMetronomeGain (static_cast<float> (metronomeVolumeSlider.getValue()));
    };
    cpuTooltipArea.setTooltip ("Average CPU usage: project audio process");
    addAndMakeVisible (cpuTooltipArea);
    loopButton.setMouseClickGrabsKeyboardFocus (false);
    browserButton.setMouseClickGrabsKeyboardFocus (false);
    fileBrowserButton.setMouseClickGrabsKeyboardFocus (false);
    favoritesButton.setMouseClickGrabsKeyboardFocus (false);
    pianoRollButton.setMouseClickGrabsKeyboardFocus (false);
    computerKeyboardButton.setMouseClickGrabsKeyboardFocus (false);
    followButton.setMouseClickGrabsKeyboardFocus (false);
    startButton.setTooltip ("Return to the start of the timeline");
    startButton.onClick = [this] { if (onGoToStart) onGoToStart(); };
    endButton.setTooltip ("Go to the end of the timeline");
    endButton.onClick = [this] { if (onGoToEnd) onGoToEnd(); };
    addAndMakeVisible (loopButton);
    addAndMakeVisible (browserButton);
    addAndMakeVisible (fileBrowserButton);
    addAndMakeVisible (favoritesButton);
    addAndMakeVisible (pianoRollButton);
    addAndMakeVisible (computerKeyboardButton);
    addAndMakeVisible (followButton);
    addAndMakeVisible (bpmLabel);
    addAndMakeVisible (bpmCaption);
    addAndMakeVisible (positionLabel);

    playButton.onClick = [this] { togglePlay(); };
    stopButton.onClick = [this] { stop(); };
    recordButton.setClickingTogglesState (false);
    recordButton.setTooltip ("Record audio/MIDI input, or automation in Automation Mode");
    countInSelector.addItem ("Off", 1);
    countInSelector.addItem ("1 beat", 2);
    countInSelector.addItem ("2 beats", 3);
    countInSelector.addItem ("3 beats", 4);
    countInSelector.addItem ("4 beats", 5);
    countInSelector.addItem ("8 beats", 6);
    countInSelector.setSelectedId (5, juce::dontSendNotification);
    countInSelector.setTooltip ("Count-in before recording: choose 0, 1, 2, 3, 4, or 8 beats");
    countInSelector.setColour (juce::ComboBox::backgroundColourId, theme::control());
    countInSelector.setColour (juce::ComboBox::textColourId, theme::text());
    countInSelector.setColour (juce::ComboBox::outlineColourId,
                               theme::control().withAlpha (0.0f));
    countInSelector.onChange = [this]
    {
        const int selectedId = countInSelector.getSelectedId();
        countInBeats = selectedId == 1 ? 0 : selectedId == 6 ? 8 : selectedId - 1;
    };
    recordButton.onClick = [this]
    {
        if (recording)
        {
            if (onRecordStop)
                onRecordStop();
            setRecording (false);
            return;
        }

        if (countInActive)
        {
            const bool shouldRestorePosition = ! countInWasPlaying;
            const double startBeat = countInStartBeat;
            cancelCountIn();
            if (shouldRestorePosition)
            {
                graph.setPlaying (false);
                graph.seek (startBeat);
            }
            updateButtons();
            return;
        }

        const bool wasPlaying = graph.isPlaying();
        if (! wasPlaying && onBeforePlay)
            onBeforePlay();
        if (onRecordStart)
        {
            if (countInBeats > 0)
                beginCountIn (wasPlaying);
            else if (onRecordStart (graph.isLoop()))
            {
                setRecording (true);
                if (! wasPlaying)
                    graph.setPlaying (true);
                updateButtons();
            }
        }
    };
    loopButton.setTooltip ("Loop: toggle repeat for the marked region");

    loopButton.setClickingTogglesState (true);
    loopButton.setToggleState (graph.isLoop(), juce::dontSendNotification);
    loopButton.onClick = [this] { setLoopEnabled (loopButton.getToggleState()); };

    browserButton.setTooltip ("Focus browser and cycle layout modes (Tab; Ctrl+B alias)");
    browserButton.setClickingTogglesState (true);
    browserButton.setToggleState (false, juce::dontSendNotification);
    browserButton.onClick = [this]
    {
        if (onBrowserToggled)
            onBrowserToggled (browserButton.getToggleState());
    };

    fileBrowserButton.setTooltip ("Audio Files: search, preview, and drag samples");
    fileBrowserButton.setClickingTogglesState (true);
    fileBrowserButton.setToggleState (false, juce::dontSendNotification);
    fileBrowserButton.onClick = [this]
    {
        if (onFileBrowserToggled)
            onFileBrowserToggled (fileBrowserButton.getToggleState());
    };

    favoritesButton.setTooltip ("Favorites: color-coded collections of plugins and files");
    favoritesButton.setClickingTogglesState (true);
    favoritesButton.setToggleState (false, juce::dontSendNotification);
    favoritesButton.onClick = [this]
    {
        if (onFavoritesToggled)
            onFavoritesToggled (favoritesButton.getToggleState());
    };

    pianoRollButton.setTooltip ("Piano Roll and devices: show or hide the bottom panel (Ctrl+' or Ctrl+`)");
    pianoRollButton.setClickingTogglesState (true);
    pianoRollButton.setToggleState (true, juce::dontSendNotification);
    pianoRollButton.onClick = [this]
    {
        if (onPianoRollToggled)
            onPianoRollToggled (pianoRollButton.getToggleState());
    };

    computerKeyboardButton.setTooltip ("Computer MIDI Keyboard: play notes using the computer (M; Z/X change octave)");
    computerKeyboardButton.setClickingTogglesState (true);
    computerKeyboardButton.onClick = [this]
    {
        if (onComputerMidiKeyboardToggled)
            onComputerMidiKeyboardToggled (computerKeyboardButton.getToggleState());
    };

    followButton.setTooltip ("Follow Arrangement: keep the playhead in view (Ctrl+Shift+F)");
    followButton.setClickingTogglesState (true);
    followButton.setToggleState (false, juce::dontSendNotification);
    followButton.onClick = [this]
    {
        if (onFollowToggled)
            onFollowToggled (followButton.getToggleState());
    };

    bpmLabel.setEditable (false, true, false);
    bpmLabel.setJustificationType (juce::Justification::centred);
    bpmLabel.setColour (juce::Label::backgroundColourId, theme::ThemeColors::transparent);
    bpmLabel.setColour (juce::Label::outlineColourId, theme::control().withAlpha (0.0f));
    bpmLabel.setColour (juce::Label::textColourId, theme::text());
    bpmLabel.setFont (Fonts::mono (theme::toolbarBpmFontSize));
    bpmLabel.setTooltip ("Drag up or down to adjust BPM. Double-click to enter a value, then press Enter.");
    bpmLabel.onVerticalDrag = [this] (double bpm) { setBpm (bpm); };
    bpmLabel.onEditorShow = [this]
    {
        if (auto* editor = bpmLabel.getCurrentTextEditor())
        {
            editor->setSelectAllWhenFocused (true);
            editor->selectAll();
            juce::Component::SafePointer<juce::TextEditor> safeEditor (editor);
            juce::MessageManager::callAsync ([safeEditor]
            {
                if (safeEditor != nullptr)
                    safeEditor->selectAll();
            });
        }
    };
    bpmLabel.setText (juce::String (graph.getBpm(), 2), juce::dontSendNotification);
    bpmLabel.onTextChange = [this]
    {
        const double v = std::clamp (bpmLabel.getText().getDoubleValue(), 20.0, 999.0);
        setBpm (v);
    };

    bpmCaption.setColour (juce::Label::textColourId, theme::textDim());
    bpmCaption.setFont (Fonts::label (theme::toolbarBpmCaptionFontSize));

    positionLabel.setName ("Current Project Time");
    positionLabel.setTooltip ("Current position in project time (minutes:seconds)");
    positionLabel.setJustificationType (juce::Justification::centred);
    positionLabel.setColour (juce::Label::backgroundColourId, theme::ThemeColors::transparent);
    positionLabel.setColour (juce::Label::outlineColourId,
                             theme::control().withAlpha (0.0f));
    positionLabel.setColour (juce::Label::textColourId, theme::text());
    positionLabel.setFont (Fonts::mono (theme::toolbarClockFontSize));

    startTimerHz (30);
    timerCallback();
}

TransportBar::~TransportBar()
{
    stopTimer();
    metronomeVolumeSlider.setLookAndFeel (nullptr);
}

void TransportBar::togglePlay()
{
    if (countInActive)
        cancelCountIn();
    const bool wasPlaying = graph.isPlaying();
    if (wasPlaying)
    {
        if (recording)
        {
            if (onRecordStop)
                onRecordStop();
            setRecording (false);
        }
        if (onBeforePause)
            onBeforePause();
    }
    else if (onBeforePlay)
        onBeforePlay();

    graph.setPlaying (! wasPlaying);
    updateButtons();
}

void TransportBar::setLoopEnabled (bool on)
{
    graph.setLoop (on);
    loopButton.setToggleState (on, juce::dontSendNotification);
    if (onLoopToggled)
        onLoopToggled (on);
}

void TransportBar::stop()
{
    if (countInActive)
        cancelCountIn();
    if (recording)
    {
        if (onRecordStop)
            onRecordStop();
        setRecording (false);
    }
    if (onBeforeStop)
        onBeforeStop();
    graph.setPlaying (false);
    graph.rewind();
    updateButtons();
}

void TransportBar::setRecording (bool shouldRecord)
{
    recording = shouldRecord;
    updateRecordControls();
}

void TransportBar::cancelCountIn()
{
    if (! countInActive)
        return;

    countInActive = false;
    restoreCountInMetronome();
    if (countInLoopWasEnabled)
        setLoopEnabled (true);
    graph.setPlaying (countInWasPlaying);
    positionLabel.setColour (juce::Label::textColourId, theme::text());
    lastPosition = -1.0;
    updateRecordControls();
    updateButtons();
    resized();
}

void TransportBar::updateRecordControls()
{
    recordButton.setToggleState (recording || countInActive, juce::dontSendNotification);
    loopButton.setEnabled (! recording && ! countInActive);
    countInSelector.setEnabled (! recording && ! countInActive);
    metronomeButton.setEnabled (! countInActive);
    metronomeVolumeSlider.setEnabled (! countInActive);
    recordButton.setTooltip (recording ? "Stop recording"
        : countInActive ? "Cancel the recording count-in"
                        : "Record audio/MIDI input, or automation in Automation Mode");
}

void TransportBar::beginCountIn (bool wasPlaying)
{
    countInWasPlaying = wasPlaying;
    countInStartBeat = graph.positionBeats();
    if (! std::isfinite (countInStartBeat))
        countInStartBeat = 0.0;
    countInLoopWasEnabled = graph.isLoop();
    countInMetronomeWasEnabled = graph.isMetronomeEnabled();
    activeCountInBeats = countInBeats;
    countInRemainingBeats = activeCountInBeats;
    countInLastUpdateSeconds = juce::Time::getMillisecondCounterHiRes() * 0.001;
    displayedCountInBeat = 0;
    countInActive = true;

    if (countInLoopWasEnabled)
        setLoopEnabled (false);
    graph.setMetronomeEnabled (true);
    metronomeButton.setToggleState (true, juce::dontSendNotification);
    positionLabel.setColour (juce::Label::textColourId, theme::recording());
    updateRecordControls();
    updateCountInDisplay (countInRemainingBeats);
    graph.setPlaying (false);
    updateButtons();
    resized();
}

void TransportBar::restoreCountInMetronome()
{
    graph.setMetronomeEnabled (countInMetronomeWasEnabled);
    metronomeButton.setToggleState (countInMetronomeWasEnabled, juce::dontSendNotification);
}

void TransportBar::finishCountIn()
{
    const bool loopWasEnabled = countInLoopWasEnabled;
    const bool wasPlaying = countInWasPlaying;
    const double startBeat = countInStartBeat;
    countInActive = false;
    restoreCountInMetronome();
    positionLabel.setColour (juce::Label::textColourId, theme::text());
    updateRecordControls();

    if (onRecordStart && onRecordStart (loopWasEnabled))
    {
        setRecording (true);
        if (! graph.isPlaying())
            graph.setPlaying (true);
    }
    else
    {
        if (loopWasEnabled)
            setLoopEnabled (true);
        if (! wasPlaying)
            graph.seek (startBeat);
        graph.setPlaying (wasPlaying);
    }
    lastPosition = -1.0;
    updateButtons();
    resized();
}

void TransportBar::updateCountInDisplay (double remainingBeats)
{
    const int beat = juce::jlimit (1, activeCountInBeats,
        static_cast<int> (std::ceil (remainingBeats - 1.0e-9)));
    if (beat == displayedCountInBeat)
        return;

    displayedCountInBeat = beat;
    const auto text = "COUNT-IN " + juce::String (beat);
    positionLabel.setText (text, juce::dontSendNotification);
    recordButton.setTooltip ("Cancel count-in (" + juce::String (beat) + " beats remaining)");
}

void TransportBar::resumeFromPosition (double beats)
{
    if (countInActive)
        cancelCountIn();
    if (recording)
    {
        if (onRecordStop)
            onRecordStop();
        setRecording (false);
    }
    graph.seek (beats);
    graph.setPlaying (true);
    updateButtons();
}

void TransportBar::setBrowserVisible (bool visible)
{
    browserButton.setToggleState (visible, juce::dontSendNotification);
}

void TransportBar::setFileBrowserVisible (bool visible)
{
    fileBrowserButton.setToggleState (visible, juce::dontSendNotification);
}

void TransportBar::setFavoritesVisible (bool visible)
{
    favoritesButton.setToggleState (visible, juce::dontSendNotification);
}

void TransportBar::setPianoRollVisible (bool visible)
{
    pianoRollButton.setToggleState (visible, juce::dontSendNotification);
}

void TransportBar::setComputerMidiKeyboardEnabled (bool enabled)
{
    computerKeyboardButton.setToggleState (enabled, juce::dontSendNotification);
}

void TransportBar::setFollowEnabled (bool enabled)
{
    followButton.setToggleState (enabled, juce::dontSendNotification);
}

void TransportBar::setBpm (double bpm)
{
    const double previousBpm = graph.getBpm();
    graph.setBpm (std::clamp (bpm, 20.0, 999.0));
    bpmLabel.setText (juce::String (graph.getBpm(), 2), juce::dontSendNotification);
    if (std::abs (graph.getBpm() - previousBpm) > 1.0e-6 && onBpmChanged)
        onBpmChanged (graph.getBpm());
}

void TransportBar::setMetronomeState (bool enabled, float gain)
{
    graph.setMetronomeEnabled (enabled);
    graph.setMetronomeGain (gain);
    metronomeButton.setToggleState (enabled, juce::dontSendNotification);
    metronomeVolumeSlider.setValue (gain, juce::dontSendNotification);
}

void TransportBar::updateButtons()
{
    const bool playing = graph.isPlaying();
    playButton.setIcon (playing ? icons::IconId::Pause : icons::IconId::Play);
    playButton.setToggleState (playing, juce::dontSendNotification);
}

void TransportBar::timerCallback()
{
    updateButtons();
    displayedCpuAverage = graph.audioCpuAverage();
    repaint (cpuMeterBounds);

    const double pos = graph.positionBeats();
    const double bpm = graph.getBpm();
    if (countInActive)
    {
        const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
        const double elapsed = std::max (0.0, now - countInLastUpdateSeconds);
        countInLastUpdateSeconds = now;
        countInRemainingBeats -= elapsed * std::clamp (bpm, 20.0, 999.0) / 60.0;
        if (countInRemainingBeats <= 0.0)
            finishCountIn();
        else
            updateCountInDisplay (countInRemainingBeats);
    }

    const bool positionChanged = std::abs (pos - lastPosition) >= 1.0e-9;
    const bool tempoChanged = std::abs (bpm - lastBpm) >= 1.0e-9;
    if (! positionChanged && ! tempoChanged)
        return;
    lastPosition = pos;
    lastBpm = bpm;

    const double safeBpm = std::isfinite (bpm) && bpm > 0.0 ? bpm : 120.0;
    const double seconds = std::max (0.0, pos) * 60.0 / safeBpm;
    const auto totalCentiseconds = static_cast<juce::int64> (std::floor (seconds * 100.0 + 0.5));
    const auto minutes = totalCentiseconds / 6000;
    const auto displaySeconds = (totalCentiseconds / 100) % 60;
    const auto centiseconds = totalCentiseconds % 100;
    const auto timecode = juce::String (minutes).paddedLeft ('0', 2) + ":"
        + juce::String (displaySeconds).paddedLeft ('0', 2) + "."
        + juce::String (centiseconds).paddedLeft ('0', 2);
    if (! countInActive)
        positionLabel.setText (timecode, juce::dontSendNotification);

    if (positionChanged && onPosition)
        onPosition (pos);
}

void TransportBar::paint (juce::Graphics& g)
{
    theme::drawChromeSurface (g, getLocalBounds().toFloat(), theme::cardRadius, theme::panel());

    const auto drawBay = [&g] (int leftX, int rightX, int topY, int bottomY)
    {
        if (rightX <= leftX)
            return;
        const auto bay = juce::Rectangle<float> (
            static_cast<float> (leftX), static_cast<float> (topY),
            static_cast<float> (rightX - leftX), static_cast<float> (bottomY - topY));
        g.setColour (theme::panel().darker (0.14f));
        g.fillRoundedRectangle (bay, 6.0f);
        g.setColour (theme::ThemeColors::border_subtle.withAlpha (0.85f));
        g.drawRoundedRectangle (bay.reduced (0.5f), 6.0f, 1.0f);
    };

    const int bayTop = 3;
    const int bayBottom = getHeight() - 3;
    drawBay (startButton.getX() - 4, endButton.getRight() + 4, bayTop, bayBottom);
    drawBay (loopButton.getX() - 4, metronomeVolumeSlider.getRight() + 6, bayTop, bayBottom);
    drawBay (projectButton.getX() - 4, browserButton.getRight() + 4, bayTop, bayBottom);

    if (positionLabel.isVisible())
    {
        const auto clock = positionLabel.getBounds().toFloat().reduced (0.5f);
        g.setColour (theme::background().darker (0.20f));
        g.fillRoundedRectangle (clock, 5.0f);
        g.setColour (theme::border().withAlpha (0.85f));
        g.drawRoundedRectangle (clock, 5.0f, 1.0f);
        g.setColour (theme::text().withAlpha (0.05f));
        g.drawHorizontalLine (juce::roundToInt (clock.getY() + 1.0f),
                              clock.getX() + 4.0f, clock.getRight() - 4.0f);
    }

    if (! bpmDisplayBounds.isEmpty())
    {
        const auto display = bpmDisplayBounds.toFloat().reduced (0.5f);
        g.setColour (theme::background().darker (0.18f));
        g.fillRoundedRectangle (display, 5.0f);
        g.setColour (theme::border().withAlpha (0.85f));
        g.drawRoundedRectangle (display, 5.0f, 1.0f);
    }

    if (! cpuMeterBounds.isEmpty())
    {
        const auto meter = cpuMeterBounds.toFloat().reduced (1.0f);
        const auto bar = meter.withTrimmedLeft (5.0f).withTrimmedRight (5.0f)
                              .withY (meter.getBottom() - 8.0f).withHeight (4.5f);

        g.setColour (theme::background().darker (0.18f));
        g.fillRoundedRectangle (meter, 5.0f);
        g.setColour (theme::border().withAlpha (0.85f));
        g.drawRoundedRectangle (meter, 5.0f, 1.0f);
        icons::draw (g, icons::IconId::Cpu,
                     juce::Rectangle<float> (meter.getX() + 5.0f, meter.getY() + 4.0f,
                                             14.0f, 14.0f),
                     theme::textDim(), theme::accent(), false);
        g.setColour (theme::text());
        g.setFont (Fonts::mono (theme::toolbarCpuFontSize));
        const auto cpuText = juce::String (
            static_cast<int> (std::lround (displayedCpuAverage * 100.0))) + "%";
        g.drawText (cpuText,
                    meter.toNearestInt().withTrimmedLeft (18).withTrimmedBottom (8),
                    juce::Justification::centred, true);
        theme::drawMeter (g, bar, static_cast<float> (std::clamp (displayedCpuAverage, 0.0, 1.0)),
                          false, true);
    }
}

void TransportBar::resized()
{
    auto area = getLocalBounds().reduced (8, 4);
    const bool compact = getWidth() < 1120;
    const int displayY = (getHeight() - theme::toolbarDisplayHeight) / 2;
    bpmDisplayBounds = { area.getX(), displayY,
                         theme::toolbarBpmDisplayWidth, theme::toolbarDisplayHeight };
    area.removeFromLeft (theme::toolbarBpmDisplayWidth);
    bpmCaption.setBounds (bpmDisplayBounds.withTrimmedLeft (7).withTrimmedTop (2)
                              .withHeight (12));
    bpmLabel.setBounds (bpmDisplayBounds.withTrimmedLeft (3).withTrimmedRight (3)
                            .withTrimmedTop (11).withTrimmedBottom (2));
    area.removeFromLeft (12);
    startButton.setBounds (area.removeFromLeft (40));
    area.removeFromLeft (6);
    playButton.setBounds (area.removeFromLeft (40));
    area.removeFromLeft (6);
    recordButton.setBounds (area.removeFromLeft (40));
    area.removeFromLeft (4);
    countInSelector.setBounds ({ area.getX(), displayY,
                                 theme::toolbarCountInWidth, theme::toolbarDisplayHeight });
    area.removeFromLeft (theme::toolbarCountInWidth);
    area.removeFromLeft (4);
    stopButton.setBounds (area.removeFromLeft (40));
    area.removeFromLeft (4);
    endButton.setBounds (area.removeFromLeft (40));
    area.removeFromLeft (12);
    loopButton.setBounds (area.removeFromLeft (40));
    area.removeFromLeft (6);
    metronomeButton.setBounds (area.removeFromLeft (40));
    area.removeFromLeft (6);
    metronomeVolumeSlider.setBounds (
        area.removeFromLeft (theme::toolbarMetronomeSliderWidth).reduced (0, 8));
    area.removeFromLeft (12);
    const int spacing = compact ? 4 : 6;
    const int rightControlsWidth = 8 * 40 + 7 * spacing;
    const int availableWidth = std::max (0, area.getWidth() - rightControlsWidth);
    const int cpuWidth = availableWidth >= theme::toolbarCpuDisplayWidth + 270
        ? theme::toolbarCpuDisplayWidth : 0;
    if (cpuWidth >= 72)
    {
        cpuMeterBounds = { area.getX(), displayY, cpuWidth, theme::toolbarDisplayHeight };
        area.removeFromLeft (cpuWidth);
        cpuTooltipArea.setBounds (cpuMeterBounds);
        cpuTooltipArea.setVisible (true);
        area.removeFromLeft (12);
    }
    else
    {
        cpuMeterBounds = {};
        cpuTooltipArea.setBounds ({});
        cpuTooltipArea.setVisible (false);
    }
    const int clockAreaWidth = std::max (0, area.getWidth() - rightControlsWidth);
    constexpr int statusWidth = 128;
    constexpr int statusGap = 6;
    constexpr int minimumClockWidth = 84;
    constexpr int preferredClockWidth = 104;
    const int reservedStatusWidth = clockAreaWidth >= statusWidth + statusGap + minimumClockWidth
        ? statusWidth + statusGap : 0;
    const int availableClockWidth = clockAreaWidth - reservedStatusWidth;
    const int clockWidth = std::min (preferredClockWidth, availableClockWidth);
    midiStatusBounds = reservedStatusWidth > 0
        ? juce::Rectangle<int> (area.getX(), 4, statusWidth, getHeight() - 8)
        : juce::Rectangle<int>();
    const bool showClock = countInActive && clockWidth >= minimumClockWidth;
    positionLabel.setVisible (showClock);
    positionLabel.setBounds (showClock
        ? juce::Rectangle<int> (area.getX() + reservedStatusWidth
                                  + (availableClockWidth - clockWidth) / 2,
                                displayY, clockWidth, theme::toolbarDisplayHeight)
        : juce::Rectangle<int>());
    browserButton.setBounds (area.removeFromRight (40));
    area.removeFromRight (compact ? 4 : 6);
    fileBrowserButton.setBounds (area.removeFromRight (40));
    area.removeFromRight (compact ? 4 : 6);
    favoritesButton.setBounds (area.removeFromRight (40));
    area.removeFromRight (compact ? 4 : 6);
    pianoRollButton.setBounds (area.removeFromRight (40));
    area.removeFromRight (compact ? 4 : 6);
    computerKeyboardButton.setBounds (area.removeFromRight (40));
    area.removeFromRight (compact ? 4 : 6);
    followButton.setBounds (area.removeFromRight (40));
    area.removeFromRight (compact ? 4 : 6);
    optionsButton.setBounds (area.removeFromRight (40));
    area.removeFromRight (compact ? 4 : 6);
    projectButton.setBounds (area.removeFromRight (40));
}
