// Tests for choosing a MIDI keyboard (midiDevices.hpp). Port lists are plain
// strings shaped like the ones RtMidi reports on Linux, so no device is needed.

#include <gtest/gtest.h>

#include "keyboard/midiDevices.hpp"

#include <string>
#include <vector>

namespace {

using Action = MidiDeviceChooser::Action;
using Ports = std::vector<std::string>;

const std::string THROUGH = "Midi Through:Midi Through Port-0 14:0";
const std::string PIANO = "Digital Piano:Digital Piano MIDI 1 20:0";
const std::string PIANO_REPLUGGED = "Digital Piano:Digital Piano MIDI 1 24:0";
const std::string SYNTH = "USB Synth:USB Synth MIDI 1 28:0";

TEST(MidiDevices, NamesLoseTheChangingAlsaNumbers) {
    EXPECT_EQ(MidiDevices::stableName(PIANO), "Digital Piano:Digital Piano MIDI 1");
    EXPECT_EQ(MidiDevices::stableName(PIANO), MidiDevices::stableName(PIANO_REPLUGGED));
    EXPECT_EQ(MidiDevices::displayName(PIANO), "Digital Piano MIDI 1");
    // Names without ALSA numbers (Windows, macOS) are left alone.
    EXPECT_EQ(MidiDevices::stableName("Digital Piano 1"), "Digital Piano 1");
    EXPECT_EQ(MidiDevices::displayName("Digital Piano"), "Digital Piano");
}

TEST(MidiDevices, MidiThroughIsALoopbackNotAKeyboard) {
    EXPECT_TRUE(MidiDevices::isVirtualPort(THROUGH));
    EXPECT_FALSE(MidiDevices::isVirtualPort(PIANO));
}

TEST(MidiDeviceChooser, OneKeyboardConnectsByItselfEvenWithMidiThrough) {
    MidiDeviceChooser chooser;
    const auto decision = chooser.decide({THROUGH, PIANO}, "");
    EXPECT_EQ(decision.action, Action::Connect);
    EXPECT_EQ(decision.port, PIANO);
}

TEST(MidiDeviceChooser, OnlyMidiThroughIsNotConnectedByItself) {
    MidiDeviceChooser chooser;
    EXPECT_EQ(chooser.decide({THROUGH}, "").action, Action::None);
    EXPECT_EQ(chooser.decide({}, "").action, Action::None);
}

TEST(MidiDeviceChooser, TwoKeyboardsWaitForThePlayersChoice) {
    MidiDeviceChooser chooser;
    EXPECT_EQ(chooser.decide({THROUGH, PIANO, SYNTH}, "").action, Action::None);

    chooser.choose(SYNTH);
    const auto decision = chooser.decide({THROUGH, PIANO, SYNTH}, "");
    EXPECT_EQ(decision.action, Action::Connect);
    EXPECT_EQ(decision.port, SYNTH);
}

TEST(MidiDeviceChooser, ChoosingAnotherKeyboardSwitchesToIt) {
    MidiDeviceChooser chooser;
    chooser.choose(SYNTH);
    const auto decision = chooser.decide({PIANO, SYNTH}, PIANO);
    EXPECT_EQ(decision.action, Action::Connect);
    EXPECT_EQ(decision.port, SYNTH);

    EXPECT_EQ(chooser.decide({PIANO, SYNTH}, SYNTH).action, Action::None);
}

TEST(MidiDeviceChooser, UnpluggedKeyboardDisconnectsAndReconnectsWhenPluggedBackIn) {
    MidiDeviceChooser chooser;
    chooser.choose(PIANO);

    EXPECT_EQ(chooser.decide({THROUGH, SYNTH}, PIANO).action, Action::Disconnect);
    // The other keyboard is not the player's choice... but it is the only
    // one, so it is used meanwhile.
    EXPECT_EQ(chooser.decide({THROUGH, SYNTH}, "").port, SYNTH);

    // The chosen keyboard comes back with new ALSA numbers: switch back.
    const auto decision = chooser.decide({THROUGH, SYNTH, PIANO_REPLUGGED}, SYNTH);
    EXPECT_EQ(decision.action, Action::Connect);
    EXPECT_EQ(decision.port, PIANO_REPLUGGED);
}

TEST(MidiDeviceChooser, DisconnectStaysDisconnectedUntilTheNextChoice) {
    MidiDeviceChooser chooser;
    chooser.disconnectRequested();
    EXPECT_EQ(chooser.decide({PIANO}, "").action, Action::None);

    chooser.choose(PIANO);
    EXPECT_EQ(chooser.decide({PIANO}, "").action, Action::Connect);
}

TEST(MidiDeviceChooser, AFailedPortIsNotRetriedUntilThePortsChange) {
    MidiDeviceChooser chooser;
    ASSERT_EQ(chooser.decide({PIANO}, "").action, Action::Connect);
    chooser.connectFailed(PIANO);
    EXPECT_EQ(chooser.decide({PIANO}, "").action, Action::None);

    // Replugging changes the port list, so it is worth another try.
    EXPECT_EQ(chooser.decide({PIANO_REPLUGGED}, "").action, Action::Connect);
}

}  // namespace
