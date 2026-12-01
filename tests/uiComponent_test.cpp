#include <gtest/gtest.h>

#include "keyboard/pianoKeyboard.hpp"
#include "testSupport.hpp"
#include "ui/pianoInput.hpp"
#include "ui/pianoLayout.hpp"

#include <optional>
#include <unordered_set>

// Component tests combine PianoLayout, NoteState and ChordLogic using
// resolved UI notes and MIDI messages, without opening a window or device.
// Everything external is replaced by a small fake in this file, so no test
// needs a window, a MIDI device, the real mouse or the real clock.
//
//   NoteInput        NoteState + PianoLayout + ChordLogic
//   LearningSession  ChordSession + KeyAnalysis + Suggestions + practice
//                    chords played -> key guess -> ideas after a pause
//                    -> "outside the key" note -> practice chord
//   PianoInput       PianoLayout + PianoInput::State + ChordLogic
//                    mouse, computer keys and MIDI keyboard -> one chord

namespace {

using Notes = std::unordered_set<int>;

const ChordLogic& logic() {
    static const ChordLogic instance(builtinChords());
    return instance;
}

// The chord the notes make, if any (copied, so the analysis may go away).
std::optional<ChordMatch> identify(const Notes& notes) {
    const ChordAnalysis analysis = logic().analyze(notes);
    if (const ChordMatch* best = analysis.best()) return *best;
    return std::nullopt;
}

const Notes C_MAJOR = {60, 64, 67};
// ---------------------------------------------------------------- NoteInput
// UI owns QWERTY mapping and mouse latching. These tests supply the resulting
// UI note set to the real backend instead of recreating those UI behaviors.

TEST(NoteInput, UiChordIsRecognizedAndDescribed) {
    NoteState input;
    input.setUi(C_MAJOR);

    const Notes pressed = input.pressedKeys();
    EXPECT_EQ(pressed, C_MAJOR);
    const auto chord = identify(pressed);
    ASSERT_TRUE(chord);
    EXPECT_EQ(chord->root, 0);
    EXPECT_EQ(chord->typeIndex, typeOf(logic(), ""));
    EXPECT_EQ(PianoLayout::describeKeys(PianoLayout::keysToHighlight(pressed)), "C4 E4 G4");
}

TEST(NoteInput, MouseHitTestSuppliesANoteThatUiCanRelease) {
    NoteState input;
    const int note = PianoLayout::noteAtPoint(20.0f, 140.0f);
    ASSERT_EQ(note, 60);
    input.setUi({note});
    EXPECT_EQ(input.pressedKeys(), (Notes{60}));

    // An empty UI snapshot means neither mouse nor QWERTY holds any notes.
    input.setUi({});
    EXPECT_TRUE(input.pressedKeys().empty());
}

TEST(NoteInput, MidiAndUiNotesCombineIntoOneChord) {
    NoteState input;
    input.setMidi(0, 60, 90);
    // UI has already combined the mouse's E4 and QWERTY keyboard's G4.
    input.setUi({64, 67});
    EXPECT_EQ(input.pressedKeys(), C_MAJOR);

    const auto chord = identify(input.pressedKeys());
    ASSERT_TRUE(chord);
    EXPECT_EQ(chord->root, 0);
    EXPECT_EQ(chord->typeIndex, typeOf(logic(), ""));
    EXPECT_EQ(chord->inversion, 0);
}

TEST(NoteInput, OutsideMouseHitAddsNothingToMidiNotes) {
    NoteState input;
    input.setMidi(0, 60, 90);
    input.setMidi(0, 64, 90);
    const int note = PianoLayout::noteAtPoint(900.0f, 900.0f);
    ASSERT_EQ(note, -1);
    input.setUi({});  // No valid mouse hit and no held QWERTY keys.

    EXPECT_EQ(input.pressedKeys(), (Notes{60, 64}));
    EXPECT_FALSE(identify(input.pressedKeys()));
}

TEST(NoteInput, ReleasingUiNotesPreservesMidiChordUntilMidiReleases) {
    NoteState input;
    for (int note : C_MAJOR) {
        input.setMidi(0, note, 90);
    }
    input.setUi(C_MAJOR);

    // UI and MIDI share the chord; releasing UI must not send note-offs.
    EXPECT_TRUE(input.setUi({}).empty());
    EXPECT_EQ(input.pressedKeys(), C_MAJOR);
    EXPECT_TRUE(identify(input.pressedKeys()));

    for (int note : C_MAJOR) {
        input.setMidi(0, note, 0);
    }
    EXPECT_TRUE(input.pressedKeys().empty());
    EXPECT_FALSE(identify(input.pressedKeys()));
}

// ---------------------------------------------------------------- LearningSession

const Notes F_MAJOR = {65, 69, 72};
const Notes G_MAJOR = {67, 71, 74};
const Notes A_MINOR = {69, 72, 76};
const Notes D_MAJOR = {62, 66, 69};
const Notes A_MAJOR = {69, 73, 76};

// Stands in for the window loop: presses and releases keys, lets (fake) time
// pass, and calls ChordSession::update the way MainApp does every frame. The
// clock is a plain number, so waiting 15 seconds takes no real time.
class FakePlayer {
public:
    TestEngine engine;
    ChordSession& session = engine.session;
    double now = 0.0;
    bool learner = true;

