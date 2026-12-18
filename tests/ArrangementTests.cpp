#include <catch2/catch_test_macros.hpp>
#include "Arrangement.h"
#include "Recording.h"
#include <cmath>

using namespace roll;

TEST_CASE("Automation envelopes interpolate validated breakpoint values")
{
    AutomationEnvelope envelope;
    envelope.target.type = AutomationParameterType::Pan;
    envelope.target.currentValue = 0.0;
    envelope.points = { { 1.0, -1.0 }, { 3.0, 1.0 } };

    REQUIRE(isValidAutomationEnvelope (envelope));
    REQUIRE(automationValueAt (envelope, 0.0, 0.25) == -1.0);
    REQUIRE(automationValueAt (envelope, 2.0, 0.25) == 0.0);
    REQUIRE(automationValueAt (envelope, 4.0, 0.25) == 1.0);

    envelope.points[1].beat = 1.0;
    REQUIRE(isValidAutomationEnvelope (envelope));
    REQUIRE(automationValueAt (envelope, 0.5, 0.25) == -1.0);
    REQUIRE(automationValueAt (envelope, 1.0, 0.25) == 1.0);

    envelope.points.push_back ({ 1.0, 0.5 });
    REQUIRE_FALSE(isValidAutomationEnvelope (envelope));
    envelope.points.pop_back();
    envelope.points[1] = { 0.5, 1.0 };
    REQUIRE_FALSE(isValidAutomationEnvelope (envelope));
    envelope.points[1] = { 3.0, 1.1 };
    REQUIRE_FALSE(isValidAutomationEnvelope (envelope));

    AutomationEnvelope deviceOn;
    deviceOn.target.type = AutomationParameterType::DeviceOn;
    deviceOn.target.pluginIdentifier = "MaXXXtudio.EqMaster";
    deviceOn.target.deviceIndex = 0;
    deviceOn.target.currentValue = 1.0;
    deviceOn.points = { { 0.0, 1.0 }, { 2.0, 0.0 } };
    REQUIRE(isValidAutomationEnvelope (deviceOn));
    CHECK(automationValueAt (deviceOn, 1.5, 1.0) == 1.0);
    CHECK(automationValueAt (deviceOn, 2.0, 1.0) == 0.0);

    AutomationTarget firstEffect;
    firstEffect.type = AutomationParameterType::PluginParameter;
    firstEffect.pluginIdentifier = "vendor.effect";
    firstEffect.parameterId = "cutoff";
    firstEffect.deviceIndex = 0;
    auto secondEffect = firstEffect;
    secondEffect.deviceIndex = 1;
    REQUIRE_FALSE (firstEffect == secondEffect);
    secondEffect.parameterId = "resonance";
    REQUIRE_FALSE (firstEffect == secondEffect);

    auto legacyEffect = secondEffect;
    legacyEffect.deviceIndex = -1;
    REQUIRE (legacyEffect == secondEffect);
}

TEST_CASE("Adaptive arrangement grid keeps snap spacing usable while zooming")
{
    REQUIRE(adaptiveGridBeat (24.0) == 0.5);
    REQUIRE(adaptiveGridBeat (96.0) == 0.125);
    REQUIRE(adaptiveGridBeat (4.0) == 4.0);
    REQUIRE(adaptiveGridBeat (0.0) == 0.25);
    REQUIRE(adaptiveGridBeat (24.0, 0.0) == 0.25);
}

TEST_CASE("Clips cannot overlap on the same track")
{
    Track t;
    auto* a = t.addClip(0.0, 4.0);
    REQUIRE(t.isFree(4.0, 4.0));              // touching is allowed
    REQUIRE_FALSE(t.isFree(3.0, 2.0));
    REQUIRE(t.isFree(0.0, 4.0, a->id));       // ignores itself
}

TEST_CASE("flatten converts clip notes to absolute time")
{
    Track t;
    auto* c = t.addClip(8.0, 4.0);             // Starts at beat 8.
    c->clip.addNote({ 60, 1.0, 1.0, 100 });
    auto flat = flatten(t);
    REQUIRE(flat.size() == 1);
    REQUIRE(flat[0].startBeats == 9.0);
}

