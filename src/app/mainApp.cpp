#include "app/mainApp.hpp"

#include "storage/appPaths.hpp"
#include "storage/chordDatabase.hpp"

#include <iostream>
#include <stdexcept>

MainApp::~MainApp() {
    ui.shutdown();
}

void MainApp::setup() {
    // chords.db: chord types. Created and filled on first run.
    {
        ChordDatabase chords(AppPaths::chordDatabase().string());
        std::vector<std::string> warnings;
        ChordLibrary library = chords.load(&warnings);
        for (const std::string& warning : warnings) {
            std::cerr << warning << '\n';
        }
        engine = std::make_unique<ChordEngine>(std::move(library));
    }

    // quiz_history.db: finished quizzes, for tracking progress.
    quizHistory = std::make_unique<QuizHistory>(AppPaths::quizHistory().string());

    ui.setup();
    if (ui.shouldClose()) {
        throw std::runtime_error("Failed to initialize UI");
    }
    ui.attach(*engine);
    refreshProgress();
    pollMidiDevices(secondsSinceStart(), true);
}

double MainApp::secondsSinceStart() const {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - startTime).count();
}

void MainApp::refreshProgress() {
    try {
        ui.setProgress(quizHistory->report(engine->logic));
    } catch (const std::exception& error) {
        std::cerr << "Could not read quiz history: " << error.what() << '\n';
    }
}

void MainApp::pollMidiDevices(double now, bool force) {
    if (!force && now < nextDevicePoll) {
        return;
    }
    nextDevicePoll = now + DEVICE_POLL_SECONDS;

    const std::vector<std::string> ports = keyboard.inputPorts();
    // At most two steps: e.g. the open keyboard vanished, then connect to
    // the one that is left.
    for (int step = 0; step < 2; ++step) {
        const auto decision = deviceChooser.decide(ports, keyboard.connectedPort());
        if (decision.action == MidiDeviceChooser::Action::Disconnect) {
            keyboard.disconnect();
        } else if (decision.action == MidiDeviceChooser::Action::Connect) {
            if (!keyboard.connect(decision.port)) {
                deviceChooser.connectFailed(decision.port);
            }
            break;
        } else {
            break;
        }
    }

    MidiStatus status;
    status.ports = ports;
    status.connected = keyboard.connectedPort();
    status.error = keyboard.lastError();
    status.available = keyboard.midiAvailable();
    ui.setMidiStatus(std::move(status));
}

void MainApp::handleMidiRequest(const MidiRequest& request, double now) {
    if (request.disconnect) {
        deviceChooser.disconnectRequested();
        keyboard.disconnect();
    } else {
        deviceChooser.choose(request.port);
    }
    pollMidiDevices(now, true);
}

void MainApp::update() {
    const double now = secondsSinceStart();
    pollMidiDevices(now, false);
    const auto held = keyboard.getPressedKeys();

    engine->session.update(held, now);
    engine->quiz.update(held, now);

    if (auto result = engine->quiz.takeResult()) {
        try {
            quizHistory->record(*result, engine->logic);
        } catch (const std::exception& error) {
            std::cerr << "Could not save quiz result: " << error.what() << '\n';
        }
        refreshProgress();
    }

    const auto uiKeys = ui.update(held);
    keyboard.setUiPressedKeys(uiKeys);

    if (auto request = ui.takeMidiRequest()) {
        handleMidiRequest(*request, now);
    }
}

void MainApp::run() {
    setup();
    while (!ui.shouldClose()) {
        update();
    }
}