    // Learner mode is on from the start, as when the player picks it.
    FakePlayer() {
        session.setIdleSeconds(3.0);
        session.setLearning(learner);
    }

    void playChord(const Notes& notes) {
        now += 0.5;
        pressed = notes;
        frame();
        now += 0.3;
        pressed.clear();
        frame();
    }

    void wait(double seconds) {
        now += seconds;
        frame();
    }

    // C, F, G: the start of a song in C major.
    void playCFG() {
        playChord(C_MAJOR);
        playChord(F_MAJOR);
        playChord(G_MAJOR);
    }

    int major() const { return engine.major(); }

private:
    void frame() {
        session.setLearning(learner);
        session.update(pressed, now);
    }

    Notes pressed;
};

TEST(LearningSession, SongInCMajorIsFollowedThenIdeasAppearAfterAPause) {
    FakePlayer player;
    player.playChord(F_MAJOR);
    player.playChord(G_MAJOR);
    player.playChord(A_MINOR);
    player.playChord(G_MAJOR);
    player.wait(3.5);  // longer than the 3 second pause

    const ChordSession& s = player.session;
    EXPECT_EQ(s.keyPc(), 0);  // C major
    EXPECT_EQ(s.history().size(), 4u);
    EXPECT_FALSE(s.noticeVisible());

    // The last chord was G (the V chord), so the first idea is to go home to C.
    ASSERT_TRUE(s.suggestionsVisible());
    EXPECT_EQ(s.ideasKeyPc(), 0);
    ASSERT_FALSE(s.suggestions().empty());
    EXPECT_EQ(s.suggestions()[0].chord(), (ChordRef{0, player.major()}));
}

TEST(LearningSession, ChordOutsideTheKeyShowsANoteAndIdeasStartFromThatChord) {
    FakePlayer player;
    player.playCFG();
    player.playChord(D_MAJOR);  // D Major is not in C major
    player.wait(3.5);

    const ChordSession& s = player.session;

    // The note appears, but playing was never blocked: the chord was added.
    EXPECT_TRUE(s.noticeVisible());
    EXPECT_EQ(s.noticeChord(), (ChordRef{2, player.major()}));
    EXPECT_EQ(s.noticeKeyPc(), 0);
    EXPECT_EQ(s.history().size(), 4u);

    // The ideas start fresh from D: first idea is G Major (D's IV chord).
    ASSERT_TRUE(s.suggestionsVisible());
    EXPECT_EQ(s.ideasKeyPc(), 2);
    ASSERT_FALSE(s.suggestions().empty());
    EXPECT_EQ(s.suggestions()[0].chord(), (ChordRef{7, player.major()}));
}

TEST(LearningSession, NoteFadesAfterFourteenSecondsAndStartFreshRestartsFromThatChord) {
    FakePlayer player;
    player.playCFG();
    player.playChord(D_MAJOR);
    EXPECT_TRUE(player.session.noticeVisible());

    // Nobody has to press anything: the note goes away by itself.
    player.wait(15.0);
    EXPECT_FALSE(player.session.noticeVisible());

    // Another odd chord brings the note back; "Start fresh here" forgets the
    // old chords and works out the key from this chord on.
    player.playChord(A_MAJOR);
    player.playChord(D_MAJOR);
    player.session.startFreshHere();

    const ChordSession& s = player.session;
    ASSERT_EQ(s.history().size(), 1u);
    EXPECT_EQ(s.history()[0], (ChordRef{2, player.major()}));
    EXPECT_EQ(s.keyPc(), 2);  // D major
    EXPECT_FALSE(s.noticeVisible());
}

TEST(LearningSession, ShowChordKeepsGlowingEvenWhileIdeasAreShowing) {
    FakePlayer player;
    player.playCFG();
    player.playChord(C_MAJOR);
    player.wait(3.5);

    // Ideas are showing, and the first idea is F Major.
    ASSERT_TRUE(player.session.suggestionsVisible());
    EXPECT_EQ(player.session.suggestions()[0].rootPc, 5);

    // The player presses Show for C Major, 1st inversion (E4 G4 C5).
    player.session.startPractice({0, player.major()}, 1);
    Glow glow = player.session.glow({});

    // The player's own pick wins over the idea.
    EXPECT_EQ(glow.notes, (std::vector<int>{64, 67, 72}));
    EXPECT_EQ(glow.caption, "Glowing = C Major, 1st inversion (your pick)");
}

TEST(LearningSession, IdeasFollowTheChosenChord) {
    FakePlayer player;
    player.playCFG();

    // Show A Minor: the ideas are now for what comes after Am in C major.
    player.session.startPractice({9, player.engine.minor()}, 0);
    player.wait(0.1);

    const ChordSession& s = player.session;
    ASSERT_TRUE(s.suggestionsVisible());
    EXPECT_EQ(s.ideasKeyPc(), 0);
    EXPECT_EQ(s.suggestions()[0].chord(), (ChordRef{5, player.major()}));  // vi -> IV

    // Clicking an idea shows that idea on the piano instead of the pick.
    player.session.selectSuggestion(0);
    EXPECT_FALSE(s.highlight().active());
    EXPECT_EQ(s.glow({}).notes, (std::vector<int>{65, 69, 72}));
}

TEST(LearningSession, PlayingADifferentChordClearsTheGlowAndAnswersKindly) {
    FakePlayer player;
    player.session.startPractice({0, player.major()}, 1);

    player.playChord(F_MAJOR);

    Glow glow = player.session.glow({});
    EXPECT_TRUE(glow.notes.empty());
    EXPECT_FALSE(player.session.highlight().active());
    EXPECT_TRUE(player.session.takeMovedOn());  // the inversion box follows the player again
    EXPECT_FALSE(player.session.takeMovedOn()); // ... once
    EXPECT_EQ(player.session.practiceMessage(),
              "Oh, you went with F Major instead of C Major. No problem! Press Show again whenever you want to try it.");
}

TEST(LearningSession, PlayerModeStaysQuiet) {
    FakePlayer player;
    player.learner = false;

    player.playCFG();
    player.playChord(D_MAJOR);
    player.wait(10.0);
    player.session.startPractice({0, player.major()}, 1);

    // No ideas, no note, no glow. The chords are still tracked.
    EXPECT_FALSE(player.session.suggestionsVisible());
    EXPECT_FALSE(player.session.noticeVisible());
    EXPECT_TRUE(player.session.glow({}).notes.empty());
    EXPECT_EQ(player.session.history().size(), 4u);
}

// ---------------------------------------------------------------- PianoInput

// Stands in for PianoKeyboard + RtMidi (a real MIDI device).
struct FakeMidiKeyboard {
    Notes keys;
    Notes getPressedKeys() const { return keys; }
};

// Stands in for the real mouse. x and y are pixels from the piano's corner.
struct FakeMouse {
    float x = 0.0f;
    float y = 0.0f;
    bool down = false;
    bool clicked = false;
    bool shift = false;
};

// One mouse step: find the key under the mouse, then update the input.
void mouseStep(PianoInput::State& input, const FakeMouse& mouse) {
    int note = PianoLayout::noteAtPoint(mouse.x, mouse.y);
    input.updateMouse(note, mouse.down, mouse.clicked, mouse.shift);
}

// A click in the middle of a white key.
FakeMouse clickOn(int note, bool shift) {
    FakeMouse mouse;
    mouse.x = PianoLayout::keyX(note) + PianoLayout::WHITE_KEY_WIDTH / 2.0f;
    mouse.y = 140.0f;
    mouse.down = true;
    mouse.clicked = true;
    mouse.shift = shift;
    return mouse;
}

// The mouse button is up and the mouse is still over C4.
FakeMouse mouseReleasedOverC4() {
    return FakeMouse{20.0f, 140.0f, false, false, false};
}

TEST(PianoInput, ShiftClickingThreeKeysWithTheMouseMakesAChord) {
    PianoInput::State input;

    for (int note : {60, 64, 67}) {
        mouseStep(input, clickOn(note, true));
    }
    mouseStep(input, FakeMouse{-50.0f, -50.0f, false, false, false});  // mouse leaves the piano

    // Shift + click latches the keys, so they stay down.
    Notes pressed = input.allPressed({});
    EXPECT_EQ(pressed, C_MAJOR);

    const auto chord = identify(pressed);
    ASSERT_TRUE(chord);
    EXPECT_EQ(chord->root, 0);
    EXPECT_EQ(chord->typeIndex, typeOf(logic(), ""));
    EXPECT_EQ(PianoLayout::describeKeys(PianoLayout::keysToHighlight(pressed)), "C4 E4 G4");
}

TEST(PianoInput, NormalClickHoldsAKeyOnlyWhileTheButtonIsDown) {
    PianoInput::State input;

    mouseStep(input, clickOn(60, false));
    EXPECT_EQ(input.allPressed({}), (Notes{60}));

    mouseStep(input, mouseReleasedOverC4());  // button released
    EXPECT_TRUE(input.allPressed({}).empty());
}

TEST(PianoInput, ShiftClickingALatchedKeyAgainLetsItGo) {
    PianoInput::State input;

    mouseStep(input, clickOn(64, true));
    EXPECT_EQ(input.allPressed({}), (Notes{64}));

    mouseStep(input, clickOn(64, true));
    EXPECT_TRUE(input.allPressed({}).empty());
}

TEST(PianoInput, ComputerKeysReachBothOctavesAndIgnoreKeysPastB5) {
    PianoInput::State input;

    // Low octave (Z): A D G is C4 E4 G4.
    input.setHighOctave(false);
    input.updateComputer({'A', 'D', 'G'});
    EXPECT_EQ(input.allPressed({}), C_MAJOR);

    // High octave (X): the same keys are C5 E5 G5, still a C Major chord.
    input.setHighOctave(true);
    input.updateComputer({'A', 'D', 'G'});
    EXPECT_EQ(input.allPressed({}), (Notes{72, 76, 79}));
    EXPECT_TRUE(identify(input.allPressed({})));

    // ';' would be E6 (88), off the piano, so only A is pressed.
    input.updateComputer({'A', ';'});
    EXPECT_EQ(input.allPressed({}), (Notes{72}));
}

TEST(PianoInput, MidiKeyboardMouseAndComputerKeyboardCombineIntoOneChord) {
    FakeMidiKeyboard midi;
    midi.keys = {60};

    PianoInput::State input;
    mouseStep(input, clickOn(64, true));  // E4 with the mouse
    input.updateComputer({'G'});          // G4 with the computer keyboard

    const auto chord = identify(input.allPressed(midi.getPressedKeys()));

    ASSERT_TRUE(chord);
    EXPECT_EQ(chord->root, 0);
    EXPECT_EQ(chord->typeIndex, typeOf(logic(), ""));
    EXPECT_EQ(chord->inversion, 0);
}

TEST(PianoInput, TwoNotesAreNotAChordAndAClickOutsideThePianoAddsNothing) {
    FakeMidiKeyboard midi;
    midi.keys = {60, 64};

    PianoInput::State input;
    mouseStep(input, FakeMouse{900.0f, 900.0f, true, true, false});  // far outside the piano

    Notes pressed = input.allPressed(midi.getPressedKeys());
    EXPECT_EQ(pressed, (Notes{60, 64}));
    EXPECT_FALSE(identify(pressed));
}

TEST(PianoInput, ReleaseAllLetsGoOfMouseKeysButNotTheMidiKeyboard) {
    FakeMidiKeyboard midi;
    midi.keys = {83};  // B5 held on the MIDI keyboard

    PianoInput::State input;
    for (int note : {60, 64, 67}) {
        mouseStep(input, clickOn(note, true));
    }
    EXPECT_EQ(input.allPressed(midi.getPressedKeys()).size(), 4u);

    input.releaseMouseKeys();

    EXPECT_EQ(input.allPressed(midi.getPressedKeys()), (Notes{83}));
}

}  // namespace