TEST_CASE("flatten trims notes that extend past the clip and discards out-of-range notes")
{
    Track t;
    auto* c = t.addClip(0.0, 4.0);
    c->clip.addNote({ 60, 3.5, 2.0, 100 });    // Extends past the clip: trimmed to 0.5.
    c->clip.addNote({ 62, 5.0, 1.0, 100 });    // Entirely outside.
    auto flat = flatten(t);
    REQUIRE(flat.size() == 1);
    REQUIRE(flat[0].lengthBeats == 0.5);
}

TEST_CASE("Grooves transform playback without changing the MIDI clip")
{
    Track track;
    auto* clip = track.addClip (8.0, 4.0);
    clip->clip.addNote ({ 60, 0.25, 0.25, 100 });
    clip->clip.addNote ({ 62, 0.5, 0.25, 80 });

    GrooveTemplate groove;
    groove.name = "swing";
    groove.gridBeats = 0.25;
    groove.timingOffsets = { 0.0, 0.05, 0.0, 0.05 };
    clip->clip.setGroove (groove);

    const auto flat = flatten (track);
    REQUIRE (flat.size() == 2);
    REQUIRE (std::abs (flat[0].startBeats - 8.3) < 1.0e-8);
    REQUIRE (flat[1].startBeats == 8.5);
    REQUIRE (clip->clip.notes()[0].startBeats == 0.25);
    REQUIRE (clip->clip.notes()[0].velocity == 100);
}

TEST_CASE("Disabled clips do not play and stay disabled when copied or split")
{
    Track midi;
    auto* midiClip = midi.addClip (0.0, 4.0);
    midiClip->enabled = false;
    midiClip->clip.addNote ({ 60, 0.0, 1.0, 100 });
    GrooveTemplate groove;
    groove.name = "swing";
    groove.timingOffsets = { 0.0, 0.01 };
    midiClip->clip.setGroove (groove);
    REQUIRE(flatten (midi).empty());
    auto* midiCopy = midi.copyClip (*midiClip, 4.0);
    REQUIRE(midiCopy != nullptr);
    REQUIRE_FALSE (midiCopy->enabled);
    REQUIRE (midiCopy->clip.groove().has_value());
    const int rightMidiId = midi.splitClip (midiClip->id, 2.0);
    REQUIRE(rightMidiId > 0);
    REQUIRE_FALSE (midi.find (rightMidiId)->enabled);
    REQUIRE (midi.find (rightMidiId)->clip.groove().has_value());

    Track audio;
    audio.type = TrackType::Audio;
    auto* audioClip = audio.addAudioClip (0.0, 4.0, "C:/audio/one.wav", "one.wav");
    audioClip->enabled = false;
    auto* audioCopy = audio.copyAudioClip (*audioClip, 4.0);
    REQUIRE(audioCopy != nullptr);
    REQUIRE_FALSE (audioCopy->enabled);
    const int rightAudioId = audio.splitAudioClip (audioClip->id, 2.0);
    REQUIRE(rightAudioId > 0);
    REQUIRE_FALSE (audio.findAudioClip (rightAudioId)->enabled);
}

TEST_CASE("Moving a clip between tracks preserves its notes")
{
    Track a, b;
    auto* c = a.addClip(0.0, 4.0);
    c->clip.addNote({ 60, 0.0, 1.0, 100 });
    int id = c->id;
    auto taken = a.take(id);
    REQUIRE(a.clips.empty());
    b.put(std::move(taken));
    REQUIRE(b.clips.size() == 1);
    REQUIRE(b.clips[0]->clip.notes().size() == 1);
}

