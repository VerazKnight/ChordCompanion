#pragma once

// pitch.hpp
//
// Pitch classes and note names. A pitch class is a note without its octave
// (C = 0, Db = 1, ... B = 11). Every pitch class has one fixed name, chosen
// by its semitone count alone: flats for the black keys, except F#.
//
// No ImGui, GLFW or SQLite here, so everything is unit testable.

#include <string>

namespace Pitch {

// The pitch class of any MIDI note or interval. Negative values wrap.
int pitchClass(int note);

// C Db D Eb E F F# G Ab A Bb B
std::string noteName(int pitchClass);

// MIDI note name with octave. Middle C (60) is C4.
std::string midiNoteName(int midiNote);

// "Eb major"
std::string keyName(int keyPc);

}  // namespace Pitch
