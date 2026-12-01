#include <gtest/gtest.h>

#include "learning/practice.hpp"
#include "testSupport.hpp"
#include "ui/pianoInput.hpp"
#include "ui/pianoLayout.hpp"

#include <vector>

// Unit tests for the UI logic. Each unit is a plain function from a header
// with no ImGui, GLFW or MIDI inside, so nothing needs to be faked.
//
//   NoteAtPoint      PianoLayout::noteAtPoint      mouse click -> piano key
//   IdentifyChord    ChordLogic::analyze           pressed keys -> chord + inversion
//   DetectKey        KeyAnalysis::detectKey        chords played -> guessed key
//   JudgePractice    judgePractice                 friendly reply to a practice chord
//   ComputerKeyNote  PianoInput::computerKeyNote   computer key + octave -> piano key

namespace {

// The chord engine the UI draws, built from the built-in chord types.
const TestEngine& engine() {
    static const TestEngine instance;
    return instance;
}

const ChordMatch* identify(const std::unordered_set<int>& keys) {
    static ChordAnalysis analysis;
    analysis = engine().logic.analyze(keys);
    return analysis.best();
}

constexpr int C = 0;
constexpr int D = 2;
constexpr int F = 5;
constexpr int G = 7;
constexpr int A = 9;

// ---------------------------------------------------------------- noteAtPoint

TEST(NoteAtPoint, ClickOnWhiteKeyFindsThatKey) {
    // x=20, y=150 is the low part of the first key (C4 = MIDI 60).
    EXPECT_EQ(PianoLayout::noteAtPoint(20.0f, 150.0f), 60);
}

TEST(NoteAtPoint, ClickOnBlackKeyFindsBlackKeyNotWhiteKeyUnderIt) {
    // x=35, y=50 is the top of the C# key, where it overlaps the C key.
    EXPECT_EQ(PianoLayout::noteAtPoint(35.0f, 50.0f), 61);
}

TEST(NoteAtPoint, FirstRowBelowBlackKeysFindsWhiteKeyAgain) {
    // Boundary: black keys are 100 pixels high, so y=100 is white key C4 again.
    EXPECT_EQ(PianoLayout::noteAtPoint(35.0f, 99.0f), 61);
    EXPECT_EQ(PianoLayout::noteAtPoint(35.0f, 100.0f), 60);
}

TEST(NoteAtPoint, ClicksOutsidePianoFindNoKey) {
    EXPECT_EQ(PianoLayout::noteAtPoint(-1.0f, 10.0f), -1);   // left of the piano
    EXPECT_EQ(PianoLayout::noteAtPoint(560.0f, 10.0f), -1);  // right of 14 white keys
    EXPECT_EQ(PianoLayout::noteAtPoint(20.0f, 160.0f), -1);  // below the keys
}

// ---------------------------------------------------------------- identifyChord

TEST(IdentifyChord, TriadInRootPositionIsRecognized) {
    const ChordMatch* chord = identify({60, 64, 67});  // C4 E4 G4

    ASSERT_NE(chord, nullptr);
    EXPECT_EQ(chord->root, C);
    EXPECT_EQ(chord->typeIndex, engine().major());
    EXPECT_EQ(chord->inversion, 0);
}

TEST(IdentifyChord, InversionIsRecognizedFromTheBottomNote) {
    const ChordMatch* chord = identify({64, 67, 72});  // E4 G4 C5

    // Same chord as above, but E is at the bottom: C Major, 1st inversion.
    ASSERT_NE(chord, nullptr);
    EXPECT_EQ(chord->root, C);
    EXPECT_EQ(chord->typeIndex, engine().major());
    EXPECT_EQ(chord->inversion, 1);
}

TEST(IdentifyChord, TwoNotesAreNotAFullChordYet) {
    EXPECT_EQ(identify({60, 64}), nullptr);
    EXPECT_EQ(identify({}), nullptr);
}

TEST(IdentifyChord, ThreeNotesSideBySideAreNotAChord) {
    // C4 C#4 D4 is not a major, minor, diminished or augmented triad.
    EXPECT_EQ(identify({60, 61, 62}), nullptr);
}

// ---------------------------------------------------------------- detectKey

TEST(DetectKey, KeyIsFoundFromTheChordsThemselves) {
    // F, G, Am, G never starts or ends on C, but all four chords are in C major.
    const int MAJOR = engine().major();
    const int MINOR = engine().minor();
    std::vector<ChordRef> history = {
        {F, MAJOR}, {G, MAJOR}, {A, MINOR}, {G, MAJOR}};

    EXPECT_EQ(engine().keys.detectKey(history), C);
}

TEST(DetectKey, NothingPlayedYetGivesNoKey) {
    EXPECT_EQ(engine().keys.detectKey({}), -1);
}

TEST(DetectKey, MinorSongIsPlacedInItsRelativeMajor) {
    // Am, Dm, Em, Am ends on A minor, whose relative major is C major.
    const int MINOR = engine().minor();
    std::vector<ChordRef> history = {
        {A, MINOR}, {D, MINOR}, {4, MINOR}, {A, MINOR}};

    EXPECT_EQ(engine().keys.detectKey(history), C);
}

TEST(DetectKey, OneChordOutsideTheKeyDoesNotChangeTheKey) {
    // D Major is not in C major, but one odd chord among four does not win.
    const int MAJOR = engine().major();
    const int MINOR = engine().minor();
    std::vector<ChordRef> history = {
        {F, MAJOR}, {G, MAJOR}, {A, MINOR}, {G, MAJOR}, {D, MAJOR}};

    EXPECT_EQ(engine().keys.detectKey(history), C);
}

// ---------------------------------------------------------------- judgePractice

// A played chord, as ChordLogic would report it.
ChordMatch playedChord(int rootPc, int typeIndex, int inversion) {
    ChordMatch played;
    played.root = rootPc;
    played.typeIndex = typeIndex;
    played.inversion = inversion;
    return played;
}

TEST(JudgePractice, PlayingTheChosenChordAndInversionIsCheered) {
    const int MAJOR = engine().major();
    PracticeOutcome out = judgePractice(engine().logic, {C, MAJOR}, 1, playedChord(C, MAJOR, 1));

    EXPECT_EQ(out.result, PracticeResult::Correct);
    EXPECT_EQ(out.message, "Yes! C Major, 1st inversion. Nailed it! Pick another one to keep going.");
}

TEST(JudgePractice, RightChordWrongInversionGetsAHelpfulTip) {
    const int MAJOR = engine().major();
    PracticeOutcome out = judgePractice(engine().logic, {C, MAJOR}, 1, playedChord(C, MAJOR, 0));

    EXPECT_EQ(out.result, PracticeResult::WrongInversion);
    EXPECT_EQ(out.message,
              "So close! That is C Major, but in root position. For 1st inversion put E at the bottom.");
}

TEST(JudgePractice, DifferentChordIsAnsweredKindly) {
    // The player may always wander off: no error, just a friendly note.
    const int MAJOR = engine().major();
    PracticeOutcome out = judgePractice(engine().logic, {C, MAJOR}, 1, playedChord(F, MAJOR, 0));

    EXPECT_EQ(out.result, PracticeResult::DifferentChord);
    EXPECT_EQ(out.message,
              "Oh, you went with F Major instead of C Major. No problem! Press Show again whenever you want to try it.");
}

TEST(JudgePractice, SameRootButDifferentTypeCountsAsDifferentChord) {
    PracticeOutcome out = judgePractice(engine().logic, {A, engine().minor()}, 0,
                                        playedChord(A, engine().major(), 0));

    EXPECT_EQ(out.result, PracticeResult::DifferentChord);
    EXPECT_EQ(out.message,
              "Oh, you went with A Major instead of A Minor. No problem! Press Show again whenever you want to try it.");
}

// ---------------------------------------------------------------- computerKeyNote

TEST(ComputerKeyNote, AKeyPlaysC4InTheLowOctave) {
    EXPECT_EQ(PianoInput::computerKeyNote('A', 0), 60);
}

TEST(ComputerKeyNote, SemicolonPlaysE5TheLastKeyOfTheLowOctave) {
    EXPECT_EQ(PianoInput::computerKeyNote(';', 0), 76);
}

TEST(ComputerKeyNote, OctaveShiftReachesTheUpperKeysAndIgnoresKeysPastB5) {
    // With X (shift 12) the same keys play one octave higher: A becomes C5.
    EXPECT_EQ(PianoInput::computerKeyNote('A', 12), 72);

    // P would be D#6 (87), which is not on the 2 octave piano.
    EXPECT_EQ(PianoInput::computerKeyNote('P', 12), -1);
}

TEST(ComputerKeyNote, LetterThatIsNotAPianoKeyPlaysNothing) {
    EXPECT_EQ(PianoInput::computerKeyNote('Q', 0), -1);
}

}  // namespace