TEST_CASE("Copying a MIDI clip preserves its notes and leaves the original unchanged")
{
    Track track;
    auto* original = track.addClip (0.0, 4.0);
    original->name = "riff";
    original->clip.addNote ({ 60, 1.0, 2.0, 90 });

    auto* copy = track.copyClip (*original, 4.0);
    REQUIRE(copy != nullptr);
    REQUIRE(copy->start == 4.0);
    REQUIRE(copy->name == "riff");
    REQUIRE(copy->clip.notes().size() == 1);
    REQUIRE(copy->clip.notes()[0].pitch == 60);
    REQUIRE(original->start == 0.0);
    REQUIRE(track.copyClip (*original, 2.0) == nullptr);
}

TEST_CASE("Splitting a MIDI clip preserves notes and splits notes crossing the cut")
{
    Track track;
    auto* original = track.addClip (4.0, 8.0);
    original->name = "frase";
    original->clip.addNote ({ 60, 0.0, 2.0, 90 });
    original->clip.addNote ({ 62, 3.0, 4.0, 80 });
    original->clip.addNote ({ 64, 6.0, 1.0, 70 });

    const int rightId = track.splitClip (original->id, 8.0);
    REQUIRE(rightId > 0);
    REQUIRE(original->start == 4.0);
    REQUIRE(original->end() == 8.0);
    REQUIRE(original->clip.notes().size() == 2);
    REQUIRE(original->clip.notes()[1].lengthBeats == 1.0);

    const auto* right = track.find (rightId);
    REQUIRE(right != nullptr);
    REQUIRE(right->name == "frase");
    REQUIRE(right->start == 8.0);
    REQUIRE(right->end() == 12.0);
    REQUIRE(right->clip.notes().size() == 2);
    REQUIRE(right->clip.notes()[0].startBeats == 0.0);
    REQUIRE(right->clip.notes()[0].lengthBeats == 3.0);
    REQUIRE(right->clip.notes()[1].startBeats == 2.0);
}

TEST_CASE("Audio clips preserve file, waveform, and overlap boundaries")
{
    Track track;
    track.type = TrackType::Audio;
    auto* a = track.addAudioClip (2.0, 3.0, "C:/audio/kick.wav", "kick.wav",
                                  { { -0.2f, 0.2f }, { -0.8f, 0.8f } }, 1.5, 120.0);

    REQUIRE(a->end() == 5.0);
    REQUIRE(a->durationSeconds == 1.5);
    REQUIRE(a->sourceBpm == 120.0);
    REQUIRE(a->filePath == "C:/audio/kick.wav");
    REQUIRE(a->waveform.size() == 2);
    REQUIRE(a->waveform[1].minimum == -0.8f);
    REQUIRE(a->waveform[1].maximum == 0.8f);
    REQUIRE(track.isAudioFree (5.0, 2.0));
    REQUIRE_FALSE(track.isAudioFree (4.0, 2.0));
    REQUIRE(track.isAudioFree (2.0, 3.0, a->id));
}

TEST_CASE("Fade curves are smooth and allow profile adjustment")
{
    REQUIRE(audioFadeCurveValue (0.0, 0.0) == 0.0);
    REQUIRE(audioFadeCurveValue (1.0, 0.0) == 1.0);
    REQUIRE(audioFadeCurveValue (0.5, 0.0) == 0.5);
    REQUIRE(audioFadeCurveValue (0.25, 1.0) > audioFadeCurveValue (0.25, 0.0));
    REQUIRE(audioFadeCurveValue (0.25, -1.0) < audioFadeCurveValue (0.25, 0.0));
}

