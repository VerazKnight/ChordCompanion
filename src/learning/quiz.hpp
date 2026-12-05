#pragma once

// quiz.hpp
//
// Chord quizzes. QuizGenerator builds a random progression in a key with the
// same logic as the learner's "what next" ideas: it starts on one of the
// starter chords and each next chord is picked from the ideas for the chord
// before it. Each question also asks for an inversion.
//
// Quiz runs one quiz: it watches the held keys, grades an answer as soon as
// enough different notes are held, waits for all keys to be released, then
// moves on. An answer is correct only if the root, the chord type and the
// inversion (the lowest note) all match.

#include "theory/suggestions.hpp"

#include <chrono>
#include <cstdint>
#include <optional>
#include <random>
#include <string>
#include <unordered_set>
#include <vector>

struct QuizSettings {
    int length = 10;              // number of questions
    bool includeInversions = true;  // false = root position only
    int keyPc = -1;               // -1 = pick a random key
};

struct QuizQuestion {
    ChordRef chord;
    int inversion = 0;  // 0 = root position

    bool operator==(const QuizQuestion&) const = default;
};

struct QuizAnswer {
    QuizQuestion question;
    bool skipped = false;
    bool correct = false;
    std::optional<ChordMatch> played;  // the named chord that was played, if any
    std::string playedLabel;           // what was played: "Cm/Eb", "C (unnamed: +1 +2)"
    double responseSeconds = 0.0;
};

struct QuizResult {
    int keyPc = 0;
    std::vector<QuizAnswer> answers;
    std::chrono::system_clock::time_point startedAt;
    std::chrono::system_clock::time_point finishedAt;

    int correctCount() const;
};

class QuizGenerator {
public:
    struct Generated {
        int keyPc = 0;
        std::vector<QuizQuestion> questions;
    };

    QuizGenerator(const ChordLogic& logic, const Suggestions& suggestions);

    Generated generate(const QuizSettings& settings, std::mt19937& rng) const;

private:
    const ChordLogic& logic;
    const Suggestions& suggestions;
};

class Quiz {
public:
    enum class State {
        Idle,               // no quiz running
        WaitingForRelease,  // a question is ready once all keys are up
        Listening,          // waiting for the player to play the chord
        ShowingAnswer,      // graded; waiting for all keys to be released
        Finished            // all questions answered
    };

    Quiz(const ChordLogic& logic, const QuizGenerator& generator, std::uint32_t seed);

    void start(const QuizSettings& settings);
    // Call once per frame with the held keys and the time in seconds.
    void update(const std::unordered_set<int>& pressedKeys, double now);
    // Give up on the current question (counted as incorrect).
    void skip();
    // Abandon the quiz. Nothing is recorded.
    void stop();

    // The finished quiz, returned once so it is saved exactly once.
    std::optional<QuizResult> takeResult();

    // Grade one attempt. Exposed for tests.
    QuizAnswer grade(const QuizQuestion& question, const std::unordered_set<int>& pressedKeys) const;

    State state() const { return currentState; }
    bool running() const;
    const QuizSettings& settings() const { return quizSettings; }
    int keyPc() const { return key; }
    const std::vector<QuizQuestion>& questions() const { return quizQuestions; }
    const std::vector<QuizAnswer>& answers() const { return quizAnswers; }
    std::size_t currentIndex() const { return index; }
    const QuizQuestion* currentQuestion() const;
    const QuizAnswer* lastAnswer() const;
    int correctCount() const;

private:
    void advance();

    const ChordLogic& logic;
    const QuizGenerator& generator;
    std::mt19937 rng;

    State currentState = State::Idle;
    QuizSettings quizSettings;
    int key = 0;
    std::vector<QuizQuestion> quizQuestions;
    std::vector<QuizAnswer> quizAnswers;
    std::size_t index = 0;
    double questionStart = 0.0;
    std::chrono::system_clock::time_point startedAt;
    std::optional<QuizResult> pendingResult;
};
