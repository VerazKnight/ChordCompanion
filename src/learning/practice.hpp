#pragma once

// practice.hpp
//
// Practice chords: the player picks a chord and inversion with a "Show"
// button, then plays. The answer is always friendly: cheer when it is right,
// a small tip when only the inversion is off, and no fuss when the player
// goes somewhere else.

#include "theory/chordLogic.hpp"

#include <string>

enum class PracticeResult { Correct, WrongInversion, DifferentChord };

struct PracticeOutcome {
    PracticeResult result = PracticeResult::DifferentChord;
    std::string message;
};

// How a played chord compares to the practice chord.
PracticeOutcome judgePractice(const ChordLogic& logic, ChordRef target, int targetInversion,
                              const ChordMatch& played);