TEST_CASE("Splitting an audio clip preserves its source and separates waveform and offset")
{
    Track track;
    track.type = TrackType::Audio;
    auto* original = track.addAudioClip (2.0, 8.0, "C:/audio/loop.wav", "loop.wav",
                                         { { -0.1f, 0.1f }, { -0.2f, 0.2f }, { -0.3f, 0.3f }, { -0.4f, 0.4f },
                                           { -0.5f, 0.5f }, { -0.6f, 0.6f }, { -0.7f, 0.7f }, { -0.8f, 0.8f } },
                                         4.0, 120.0);
    original->sourceOffsetSeconds = 1.5;
    original->fadeInBeats = 1.0;
    original->fadeOutBeats = 1.0;
    original->fadeInCurve = 0.4;
    original->fadeOutCurve = -0.3;

    const int rightId = track.splitAudioClip (original->id, 6.0);
    REQUIRE(rightId > 0);
    REQUIRE(original->start == 2.0);
    REQUIRE(original->lengthBeats == 4.0);
    REQUIRE(original->durationSeconds == 2.0);
    REQUIRE(original->waveform.size() == 4);
    REQUIRE(original->waveform.back().maximum == 0.4f);

    const auto* right = track.findAudioClip (rightId);
    REQUIRE(right != nullptr);
    REQUIRE(right->start == 6.0);
    REQUIRE(right->lengthBeats == 4.0);
    REQUIRE(right->durationSeconds == 2.0);
    REQUIRE(right->sourceOffsetSeconds == 3.5);
    REQUIRE(right->waveform.size() == 4);
    REQUIRE(right->waveform.front().minimum == -0.5f);
    REQUIRE(right->filePath == original->filePath);
    REQUIRE(original->fadeInBeats == 1.0);
    REQUIRE(original->fadeOutBeats == 0.0);
    REQUIRE(original->fadeInCurve == 0.4);
    REQUIRE(right->fadeInBeats == 0.0);
    REQUIRE(right->fadeOutBeats == 1.0);
    REQUIRE(right->fadeOutCurve == -0.3);
}

TEST_CASE("Copying an audio clip preserves offset and fades")
{
    Track track;
    track.type = TrackType::Audio;
    auto* original = track.addAudioClip (0.0, 4.0, "C:/audio/loop.wav", "loop.wav",
                                         { { -0.2f, 0.2f }, { -0.8f, 0.8f } }, 2.0, 120.0);
    original->sourceOffsetSeconds = 0.5;
    original->fadeInBeats = 0.75;
    original->fadeOutBeats = 1.25;
    original->fadeInCurve = 0.3;
    original->fadeOutCurve = -0.2;

    auto* copy = track.copyAudioClip (*original, 4.0);
    REQUIRE(copy != nullptr);
    REQUIRE(copy->start == 4.0);
    REQUIRE(copy->sourceOffsetSeconds == 0.5);
    REQUIRE(copy->fadeInBeats == 0.75);
    REQUIRE(copy->fadeOutBeats == 1.25);
    REQUIRE(copy->fadeInCurve == 0.3);
    REQUIRE(copy->fadeOutCurve == -0.2);
    REQUIRE(copy->waveform == original->waveform);
    REQUIRE(original->start == 0.0);
    REQUIRE(track.copyAudioClip (*original, 2.0) == nullptr);
}

TEST_CASE("Splitting clips outside their bounds does not change the track")
{
    Track midi;
    auto* midiClip = midi.addClip (4.0, 4.0);
    REQUIRE(midi.splitClip (midiClip->id, 4.0) == -1);
    REQUIRE(midi.splitClip (midiClip->id, 8.0) == -1);
    REQUIRE(midi.clips.size() == 1);

    Track audio;
    audio.type = TrackType::Audio;
    auto* audioClip = audio.addAudioClip (4.0, 4.0, "C:/audio/one.wav", "one.wav");
    REQUIRE(audio.splitAudioClip (audioClip->id, 4.0) == -1);
    REQUIRE(audio.splitAudioClip (audioClip->id, 8.0) == -1);
    REQUIRE(audio.audioClips.size() == 1);
}

TEST_CASE("Moving an audio clip preserves its metadata")
{
    Track source, destination;
    auto* clip = source.addAudioClip (1.0, 4.0, "C:/audio/voice.wav", "voice.wav",
                                      { { -0.4f, 0.4f }, { -0.7f, 0.7f } }, 2.0, 120.0);
    auto moved = source.takeAudioClip (clip->id);

    REQUIRE(source.audioClips.empty());
    destination.putAudioClip (std::move (moved));
    REQUIRE(destination.audioClips.size() == 1);
    REQUIRE(destination.audioClips.front()->filePath == "C:/audio/voice.wav");
    REQUIRE(destination.audioClips.front()->waveform.size() == 2);
    REQUIRE(destination.audioClips.front()->durationSeconds == 2.0);
    REQUIRE(destination.audioClips.front()->sourceBpm == 120.0);
}

