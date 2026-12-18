#include <catch2/catch_test_macros.hpp>
#include "PianoRollEditor.h"
#include <algorithm>
#include <vector>

TEST_CASE ("Piano Roll locators move independently and remain ordered")
{
    roll::Clip clip (8.0);
    const int first = clip.addPianoRollLocator (1.0);
    const int second = clip.addPianoRollLocator (3.0);

    REQUIRE (clip.movePianoRollLocator (first, 5.0));
    REQUIRE (clip.pianoRollLocators()[0].id == second);
    REQUIRE (clip.pianoRollLocators()[1].id == first);
    REQUIRE (clip.pianoRollLocators()[1].beat == 5.0);
    REQUIRE_FALSE (clip.movePianoRollLocator (first, 9.0));
    REQUIRE_FALSE (clip.movePianoRollLocator (-1, 2.0));
}
TEST_CASE ("Zero key mutes and restores selected Piano Roll notes")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    roll::Clip clip (4.0);
    const int noteId = clip.addNote ({ 60, 0.0, 1.0, 100 });

    RollModel model;
    model.setClip (&clip);
    model.selection.insert (noteId);
    NoteGrid grid (model);

    const juce::KeyPress topRowZero ('0', juce::ModifierKeys(), '0');
    REQUIRE (grid.keyPressed (topRowZero));
    REQUIRE (clip.find (noteId)->muted);
    REQUIRE (clip.notes().size() == 1);

    const juce::KeyPress numpadZero (juce::KeyPress::numberPad0, juce::ModifierKeys(), 0);
    REQUIRE (grid.keyPressed (numpadZero));
    REQUIRE_FALSE (clip.find (noteId)->muted);
    REQUIRE (clip.notes().size() == 1);
}

TEST_CASE ("Piano keys select notes by pitch and Ctrl+D duplicates the selection")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    roll::Clip clip (4.0);
    const int first = clip.addNote ({ 60, 0.0, 0.5, 100 });
    const int second = clip.addNote ({ 60, 1.0, 0.5, 100 });
    const int otherPitch = clip.addNote ({ 62, 2.0, 0.5, 100 });

    RollModel model;
    model.setClip (&clip);
    model.selectNotesAtPitch (60, false);
    REQUIRE (model.selection.size() == 2);
    REQUIRE (model.isSelected (first));
    REQUIRE (model.isSelected (second));
    REQUIRE_FALSE (model.isSelected (otherPitch));

    model.selectNotesAtPitch (62, true);
    REQUIRE (model.selection.size() == 3);

    NoteGrid grid (model);
    const juce::KeyPress duplicate ('D', juce::ModifierKeys::ctrlModifier, 'D');
    REQUIRE (grid.keyPressed (duplicate));
    REQUIRE (clip.notes().size() == 6);
}

TEST_CASE ("Piano Roll playback start and duplication preserve selected-note timing")
{
    roll::Clip clip (8.0);
    const int later = clip.addNote ({ 64, 2.0, 0.5, 100 });
    const int earlier = clip.addNote ({ 60, 1.0, 0.5, 100 });

    RollModel model;
    model.setClip (&clip);
    model.selection = { later, earlier };
    REQUIRE (model.firstSelectedNoteStartBeat() == 1.0);

    model.duplicateSelected();

    REQUIRE (model.selection.size() == 2);
    const auto findSelectedStart = [&] (int pitch)
    {
        for (const int id : model.selection)
            if (const auto* note = clip.find (id); note != nullptr && note->pitch == pitch)
                return note->startBeats;
        return -1.0;
    };
    CHECK (findSelectedStart (60) == 2.5);
    CHECK (findSelectedStart (64) == 3.5);
    CHECK (model.firstSelectedNoteStartBeat() == 2.5);
}

