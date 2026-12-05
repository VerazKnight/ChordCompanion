// Unit tests for ChordLogic (chordLogic.hpp / chordLogic.cpp).
//
// How to read these tests:
//  - Each TEST(ChordLogic, Name) { ... } is one independent test. GoogleTest runs
//    them all and reports which passed or failed.
//  - EXPECT_EQ(actual, expected) checks that two values are equal. If not, the test
//    is marked failed but keeps running, so you see every problem at once.
//  - ASSERT_EQ is the same but stops the test immediately. We use it before indexing
//    into a vector, so a wrong size gives a clear failure instead of a crash.
//  - Keys are MIDI note numbers, the same numbers PianoKeyboard::getPressedKeys()
//    returns. Handy ones: 60 = middle C (C4), 64 = E4, 67 = G4, 72 = C5.
//    Pitch classes are 0-11 with C = 0, so E = 4 and G = 7.
//    That is why a C major triad (C, E, G) is the semitone pattern 0, 4, 7.

#include <gtest/gtest.h>

#include "theory/chordLogic.hpp"
#include "testSupport.hpp"

#include <unordered_set>

namespace {

// Shorthand so tests read as "Keys{60, 64, 67}" instead of the full type name.
using Keys = std::unordered_set<int>;
using Status = ChordAnalysis::Status;

// ChordLogic is built from the chord types in chords.db. Tests use the
// built-in ones (major, minor, diminished, augmented) from an in-memory copy.
ChordLogic makeLogic() {
    return ChordLogic(builtinChords());
}

// ---------------------------------------------------------------------------
// Edge cases: nothing, or one note, held.
// ---------------------------------------------------------------------------

TEST(ChordLogic, NoKeysHeldIsEmpty) {
    const ChordLogic logic = makeLogic();

    // With no keys down there is nothing to analyze: status Empty, empty label.
    EXPECT_EQ(logic.analyze(Keys{}).status, Status::Empty);
    EXPECT_EQ(logic.identifyChord(Keys{}), "");
}

TEST(ChordLogic, SingleNoteIgnoresOctave) {
    const ChordLogic logic = makeLogic();

    // One key is not a chord, but the app still shows its note name.
    EXPECT_EQ(logic.analyze(Keys{60}).status, Status::SingleNote);
    EXPECT_EQ(logic.identifyChord(Keys{60}), "C");

    // 48 (C3) and 60 (C4) are the same note an octave apart. Detection works on
    // pitch classes, so this is still a single note rather than a two-note interval.
    EXPECT_EQ(logic.analyze(Keys{48, 60}).status, Status::SingleNote);
}

// ---------------------------------------------------------------------------
// The major triad (0, 4, 7).
// ---------------------------------------------------------------------------

TEST(ChordLogic, MajorTriadIsRecognizedOnAnyRootAndOctave) {
    const ChordLogic logic = makeLogic();

    // C4, E4, G4 -> C major.
    EXPECT_EQ(logic.identifyChord(Keys{60, 64, 67}), "C");

    // Same shape starting on D (D4, F#4, A4) -> D major. The chord table stores the
    // shape once and it is matched against every possible root.
    EXPECT_EQ(logic.identifyChord(Keys{62, 66, 69}), "D");

    // Wide voicing: C3, E4, G5 are far apart but are still the notes C, E, G.
    EXPECT_EQ(logic.identifyChord(Keys{48, 64, 79}), "C");

    // Doubling a note in another octave (an extra low C) does not change the chord.
    EXPECT_EQ(logic.identifyChord(Keys{48, 60, 64, 67}), "C");

    // The full analysis also says what kind of chord it is.
    const ChordAnalysis analysis = logic.analyze(Keys{60, 64, 67});
    EXPECT_EQ(analysis.status, Status::Recognized);
    ASSERT_EQ(analysis.matches.size(), 1u); // exactly one reading for this chord
    EXPECT_EQ(analysis.matches.front().typeName, "Major");
    EXPECT_EQ(analysis.matches.front().inversion, 0); // C is the lowest note: root position
}

TEST(ChordLogic, InversionsNameTheLowestNoteAsBass) {
    const ChordLogic logic = makeLogic();

    // C major with E at the bottom (E4, G4, C5) is "first inversion". It is still
    // a C chord, written C/E ("C over E").
    EXPECT_EQ(logic.identifyChord(Keys{64, 67, 72}), "C/E");

    // With G at the bottom (G4, C5, E5) it is second inversion: C/G.
    EXPECT_EQ(logic.identifyChord(Keys{67, 72, 76}), "C/G");

    // The detailed result records which note is the root and which is the bass.
    const ChordAnalysis analysis = logic.analyze(Keys{64, 67, 72});
    ASSERT_EQ(analysis.matches.size(), 1u);
    EXPECT_EQ(analysis.matches.front().inversion, 1); // the 3rd (E) is lowest: 1st inversion
    EXPECT_EQ(analysis.matches.front().root, 0); // C
    EXPECT_EQ(analysis.matches.front().bass, 4); // E
}

// ---------------------------------------------------------------------------
// Things that should NOT be given a chord name.
// ---------------------------------------------------------------------------

TEST(ChordLogic, UnknownCombinationIsUnnamedNotWrong) {
    const ChordLogic logic = makeLogic();

    // C, C#, D side by side is not a chord in the table. The app should say it
    // does not know it rather than guess a wrong name.
    const ChordAnalysis analysis = logic.analyze(Keys{60, 61, 62});
    EXPECT_EQ(analysis.status, Status::Unnamed);
    EXPECT_TRUE(analysis.matches.empty());

    // The fallback label lists the notes as semitones above the lowest note:
    // C# is 1 above C and D is 2 above C.
    EXPECT_EQ(analysis.label, "C (unnamed: +1 +2)");
}

TEST(ChordLogic, MoreThanFourDistinctNotesIsTooMany) {
    const ChordLogic logic = makeLogic();

    // C, D, E, G, A = five different notes, over the 4-note limit.
    const ChordAnalysis analysis = logic.analyze(Keys{60, 62, 64, 67, 69});
    EXPECT_EQ(analysis.status, Status::TooManyNotes);
    EXPECT_EQ(analysis.distinctNotes, 5);
}

// ---------------------------------------------------------------------------
// Helper functions.
// ---------------------------------------------------------------------------

TEST(ChordLogic, NoteNamesIncludeOctaveWhereRequested) {
    // noteName takes any number and gives just the letter (pitch class).
    EXPECT_EQ(ChordLogic::noteName(0), "C");
    EXPECT_EQ(ChordLogic::noteName(61), "Db"); // 61 % 12 = 1, a black key spelled with a flat

    // midiNoteName adds the octave. Middle C (60) is C4; the lowest piano key (21) is A0.
    EXPECT_EQ(ChordLogic::midiNoteName(60), "C4");
    EXPECT_EQ(ChordLogic::midiNoteName(21), "A0");
}

TEST(ChordLogic, ChordPitchClassesListNotesFromTheRoot) {
    const ChordLogic logic = makeLogic();

    // "" is the suffix for a major triad. Starting on C: C, E, G = 0, 4, 7.
    EXPECT_EQ(logic.chordPitchClasses(0, ""), (std::vector<int>{0, 4, 7}));

    // Starting on G (7): G, B, D = 7, 11, 2 (the numbers wrap past 11 back to 0).
    EXPECT_EQ(logic.chordPitchClasses(7, ""), (std::vector<int>{7, 11, 2}));

    // A suffix that is not in the table gives an empty list.
    EXPECT_TRUE(logic.chordPitchClasses(0, "nonsense").empty());
}

// ---------------------------------------------------------------------------
// All built-in chord types, and inversions as numbers.
// ---------------------------------------------------------------------------

TEST(ChordLogic, EveryBuiltInTriadTypeIsRecognized) {
    const ChordLogic logic = makeLogic();

    EXPECT_EQ(logic.identifyChord(Keys{60, 63, 67}), "Cm");   // C Eb G
    EXPECT_EQ(logic.identifyChord(Keys{71, 74, 77}), "Bdim"); // B D F
    EXPECT_EQ(logic.identifyChord(Keys{60, 64, 68}), "Caug"); // C E G#
}

TEST(ChordLogic, InversionNumberSaysWhichChordToneIsLowest) {
    const ChordLogic logic = makeLogic();

    // A minor: A C E. With E lowest it is the 2nd inversion, written Am/E.
    const ChordAnalysis analysis = logic.analyze(Keys{64, 69, 72});
    ASSERT_EQ(analysis.status, Status::Recognized);
    EXPECT_EQ(analysis.label, "Am/E");
    EXPECT_EQ(analysis.matches.front().inversion, 2);
}

TEST(ChordLogic, SymmetricChordPrefersTheLowestNoteAsRoot) {
    const ChordLogic logic = makeLogic();

    // C E G# is also E aug and Ab aug. The lowest note wins as the root, but
    // the other readings are still listed so a quiz can accept them.
    const ChordAnalysis analysis = logic.analyze(Keys{60, 64, 68});
    ASSERT_EQ(analysis.matches.size(), 3u);
    EXPECT_EQ(analysis.matches.front().root, 0);
    EXPECT_EQ(analysis.matches.front().inversion, 0);
}

// ---------------------------------------------------------------------------
// Names: every semitone has one fixed name (flats, except F#).
// ---------------------------------------------------------------------------

TEST(ChordNames, EachSemitoneHasOneName) {
    const ChordLogic logic = makeLogic();

    // Pitch class 1 is always Db and 3 is always Eb, whatever the chord.
    EXPECT_EQ(logic.identifyChord(Keys{61, 64, 68}), "Dbm");  // Db E Ab
    EXPECT_EQ(logic.identifyChord(Keys{63, 67, 70}), "Eb");   // Eb G Bb
    EXPECT_EQ(logic.identifyChord(Keys{66, 70, 73}), "F#");   // F# Bb Db
}

TEST(ChordNames, SlashBassUsesTheSameNames) {
    const ChordLogic logic = makeLogic();

    EXPECT_EQ(logic.identifyChord(Keys{67, 70, 75}), "Eb/G");
    EXPECT_EQ(logic.identifyChord(Keys{60, 63, 68}), "Ab/C");
    EXPECT_EQ(logic.identifyChord(Keys{63, 66, 71}), "B/Eb");
}

TEST(ChordNames, NotesAreNamedWithOctaves) {
    EXPECT_EQ(ChordLogic::describeNotes({63, 67, 70}), "Eb4 G4 Bb4");
    EXPECT_EQ(ChordLogic::describeNotes({}), "");
}

TEST(ChordNames, FullNamesAndSymbols) {
    const ChordLogic logic = makeLogic();
    const int minor = typeOf(logic, "m");

    EXPECT_EQ(logic.chordName({9, minor}), "A Minor");
    EXPECT_EQ(logic.chordSymbol({9, minor}, 2), "Am/E");
    EXPECT_EQ(logic.describe({9, minor}, 1), "A Minor, 1st inversion");
}

// ---------------------------------------------------------------------------
// Voicings and possible chords.
// ---------------------------------------------------------------------------

TEST(ChordLogic, ChordNotesStackInversionsUpward) {
    const ChordLogic logic = makeLogic();
    const int major = typeOf(logic, "");

    EXPECT_EQ(logic.chordNotes({0, major}, 0), (std::vector<int>{60, 64, 67})); // C4 E4 G4
    EXPECT_EQ(logic.chordNotes({0, major}, 1), (std::vector<int>{64, 67, 72})); // E4 G4 C5
    EXPECT_EQ(logic.chordNotes({0, major}, 2), (std::vector<int>{67, 72, 76})); // G4 C5 E5
    // B major in 2nd inversion would reach D#6, so it moves down an octave.
    EXPECT_EQ(logic.chordNotes({11, major}, 2), (std::vector<int>{66, 71, 75}));
}

TEST(ChordLogic, PossibleChordsNarrowAsNotesAreAdded) {
    const ChordLogic logic = makeLogic();

    // With only C pressed every C chord is still possible.
    for (const ChordCandidate& c : logic.possibleChords(Keys{60})) {
        EXPECT_TRUE(c.possible);
    }

    // Adding E rules out C minor and C diminished (they need Eb).
    const auto candidates = logic.possibleChords(Keys{60, 64});
    const ChordCandidate& minor = candidates[static_cast<std::size_t>(typeOf(logic, "m"))];
    EXPECT_FALSE(minor.possible);
    ASSERT_EQ(minor.extraNames.size(), 1u);
    EXPECT_EQ(minor.extraNames.front(), "E");

    const ChordCandidate& major = candidates[static_cast<std::size_t>(typeOf(logic, ""))];
    EXPECT_TRUE(major.possible);
    EXPECT_EQ(major.missingNames, (std::vector<std::string>{"G"}));
}

TEST(ChordNames, FiguredBassShowsTheInversion) {
    // Triads: nothing for root position, 6 for 1st, 6 over 4 for 2nd.
    EXPECT_EQ(ChordLogic::figuredBass(3, 0), "");
    EXPECT_EQ(ChordLogic::figuredBass(3, 1), "6");
    EXPECT_EQ(ChordLogic::figuredBass(3, 2), "64");

    // Seventh chords (once chords.db has them): 6/5, 4/3, 4/2.
    EXPECT_EQ(ChordLogic::figuredBass(4, 0), "");
    EXPECT_EQ(ChordLogic::figuredBass(4, 1), "65");
    EXPECT_EQ(ChordLogic::figuredBass(4, 2), "43");
    EXPECT_EQ(ChordLogic::figuredBass(4, 3), "42");

    // No standard figure: nothing.
    EXPECT_EQ(ChordLogic::figuredBass(3, 3), "");
    EXPECT_EQ(ChordLogic::figuredBass(5, 1), "");
}

} // namespace