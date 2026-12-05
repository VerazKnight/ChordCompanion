// Unit tests for pitch classes and note names (pitch.hpp).

#include <gtest/gtest.h>

#include "theory/pitch.hpp"

namespace {

TEST(Pitch, PitchClassWrapsAnyNumber) {
    EXPECT_EQ(Pitch::pitchClass(60), 0);
    EXPECT_EQ(Pitch::pitchClass(61), 1);
    EXPECT_EQ(Pitch::pitchClass(-1), 11);
}

TEST(Pitch, EachSemitoneHasOneFixedName) {
    const char* expected[12] = {"C", "Db", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
    for (int pc = 0; pc < 12; ++pc) {
        EXPECT_EQ(Pitch::noteName(pc), expected[pc]);
        EXPECT_EQ(Pitch::noteName(pc + 48), expected[pc]);  // the octave does not matter
    }
}

TEST(Pitch, MidiNamesHaveOctaves) {
    EXPECT_EQ(Pitch::midiNoteName(60), "C4");
    EXPECT_EQ(Pitch::midiNoteName(61), "Db4");
    EXPECT_EQ(Pitch::midiNoteName(21), "A0");
    EXPECT_EQ(Pitch::midiNoteName(0), "C-1");
}

TEST(Pitch, KeyNamesUseTheSameNames) {
    EXPECT_EQ(Pitch::keyName(3), "Eb major");
    EXPECT_EQ(Pitch::keyName(6), "F# major");
}

}  // namespace