TEST_CASE("The default track output routes to Master and can be changed to ExtOut")
{
    Track track;
    REQUIRE(track.outputRouting == TrackOutputRouting::Master);

    track.outputRouting = TrackOutputRouting::ExtOut;
    REQUIRE(track.outputRouting == TrackOutputRouting::ExtOut);

    track.outputRouting = TrackOutputRouting::SendsOnly;
    REQUIRE(track.outputRouting == TrackOutputRouting::SendsOnly);
}

TEST_CASE("Tracks start at unity gain")
{
    Track track;
    REQUIRE(track.volume == 1.0);
    REQUIRE(std::abs(gainToDecibels(static_cast<float>(track.volume))) < 0.001f);
}

TEST_CASE("Linear and decibel conversion handles unity gain and negative infinity")
{
    // Ganho unitario 1.0 = 0.0 dB
    REQUIRE(std::abs(gainToDecibels(1.0f) - 0.0f) < 0.001f);
    REQUIRE(std::abs(decibelsToGain(0.0f) - 1.0f) < 0.001f);

    // +6.0 dB ~ 1.995
    REQUIRE(std::abs(decibelsToGain(6.0f) - 1.99526f) < 0.005f);
    REQUIRE(std::abs(gainToDecibels(1.99526f) - 6.0f) < 0.01f);

    // -6.0 dB ~ 0.501
    REQUIRE(std::abs(decibelsToGain(-6.0f) - 0.50118f) < 0.005f);
    REQUIRE(std::abs(gainToDecibels(0.50118f) - (-6.0f)) < 0.01f);

    // Silencio / -inf dB
    REQUIRE(gainToDecibels(0.0f) == -60.0f);
    REQUIRE(decibelsToGain(-60.0f) == 0.0f);
}

TEST_CASE("Copying a track preserves clips and subsequent IDs")
{
    Track original;
    original.id = 7;
    original.type = TrackType::Audio;
    auto* audio = original.addAudioClip (1.0, 2.0, "C:/audio/a.wav", "a.wav", { { -0.5f, 0.5f } });
    audio->sourceOffsetSeconds = 0.25;

    Track snapshot (original);
    REQUIRE(snapshot.id == 7);
    REQUIRE(snapshot.audioClips.size() == 1);
    REQUIRE(snapshot.audioClips.front()->id == audio->id);
    REQUIRE(snapshot.audioClips.front()->sourceOffsetSeconds == 0.25);
    REQUIRE(snapshot.addAudioClip (4.0, 1.0, "C:/audio/b.wav", "b.wav")->id == audio->id + 1);
}

TEST_CASE("Adaptive grid separates straight and triplet subdivisions")
{
    for (double ppb : { 2.0, 6.0, 14.0, 24.0, 48.0, 100.0, 220.0 })
    {
        const double straight = adaptiveGridBeat (ppb);
        REQUIRE(straight >= 0.0625 - 1.0e-9);
        const bool isBinarySubdivision =
            std::abs (straight - 4.0) < 1.0e-9 ||
            std::abs (straight - 1.0) < 1.0e-9 ||
            std::abs (straight - 0.5) < 1.0e-9 ||
            std::abs (straight - 0.25) < 1.0e-9 ||
            std::abs (straight - 0.125) < 1.0e-9 ||
            std::abs (straight - 0.0625) < 1.0e-9;
        REQUIRE(isBinarySubdivision);
    }

    const double tripletGrid = adaptiveGridBeat (48.0, 12.0, true);
    const bool isTripletSubdivision =
        std::abs (tripletGrid - 2.0 / 3.0) < 1.0e-6 ||
        std::abs (tripletGrid - 1.0 / 3.0) < 1.0e-6 ||
        std::abs (tripletGrid - 1.0 / 6.0) < 1.0e-6 ||
        std::abs (tripletGrid - 1.0 / 12.0) < 1.0e-6;
    REQUIRE(isTripletSubdivision);
}