TEST_CASE ("Piano Roll duplication anchors selected notes to the selected time range")
{
    roll::Clip clip (8.0);
    const int first = clip.addNote ({ 60, 2.0, 0.25, 100 });
    const int second = clip.addNote ({ 64, 2.5, 0.25, 100 });

    RollModel model;
    model.setClip (&clip);
    model.selection = { first, second };
    model.setSelectionTimeRange (2.0, 3.0);
    REQUIRE (model.selectedTimeRange().has_value());
    CHECK (model.selectedTimeRange()->first == 2.0);
    CHECK (model.selectedTimeRange()->second == 3.0);

    model.duplicateSelected();

    REQUIRE (model.selection.size() == 2);
    const auto selectedStarts = [&]
    {
        std::vector<double> starts;
        for (const int id : model.selection)
            if (const auto* note = clip.find (id))
                starts.push_back (note->startBeats);
        std::sort (starts.begin(), starts.end());
        return starts;
    }();
    const std::vector<double> expectedStarts { 3.0, 3.5 };
    CHECK (selectedStarts == expectedStarts);
    CHECK (clip.find (first)->startBeats == 2.0);
    CHECK (clip.find (second)->startBeats == 2.5);
    CHECK (clip.notes().size() == 4);
    REQUIRE (model.selectedTimeRange().has_value());
    CHECK (model.selectedTimeRange()->first == 3.0);
    CHECK (model.selectedTimeRange()->second == 4.0);
}

TEST_CASE ("Scale Fold shows only pitches in the selected scale")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    roll::Clip clip (4.0);
    clip.addNote ({ 61, 0.0, 1.0, 100 });

    RollModel model;
    model.setClip (&clip);
    model.scale = roll::Scale (9, roll::Mode::NaturalMinor);
    model.scaleOn = false;
    model.foldScale = true;
    model.rebuildRows();

    REQUIRE (model.pitchToRow (57) >= 0);
    REQUIRE (model.pitchToRow (61) == -1);
    for (int pitch = 0; pitch < 128; ++pitch)
        CHECK ((model.pitchToRow (pitch) >= 0) == model.scale.contains (pitch));
}

TEST_CASE ("Shift arrow transposes every selected MIDI note by an octave")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    roll::Clip clip (4.0);
    clip.setNotes ({
        { 60, 0.0, 0.5, 100 },
        { 64, 1.0, 0.5, 100 },
        { 67, 2.0, 0.5, 100 }
    });

    RollModel model;
    model.setClip (&clip);
    model.selectAll();
    REQUIRE (model.selection.size() == 3);

    NoteGrid grid (model);
    const juce::KeyPress octaveUp (juce::KeyPress::upKey, juce::ModifierKeys::shiftModifier, 0);
    REQUIRE (grid.keyPressed (octaveUp));
    CHECK (clip.notes()[0].pitch == 72);
    CHECK (clip.notes()[1].pitch == 76);
    CHECK (clip.notes()[2].pitch == 79);

    const juce::KeyPress octaveDown (juce::KeyPress::downKey, juce::ModifierKeys::shiftModifier, 0);
    REQUIRE (grid.keyPressed (octaveDown));
    CHECK (clip.notes()[0].pitch == 60);
    CHECK (clip.notes()[1].pitch == 64);
    CHECK (clip.notes()[2].pitch == 67);
}

