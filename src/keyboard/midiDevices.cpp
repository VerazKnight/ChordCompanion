#include "keyboard/midiDevices.hpp"

#include <algorithm>
#include <cctype>

namespace MidiDevices {

bool isVirtualPort(const std::string& portName) {
    return portName.find("Midi Through") != std::string::npos;
}

std::string stableName(const std::string& portName) {
    // ALSA names end in " client:port", e.g. " 20:0". Walk back over it.
    std::size_t i = portName.size();
    auto skipDigits = [&]() {
        const std::size_t start = i;
        while (i > 0 && std::isdigit(static_cast<unsigned char>(portName[i - 1]))) --i;
        return i < start;
    };
    if (!skipDigits() || i == 0 || portName[i - 1] != ':') return portName;
    --i;
    if (!skipDigits() || i == 0 || portName[i - 1] != ' ') return portName;
    return portName.substr(0, i - 1);
}

std::string displayName(const std::string& portName) {
    std::string name = stableName(portName);
    // ALSA: "Client:Port". The port name is usually the useful part.
    const std::size_t colon = name.find(':');
    if (colon != std::string::npos && colon + 1 < name.size()) {
        name = name.substr(colon + 1);
    }
    return name;
}

}  // namespace MidiDevices

std::string MidiDeviceChooser::findStable(const std::vector<std::string>& ports,
                                          const std::string& stable) const {
    for (const std::string& port : ports) {
        if (MidiDevices::stableName(port) == stable) return port;
    }
    return "";
}

MidiDeviceChooser::Decision MidiDeviceChooser::decide(const std::vector<std::string>& ports,
                                                      const std::string& connected) {
    if (ports != lastPorts) {
        lastPorts = ports;
        failed.clear();  // something was plugged in or out: worth trying again
    }
    auto usable = [this](const std::string& port) {
        return !port.empty() && failed.count(MidiDevices::stableName(port)) == 0;
    };

    if (!connected.empty()) {
        // The open keyboard was unplugged.
        if (std::find(ports.begin(), ports.end(), connected) == ports.end()) {
            return {Action::Disconnect, ""};
        }
        // The player chose a different keyboard, and it is here.
        if (!preferredPort.empty() && MidiDevices::stableName(connected) != preferredPort) {
            const std::string port = findStable(ports, preferredPort);
            if (usable(port)) return {Action::Connect, port};
        }
        return {};
    }

    if (stayDisconnected) return {};

    // The chosen keyboard is here (again).
    if (!preferredPort.empty()) {
        const std::string port = findStable(ports, preferredPort);
        if (usable(port)) return {Action::Connect, port};
    }

    // Exactly one real keyboard: connect by itself.
    std::vector<std::string> keyboards;
    for (const std::string& port : ports) {
        if (!MidiDevices::isVirtualPort(port)) keyboards.push_back(port);
    }
    if (keyboards.size() == 1 && usable(keyboards.front())) {
        return {Action::Connect, keyboards.front()};
    }
    return {};
}

void MidiDeviceChooser::choose(const std::string& port) {
    preferredPort = MidiDevices::stableName(port);
    stayDisconnected = false;
    failed.erase(preferredPort);  // the player asked: try it even if it failed before
}

void MidiDeviceChooser::disconnectRequested() {
    preferredPort.clear();
    stayDisconnected = true;
}

void MidiDeviceChooser::connectFailed(const std::string& port) {
    failed.insert(MidiDevices::stableName(port));
}