TEST_CASE("Recorded MIDI notes wrap cleanly across loop boundaries when loop overdub is enabled")
{
    const std::vector<RecordedMidiEvent> events {
        { 36, 1, 100, 1.0, true },
        { 36, 1, 0, 1.5, false },
        { 38, 1, 110, 3.75, true },
        { 38, 1, 0, 0.25, false },
        { 42, 1, 90, 5.25, true },
        { 42, 1, 0, 5.75, false }
    };

    const auto notes = makeRecordedNotes (events, 0.0, 4.0, true);
    REQUIRE(notes.size() == 3);
    REQUIRE(notes[0].pitch == 36);
    REQUIRE(std::abs (notes[0].startBeats - 1.0) < 1.0e-6);
    REQUIRE(std::abs (notes[0].lengthBeats - 0.5) < 1.0e-6);
    REQUIRE(notes[1].pitch == 42);
    REQUIRE(std::abs (notes[1].startBeats - 1.25) < 1.0e-6);
    REQUIRE(std::abs (notes[1].lengthBeats - 0.5) < 1.0e-6);
    REQUIRE(notes[2].pitch == 38);
    REQUIRE(std::abs (notes[2].startBeats - 3.75) < 1.0e-6);
    REQUIRE(std::abs (notes[2].lengthBeats - 0.25) < 1.0e-6);
}

TEST_CASE("Audio placement time slicing preserves offset, stretched duration, waveform, fades, and warp markers")
{
    AudioPlacement clip;
    clip.id = 1;
    clip.start = 4.0;
    clip.lengthBeats = 8.0;
    clip.durationSeconds = 6.0; // e.g. stretched / unwarped vs 120 BPM
    clip.sourceBpm = 120.0;
    clip.sourceOffsetSeconds = 1.0;
    clip.fadeInBeats = 1.0;
    clip.fadeOutBeats = 1.0;
    clip.waveform = {
        { -0.1f, 0.1f }, { -0.2f, 0.2f }, { -0.3f, 0.3f }, { -0.4f, 0.4f },
        { -0.5f, 0.5f }, { -0.6f, 0.6f }, { -0.7f, 0.7f }, { -0.8f, 0.8f }
    };

    const auto middleSlice = sliceAudioPlacement (clip, 6.0, 10.0);
    REQUIRE(std::abs (middleSlice.start - 0.0) < 1.0e-9);
    REQUIRE(std::abs (middleSlice.lengthBeats - 4.0) < 1.0e-9);
    REQUIRE(std::abs (middleSlice.durationSeconds - 3.0) < 1.0e-9);
    REQUIRE(std::abs (middleSlice.sourceOffsetSeconds - 2.5) < 1.0e-9);
    REQUIRE(middleSlice.fadeInBeats == 0.0);
    REQUIRE(middleSlice.fadeOutBeats == 0.0);
    REQUIRE(middleSlice.waveform.size() == 4);
    REQUIRE(middleSlice.waveform.front().maximum == 0.3f);

    // Warped slice re-anchors markers to [0, length]
    clip.warpEnabled = true;
    clip.warpMarkers = { { 1.0, 0.0 }, { 3.5, 4.0 }, { 7.0, 8.0 } };
    const auto warpedSlice = sliceAudioPlacement (clip, 6.0, 10.0);
    REQUIRE(std::abs (warpedSlice.lengthBeats - 4.0) < 1.0e-9);
    REQUIRE(std::abs (warpedSlice.sourceOffsetSeconds - 2.25) < 1.0e-9);
    REQUIRE(std::abs (warpedSlice.durationSeconds - 3.0) < 1.0e-9);
    REQUIRE(warpedSlice.warpMarkers.size() == 3);
    REQUIRE(std::abs (warpedSlice.warpMarkers[0].beat - 0.0) < 1.0e-9);
    REQUIRE(std::abs (warpedSlice.warpMarkers[1].beat - 2.0) < 1.0e-9);
    REQUIRE(std::abs (warpedSlice.warpMarkers[2].beat - 4.0) < 1.0e-9);
}