TEST_CASE ("PianoRollOverview clears hover state on mouse exit and preserves anchor during vertical zoom")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    roll::Clip clip (32.0);
    RollModel model;
    model.setClip (&clip);
    model.pixelsPerBeat = 25.0;

    SyncViewport viewport;
    juce::Component viewed;
    viewed.setSize (800, 200);
    viewport.setViewedComponent (&viewed, false);
    viewport.setSize (800, 200);

    PianoRollOverview overview (model, viewport);
    overview.setSize (800, 22);
    overview.onZoomAt = [&] (double requested, double anchorBeat, int anchorScreenX)
    {
        model.pixelsPerBeat = std::clamp (requested, 25.0, 320.0);
        viewed.setSize (static_cast<int> (std::ceil (clip.length() * model.pixelsPerBeat)), 200);
        const int viewX = std::max (0, static_cast<int> (std::lround (
            anchorBeat * model.pixelsPerBeat - anchorScreenX)));
        viewport.setViewPosition (viewX, 0);
    };

    const auto makeMouseEvent = [&] (juce::Point<float> pos)
    {
        return juce::MouseEvent (
            juce::Desktop::getInstance().getMainMouseSource(),
            pos, juce::ModifierKeys::leftButtonModifier,
            0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
            &overview, &overview, juce::Time::getCurrentTime(),
            pos, juce::Time::getCurrentTime(), 1, false);
    };

    REQUIRE_FALSE (overview.isHovered());
    overview.mouseEnter (makeMouseEvent ({ 560.0f, 11.0f }));
    CHECK (overview.isHovered());
    overview.mouseExit (makeMouseEvent ({ -10.0f, 11.0f }));
    CHECK_FALSE (overview.isHovered());

    // Vertical zoom drag at x=560 (beat 22.4) should keep beat 22.4 anchored near x=560.
    overview.mouseDown (makeMouseEvent ({ 560.0f, 8.0f }));
    overview.mouseDrag (makeMouseEvent ({ 560.0f, 108.0f }));
    overview.mouseUp (makeMouseEvent ({ 560.0f, 108.0f }));

    CHECK (model.pixelsPerBeat > 50.0);
    const double visibleBeatAtAnchor = (viewport.getViewPositionX() + 560.0) / model.pixelsPerBeat;
    CHECK (std::abs (visibleBeatAtAnchor - 22.4) < 0.5);
}

TEST_CASE ("VelocityLane Ctrl+drag draws a linear ramp and Shift+drag adjusts finely")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    roll::Clip clip (8.0);
    const int n0 = clip.addNote ({ 60, 0.0, 0.5, 64 });
    const int n1 = clip.addNote ({ 62, 1.0, 0.5, 64 });
    const int n2 = clip.addNote ({ 64, 2.0, 0.5, 64 });

    RollModel model;
    model.setClip (&clip);
    model.pixelsPerBeat = 100.0;

    VelocityLane lane (model);
    lane.setSize (800, 100);

    const auto makeMouseEvent = [&] (juce::Point<float> pos,
                                     juce::Point<float> downPos,
                                     int modifiers)
    {
        return juce::MouseEvent (
            juce::Desktop::getInstance().getMainMouseSource(),
            pos, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | modifiers),
            0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
            &lane, &lane, juce::Time::getCurrentTime(),
            downPos, juce::Time::getCurrentTime(), 1, false);
    };

    // Ctrl+drag linear ramp from beat 0.0 (top) to beat 2.0 (bottom).
    const juce::Point<float> rampStart (0.0f, 3.0f);
    const juce::Point<float> rampEnd (200.0f, 97.0f);
    lane.mouseDown (makeMouseEvent (rampStart, rampStart, juce::ModifierKeys::ctrlModifier));
    lane.mouseDrag (makeMouseEvent (rampEnd, rampStart, juce::ModifierKeys::ctrlModifier));
    lane.mouseUp (makeMouseEvent (rampEnd, rampStart, juce::ModifierKeys::ctrlModifier));

    CHECK (clip.find (n0)->velocity == 127);
    CHECK (clip.find (n1)->velocity > clip.find (n2)->velocity);
    CHECK (clip.find (n1)->velocity < clip.find (n0)->velocity);
    CHECK (clip.find (n2)->velocity == 1);

    // Shift+drag on n1 should adjust finely without jumping directly to cursor Y.
    const int beforeShift = clip.find (n1)->velocity;
    const juce::Point<float> shiftDown (100.0f, 80.0f);
    const juce::Point<float> shiftDrag (100.0f, 70.0f);
    lane.mouseDown (makeMouseEvent (shiftDown, shiftDown, juce::ModifierKeys::shiftModifier));
    CHECK (clip.find (n1)->velocity == beforeShift);
    lane.mouseDrag (makeMouseEvent (shiftDrag, shiftDown, juce::ModifierKeys::shiftModifier));
    lane.mouseUp (makeMouseEvent (shiftDrag, shiftDown, juce::ModifierKeys::shiftModifier));
    CHECK (clip.find (n1)->velocity > beforeShift);
    CHECK (clip.find (n1)->velocity < beforeShift + 10);
}

