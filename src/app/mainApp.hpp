#pragma once

#include "learning/chordEngine.hpp"
#include "keyboard/midiDevices.hpp"
#include "keyboard/pianoKeyboard.hpp"
#include "storage/quizHistory.hpp"
#include "ui/ui.hpp"

#include <chrono>
#include <memory>

class MainApp {
public:
    MainApp() = default;
    ~MainApp();
    MainApp(const MainApp&) = delete;
    MainApp& operator=(const MainApp&) = delete;

    // Open the databases, build the chord engine and start the UI.
    // Throws if any of them fails.
    void setup();
    // One frame: feed the held keys to the chord engine, save finished
    // quizzes, draw, and send UI-owned notes to the keyboard.
    void update();
    void run();  // setup, then update until the UI closes

private:
    double secondsSinceStart() const;
    void refreshProgress();
    // Look for keyboards being plugged in or out (about once a second, or
    // right away when force is true), connect or disconnect as needed, and
    // tell the UI.
    void pollMidiDevices(double now, bool force);
    void handleMidiRequest(const MidiRequest& request, double now);

    static constexpr double DEVICE_POLL_SECONDS = 1.0;

    // PianoKeyboard is the source of truth for which keys are held.
    PianoKeyboard keyboard;
    MidiDeviceChooser deviceChooser;
    double nextDevicePoll = 0.0;
    std::unique_ptr<ChordEngine> engine;
    std::unique_ptr<QuizHistory> quizHistory;
    // UI owns the GLFW window and ImGui lifecycle.
    UI ui;
    std::chrono::steady_clock::time_point startTime = std::chrono::steady_clock::now();
};
