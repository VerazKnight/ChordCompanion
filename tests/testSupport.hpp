#pragma once

// Shared helpers for tests that need chord data. The chord library comes
// from a throwaway in-memory chords.db, seeded from the same embedded
// resources/chords.sql the app uses, so tests exercise the real data.

#include "storage/chordDatabase.hpp"
#include "learning/chordEngine.hpp"

#include <string>

inline ChordLibrary builtinChords() {
    ChordDatabase database(":memory:");
    return database.load();
}

// Index of a chord type by suffix ("" = major, "m" = minor, ...).
inline int typeOf(const ChordLogic& logic, const std::string& suffix) {
    return logic.library().indexOfSuffix(suffix);
}

// A full engine with a fixed quiz seed, so quizzes are repeatable.
struct TestEngine : ChordEngine {
    TestEngine() : ChordEngine(builtinChords(), 1234u) {}

    int major() const { return typeOf(logic, ""); }
    int minor() const { return typeOf(logic, "m"); }
    int diminished() const { return typeOf(logic, "dim"); }
    int augmented() const { return typeOf(logic, "aug"); }
};
