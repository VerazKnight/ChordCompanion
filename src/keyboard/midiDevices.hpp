#pragma once

// midiDevices.hpp
//
// Which MIDI keyboard to listen to. MidiDeviceChooser holds the rules; it
// never talks to RtMidi, so it can be tested with plain lists of port names.
//
//   * Exactly one keyboard plugged in: connect to it by itself.
//   * More than one: wait for the player to choose in the UI.
//   * The chosen keyboard is remembered. If it is unplugged and plugged
//     back in, it reconnects by itself.
//   * The open keyboard disappears: disconnect (its held notes are released).
//   * The player pressed Disconnect: stay disconnected until they choose.
//
// Loopback ports such as Linux's "Midi Through" are listed so they can be
// chosen, but never count as a keyboard for connecting by itself.

#include <set>
#include <string>
#include <vector>

namespace MidiDevices {

// A loopback port that is always present, not a real keyboard.
bool isVirtualPort(const std::string& portName);

// The name without the numbers ALSA adds (" 20:0"), which can change when a
// keyboard is plugged in again.
std::string stableName(const std::string& portName);

// A short name for the UI: "Digital Piano:Digital Piano MIDI 1 20:0"
// becomes "Digital Piano MIDI 1".
std::string displayName(const std::string& portName);

}  // namespace MidiDevices

// What the UI shows in the MIDI box.
struct MidiStatus {
    std::vector<std::string> ports;  // input ports right now (full names)
    std::string connected;           // the open port, "" if none
    std::string error;               // the last problem, "" if none
    bool available = true;           // false: MIDI could not start at all
};

// What the player asked for in the MIDI box.
struct MidiRequest {
    bool disconnect = false;
    std::string port;  // the port to connect to (when not disconnecting)
};

class MidiDeviceChooser {
public:
    enum class Action { None, Connect, Disconnect };

    struct Decision {
        Action action = Action::None;
        std::string port;  // the port to connect to
    };

    // ports: the input ports right now. connected: the open port ("" if none).
    Decision decide(const std::vector<std::string>& ports, const std::string& connected);

    // The player picked a port.
    void choose(const std::string& port);
    // The player pressed Disconnect.
    void disconnectRequested();
    // Opening this port failed: do not try it again until the ports change.
    void connectFailed(const std::string& port);

    const std::string& preferred() const { return preferredPort; }

private:
    std::string findStable(const std::vector<std::string>& ports, const std::string& stable) const;

    std::string preferredPort;  // stable name of the player's choice, "" if none
    bool stayDisconnected = false;
    std::vector<std::string> lastPorts;
    std::set<std::string> failed;  // stable names that failed to open
};
