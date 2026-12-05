#include "keyboard/pianoKeyboard.hpp"

#include <iostream>

PianoKeyboard::PianoKeyboard() {
    try {
        midiDevice = std::make_unique<RtMidiIn>(RtMidi::UNSPECIFIED, "ChordCompanion");
        // Keep RtMidi's warnings out of the terminal; the UI shows lastError().
        midiDevice->setErrorCallback(
            [](RtMidiError::Type, const std::string& text, void* self) {
                static_cast<PianoKeyboard*>(self)->error = text;
            },
            this);
    } catch (const RtMidiError& failure) {
        error = failure.getMessage();
        std::cerr << "MIDI input unavailable; using mouse/QWERTY input. (" << error << ")\n";
        midiDevice.reset();
    }
}

PianoKeyboard::~PianoKeyboard() {
    // Stop the MIDI thread before the sound goes away.
    disconnect();
}

void PianoKeyboard::handleMIDI(double deltatime, std::vector<unsigned char> *message, void *userData) {
    // Some messages contain less than 3 parts, and if they do, we can ignore them because they are not a keypress event
    if (!message || message->size() < 3 || !userData) return;
    // The message has 3 parts:
    // The first byte appears to be either 144(0x90), signaling key pressed, or 128(0x80), signaling key release
    // The second byte is the midi key number
    // The third byte is the "velocity" v with witch the key was pressed, with v > 0 signaling a key press, and v = 0 signaling key release
    
    auto* keyboard = static_cast<PianoKeyboard*>(userData);
    const int status = (*message)[0] & 0xF0;
    const int channel = (*message)[0] & 0x0F;
    const int note = (*message)[1];
    const int velocity = (*message)[2];
    if (status != 0x90 && status != 0x80) return;

    // RtMidi invokes this on its own thread. Serialize state and audio calls.
    try {
        std::lock_guard lock(keyboard->stateMutex);
        keyboard->playEvents(keyboard->notes.setMidi(
            channel, note, status == 0x80 ? 0 : velocity));
    } catch (const std::exception& error) {
        // Exceptions must not escape the MIDI callback thread.
        std::cerr << "MIDI audio error: " << error.what() << '\n';
    }
}

std::vector<std::string> PianoKeyboard::inputPorts() {
    std::vector<std::string> ports;
    if (!midiDevice) return ports;
    try {
        const unsigned int count = midiDevice->getPortCount();
        for (unsigned int i = 0; i < count; ++i) {
            std::string name = midiDevice->getPortName(i);
            if (!name.empty()) ports.push_back(std::move(name));
        }
    } catch (const RtMidiError& failure) {
        error = failure.getMessage();
    }
    return ports;
}

bool PianoKeyboard::connect(const std::string& portName) {
    if (!midiDevice) return false;
    disconnect();
    error.clear();

    try {
        // Ports are numbered in list order, which changes as devices come
        // and go, so look the name up right before opening.
        const unsigned int count = midiDevice->getPortCount();
        for (unsigned int i = 0; i < count; ++i) {
            if (midiDevice->getPortName(i) != portName) continue;

            midiDevice->openPort(i, "ChordCompanion Input");
            if (!midiDevice->isPortOpen()) {
                if (error.empty()) error = "Could not open " + portName;
                return false;
            }
            midiDevice->setCallback(&PianoKeyboard::handleMIDI, this);
            // Skip SysEx, clock and active sensing: only notes matter here.
            midiDevice->ignoreTypes(true, true, true);
            openPortName = portName;
            std::cout << "MIDI input: " << portName << '\n';
            return true;
        }
        error = portName + " is no longer connected";
    } catch (const RtMidiError& failure) {
        error = failure.getMessage();
    }
    return false;
}

void PianoKeyboard::disconnect() {
    if (!midiDevice || openPortName.empty()) return;

    // closePort() waits for RtMidi's input thread, which may be waiting for
    // stateMutex in handleMIDI, so do not hold the mutex here.
    try {
        midiDevice->closePort();
        midiDevice->cancelCallback();
    } catch (const RtMidiError& failure) {
        error = failure.getMessage();
    }
    openPortName.clear();

    // Notes held on the keyboard when it went away would otherwise hang.
    std::lock_guard lock(stateMutex);
    playEvents(notes.releaseMidi());
}

void PianoKeyboard::playEvents(const std::vector<NoteState::Event>& events) {
    for (const auto& event : events) {
        if (event.velocity != 0) {
            sound.noteOn(event.channel, event.note, event.velocity);
        } else {
            sound.noteOff(event.channel, event.note);
        }
    }
}

void PianoKeyboard::setUiPressedKeys(const std::unordered_set<int>& keys) {
    std::lock_guard lock(stateMutex);
    playEvents(notes.setUi(keys));
}

std::unordered_set<int> PianoKeyboard::getPressedKeys() {
    std::lock_guard lock(stateMutex);
    return notes.pressedKeys();
}
