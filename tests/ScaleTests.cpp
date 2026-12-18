#include <catch2/catch_test_macros.hpp>
#include "Scale.h"

using namespace roll;

TEST_CASE("C major contains only white keys")
{
    Scale cMajor(0, Mode::Major);
    for (int pc : { 0, 2, 4, 5, 7, 9, 11 }) REQUIRE(cMajor.contains(60 + pc));
    for (int pc : { 1, 3, 6, 8, 10 })       REQUIRE_FALSE(cMajor.contains(60 + pc));
}

TEST_CASE("Works in any octave")
{
    Scale s(0, Mode::Major);
    REQUIRE(s.contains(0));
    REQUIRE(s.contains(127));        // G
    REQUIRE_FALSE(s.contains(126));  // F#
}

TEST_CASE("A natural minor has the same notes as C major")
{
    Scale aMinor(9, Mode::NaturalMinor);
    Scale cMajor(0, Mode::Major);
    for (int n = 0; n < 128; ++n)
        REQUIRE(aMinor.contains(n) == cMajor.contains(n));
}

TEST_CASE("Tonic outside 0..11 is normalized")
{
    REQUIRE(Scale(-3, Mode::Major).root() == 9);
    REQUIRE(Scale(14, Mode::Major).root() == 2);
}

TEST_CASE("Scale snaps out-of-scale MIDI notes and computes nearest semitone offset")
{
    Scale cMinor(0, Mode::NaturalMinor); // C, D, D#, F, G, G#, A#
    REQUIRE(cMinor.contains(60));
    REQUIRE(cMinor.snapMidiNote(60) == 60);
    REQUIRE(cMinor.nearestSemitoneOffset(60) == 0);

    // E4 (64) is outside C minor; nearest scale tones are Eb (63) and F (65) at +/-1 st.
    REQUIRE_FALSE(cMinor.contains(64));
    const int snappedE = cMinor.snapMidiNote(64);
    REQUIRE(cMinor.contains(snappedE));
    REQUIRE(std::abs(snappedE - 64) == 1);
    REQUIRE(std::abs(cMinor.nearestSemitoneOffset(64)) == 1);

    // F#4 (66) is outside C minor; nearest scale tones are F (65) and G (67) at +/-1 st.
    const int snappedFs = cMinor.snapMidiNote(66);
    REQUIRE(cMinor.contains(snappedFs));
    REQUIRE(std::abs(snappedFs - 66) == 1);

    // Bounds check at 0 and 127.
    REQUIRE(cMinor.snapMidiNote(-5) == 0);
    REQUIRE(cMinor.contains(cMinor.snapMidiNote(127)));
}
