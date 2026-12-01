#pragma once

#include <vector>
#include <array>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_set>
#include <RtMidi.h>
#include "keyboard/pianoSound.hpp"

// Input ownership is tracked per MIDI channel/note. UI notes use channel 0.
// The caller synchronizes access and sends the returned transitions to audio.
class NoteState {
public:
    struct Event { int channel; int note; int velocity; }; // zero = note off

    std::vector<Event> setMidi(int channel, int note, int velocity) {
        if (channel < 0 || channel >= 16 || note < 0 || note >= 128 ||
            velocity < 0 || velocity > 127) return {};
        const bool before = held(channel, note);
        midi[channel][note] = velocity != 0;
        const bool after = held(channel, note);
        if (before == after) return {};
        return {{channel, note, after ? velocity : 0}};
    }

    std::vector<Event> setUi(const std::unordered_set<int>& keys) {
        std::vector<Event> events;
        for (int note = 0; note < 128; ++note) {
            const bool before = held(0, note);
            ui[note] = keys.contains(note);
            const bool after = held(0, note);
            if (before != after) events.push_back({0, note, after ? 100 : 0});
        }
        return events;
    }

    // Let go of every note held by MIDI (the keyboard was disconnected).
    // Notes the UI still holds keep sounding.
    std::vector<Event> releaseMidi() {
        std::vector<Event> events;
        for (int channel = 0; channel < 16; ++channel) {
            for (int note = 0; note < 128; ++note) {
                if (!midi[channel][note]) continue;
                midi[channel][note] = false;
                if (!held(channel, note)) events.push_back({channel, note, 0});
            }
        }
        return events;
    }

    std::unordered_set<int> pressedKeys() const {
        std::unordered_set<int> keys;
        for (int channel = 0; channel < 16; ++channel)
            for (int note = 0; note < 128; ++note)
                if (held(channel, note)) keys.insert(note);
        return keys;
    }

private:
    bool held(int channel, int note) const {
        return midi[channel][note] || (channel == 0 && ui[note]);
    }
    std::array<std::array<bool, 128>, 16> midi{};
    std::array<bool, 128> ui{};
};


// The piano: MIDI input, UI input and sound. No port is opened at start;
// MainApp decides which MIDI keyboard to open (see midiDevices.hpp).
// The device functions are called from the main thread only.
class PianoKeyboard {
public:
    PianoKeyboard();
    ~PianoKeyboard();
    PianoKeyboard(const PianoKeyboard&) = delete;
    PianoKeyboard& operator=(const PianoKeyboard&) = delete;

    static void handleMIDI(double deltatime, std::vector<unsigned char> *message, void *userData);
    void setUiPressedKeys(const std::unordered_set<int>& keys);
    std::unordered_set<int> getPressedKeys();

    // ---- MIDI devices ----
    // False if MIDI could not start at all (no MIDI system on this computer).
    bool midiAvailable() const { return midiDevice != nullptr; }
    // The MIDI input ports right now. Plugging a keyboard in or out changes this.
    std::vector<std::string> inputPorts();
    // Open a port by name (closing the current one first). On failure,
    // returns false and lastError() says why.
    bool connect(const std::string& portName);
    // Close the open port and let go of the notes it was holding.
    void disconnect();
    // The open port, "" if none.
    const std::string& connectedPort() const { return openPortName; }
    const std::string& lastError() const { return error; }

private:
    void playEvents(const std::vector<NoteState::Event>& events);

private:
    std::mutex stateMutex;
    NoteState notes;
    std::unique_ptr<RtMidiIn> midiDevice;
    std::string openPortName;
    std::string error;
    PianoSound sound;
};