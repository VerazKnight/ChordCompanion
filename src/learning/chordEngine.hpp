#pragma once

// chordEngine.hpp
//
// Everything about chords in one place, wired together in the right order:
// the detector (ChordLogic), keys, suggestions, the free-play session and
// the quiz. MainApp owns one; the UI draws it; tests can build one from an
// in-memory chords.db.

#include "theory/chordLogic.hpp"
#include "learning/chordSession.hpp"
#include "theory/keyAnalysis.hpp"
#include "learning/quiz.hpp"
#include "theory/suggestions.hpp"

#include <cstdint>
#include <random>

struct ChordEngine {
    explicit ChordEngine(ChordLibrary library, std::uint32_t quizSeed = std::random_device{}())
        : logic(std::move(library)),
          keys(logic),
          suggestions(keys),
          session(logic, keys, suggestions),
          quizGenerator(logic, suggestions),
          quiz(logic, quizGenerator, quizSeed) {}

    ChordEngine(const ChordEngine&) = delete;
    ChordEngine& operator=(const ChordEngine&) = delete;

    // Declaration order is construction order: later members refer to
    // earlier ones.
    ChordLogic logic;
    KeyAnalysis keys;
    Suggestions suggestions;
    ChordSession session;
    QuizGenerator quizGenerator;
    Quiz quiz;
};
