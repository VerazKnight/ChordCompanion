#include "theory/pitch.hpp"

namespace Pitch {

namespace {

const char* const NOTE_NAMES[12] = {
    "C", "Db", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"
};

}  // namespace

int pitchClass(int note) {
    return ((note % 12) + 12) % 12;
}

std::string noteName(int pc) {
    return NOTE_NAMES[pitchClass(pc)];
}

std::string midiNoteName(int midiNote) {
    // MIDI 60 is middle C (C4).
    const int octave = (midiNote >= 0 ? midiNote / 12 : (midiNote - 11) / 12) - 1;
    return noteName(midiNote) + std::to_string(octave);
}

std::string keyName(int keyPc) {
    return noteName(keyPc) + " major";
}

}  // namespace Pitch
