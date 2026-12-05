#pragma once

#include <GLFW/glfw3.h>

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

#include "keyboard/midiDevices.hpp"
#include "learning/chordEngine.hpp"
#include "storage/quizHistory.hpp"
#include "ui/pianoInput.hpp"

#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

// The window. The UI draws the state of a ChordEngine and forwards button
// presses to it; it does no music theory of its own.
class UI {
public:
    static void GlfwErrorCallback(int error, const char* description);
    void setup();

    // The chord engine to draw. Must be called before update().
    void attach(ChordEngine& chordEngine);
    // Quiz history shown in the progress card.
    void setProgress(ProgressReport report);

    // Draw one frame. pressedKeys are the keys held on the keyboard
    // (PianoKeyboard). Returns only the notes held with the mouse or the
    // computer keyboard.
    std::unordered_set<int> update(std::unordered_set<int> pressedKeys = {});

    // What the "MIDI INPUT" box shows: the keyboards that are plugged in and
    // which one is connected.
    void setMidiStatus(MidiStatus status);
    // The keyboard the player picked (or Disconnect), once.
    std::optional<MidiRequest> takeMidiRequest();
    // True once the window has been closed (the main loop should stop).
    bool shouldClose() const;
    // Closes the window and cleans up ImGui and GLFW.
    void shutdown();
    // Keys held with the mouse: pressed while the button is down, plus keys
    // latched with Shift + click (Shift + click again to release).
    std::unordered_set<int> getMouseKeys() const;
    // How many seconds without a new chord before ideas appear (default 5).
    void setIdleSeconds(double seconds);
    // Skip the "Learner or Player?" question (true = Learner, false = Player).
    void setLearnerMode(bool learner);

private:
    // Learner: colors, ideas and teaching boxes.  Player: just the piano.
    // Quiz: play the chord that is asked for.
    // Unset: the user has not chosen yet, the question is shown.
    enum class Mode { Unset, Learner, Player, Quiz };

    bool setup_glfw(const char* &glslVersion, GLFWwindow* &window);

    void updateComputerKeys();
    void computeGlow(const std::unordered_set<int>& pressedKeys);
    void changeMode(Mode newMode);

    // Shortcuts to the engine.
    const ChordLogic& logic() const { return engine->logic; }
    ChordSession& session() const { return engine->session; }
    Quiz& quiz() const { return engine->quiz; }

    void drawHeader();
    void drawNotice();
    void drawChordStrip(const std::unordered_set<int>& pressedKeys, ImVec2 size);
    void toggleFullscreen();
    std::string displayLabel() const;
    void drawModeChooser();
    void drawModeBar();
    void drawStatusBox(ImVec2 size);
    void drawChordBox(const std::unordered_set<int>& pressedKeys, ImVec2 size);
    void drawHistoryRow();
    void drawPianoBox(const std::unordered_set<int>& pressedKeys, ImVec2 size);
    void drawChordHelperBox(const std::unordered_set<int>& pressedKeys, ImVec2 size);
    void drawSuggestionBox(ImVec2 size);
    void drawInversionBox(ImVec2 size);
    void drawQuizPromptBox(ImVec2 size);
    void drawQuizControlsBox(ImVec2 size);
    void drawProgressBox(ImVec2 size);

    ChordEngine* engine = nullptr;
    ProgressReport progress;

    GLFWwindow* window = nullptr;
    MidiStatus midi;
    std::optional<MidiRequest> midiRequest;

    Mode mode = Mode::Unset;

    // ---- window size and layout ----
    bool narrow = false;              // narrow or tall window: one column
    bool bigKeyboard = false;         // the piano fills the window (B key)
    bool fullscreen = false;          // F11
    bool wantFullscreenToggle = false;
    int windowedX = 100, windowedY = 100, windowedW = 1280, windowedH = 880;

    // Mouse and computer keyboard keys (see pianoInput.hpp).
    PianoInput::State input;

    // ---- learning features (view settings only; state is in the session) ----
    bool showNoteNames = true;        // note names on every key
    bool showDots = true;             // show the colored dots
    double pendingIdleSeconds = -1.0; // setIdleSeconds() before attach()

    // The inversion box example: -1 = follow what the player plays.
    int exampleRootPc = -1;
    int exampleType = 0;

    std::vector<int> glowNotes;       // piano keys drawn with a yellow glow
    std::string glowCaption;

    // ---- quiz settings ----
    int quizLength = 10;
    bool quizInversions = true;
    int quizKeyChoice = 0;            // 0 = random, 1-12 = C ... B
};