TEST_CASE ("RulerBar Shift+click and drag scrub playback directly")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    roll::Clip clip (16.0);
    RollModel model;
    model.setClip (&clip);
    model.pixelsPerBeat = 50.0;

    RulerBar ruler (model);
    ruler.setSize (800, 24);
    double lastSeek = -1.0;
    int dragCallbacks = 0;
    ruler.onSeek = [&] (double beat) { lastSeek = beat; };
    ruler.onDrag = [&] (float, float) { ++dragCallbacks; };

    const auto makeMouseEvent = [&] (juce::Point<float> pos,
                                     juce::Point<float> downPos,
                                     int modifiers)
    {
        return juce::MouseEvent (
            juce::Desktop::getInstance().getMainMouseSource(),
            pos, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | modifiers),
            0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
            &ruler, &ruler, juce::Time::getCurrentTime(),
            downPos, juce::Time::getCurrentTime(), 1, false);
    };

    const juce::Point<float> down (100.0f, 12.0f);
    const juce::Point<float> drag (250.0f, 12.0f);
    ruler.mouseDown (makeMouseEvent (down, down, juce::ModifierKeys::shiftModifier));
    CHECK (lastSeek == 2.0);
    ruler.mouseDrag (makeMouseEvent (drag, down, juce::ModifierKeys::shiftModifier));
    CHECK (lastSeek == 5.0);
    CHECK (dragCallbacks == 0);
    ruler.mouseUp (makeMouseEvent (drag, down, juce::ModifierKeys::shiftModifier));
}

TEST_CASE ("Piano Roll arrow-key nudging preserves overlapping notes and respects Scale Fold")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    roll::Clip clip (8.0);
    const int lower = clip.addNote ({ 60, 0.0, 1.0, 100 }); // C3
    const int upper = clip.addNote ({ 62, 0.0, 1.0, 100 }); // D3

    RollModel model;
    model.setClip (&clip);
    model.selection = { lower };
    NoteGrid grid (model);

    // Move C3 up twice (passing over D3 at pitch 62 to land on D#3 = 63). D3 must remain intact.
    const juce::KeyPress upKey (juce::KeyPress::upKey, juce::ModifierKeys(), 0);
    REQUIRE (grid.keyPressed (upKey));
    REQUIRE (grid.keyPressed (upKey));
    REQUIRE (grid.keyPressed (upKey));
    REQUIRE (clip.find (lower) != nullptr);
    REQUIRE (clip.find (upper) != nullptr);
    CHECK (clip.find (lower)->pitch == 63);
    CHECK (clip.find (upper)->pitch == 62);
    CHECK (clip.notes().size() == 2);

    // With Scale Fold (C Major), stepping up from D3 (62) lands on E3 (64), keeping it visible.
    model.scale = roll::Scale (0, roll::Mode::Major);
    model.foldScale = true;
    model.rebuildRows();
    model.selection = { upper };
    REQUIRE (grid.keyPressed (upKey));
    CHECK (clip.find (upper)->pitch == 64);
    CHECK (model.pitchToRow (64) >= 0);
}

TEST_CASE ("Piano Roll duplicate ignores partial selectionTimeRange narrower than selected notes")
{
    roll::Clip clip (24.0);
    clip.addNote ({ 66, 4.0, 4.0, 100 });
    const int second = clip.addNote ({ 68, 8.0, 4.0, 100 });
    const int firstId = clip.notes().front().id;

    RollModel model;
    model.setClip (&clip);
    model.selection = { firstId, second };
    // Simulate a marquee range smaller than the selected notes [4..12].
    model.setSelectionTimeRange (5.5, 10.5);
    model.duplicateSelected();

    REQUIRE (clip.notes().size() == 4);
    std::vector<double> copiedStarts;
    for (int id : model.selection)
        if (const auto* n = clip.find (id))
            copiedStarts.push_back (n->startBeats);
    std::sort (copiedStarts.begin(), copiedStarts.end());
    REQUIRE (copiedStarts == std::vector<double> { 12.0, 16.0 });
}
