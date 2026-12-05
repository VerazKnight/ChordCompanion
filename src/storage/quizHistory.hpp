#pragma once

// quizHistory.hpp
//
// quiz_history.db: every finished quiz and every answer in it, kept in its
// own SQLite file so progress can be tracked over time (which chords and
// inversions are missed most, and how scores change).
//
// Chord types are stored by suffix ("", "m", "dim", ...), the stable key in
// chords.db, so history stays readable if chord types are added or reordered.
// Use ":memory:" as the path for a throwaway database (tests).

#include "learning/quiz.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace SQLite {
class Database;
}

struct QuizSessionSummary {
    std::int64_t id = 0;
    std::string finishedAt;  // "2026-11-30 18:04:12" (UTC)
    std::string keyName;     // "Eb major"
    int questions = 0;
    int correct = 0;
};

struct AccuracyRow {
    std::string label;  // "Minor", "1st inversion", "Eb/G"
    int attempts = 0;
    int correct = 0;

    double accuracy() const { return attempts > 0 ? static_cast<double>(correct) / attempts : 0.0; }
};

struct ProgressReport {
    int sessions = 0;
    int answers = 0;
    int correct = 0;
    std::vector<QuizSessionSummary> recent;  // newest first
    std::vector<AccuracyRow> byChordType;
    std::vector<AccuracyRow> byInversion;
    std::vector<AccuracyRow> mostMissed;     // chords (with inversion) missed most
};

class QuizHistory {
public:
    static constexpr int SCHEMA_VERSION = 1;

    explicit QuizHistory(const std::string& path);
    ~QuizHistory();
    QuizHistory(const QuizHistory&) = delete;
    QuizHistory& operator=(const QuizHistory&) = delete;

    // Save a finished quiz. Returns the new session id.
    std::int64_t record(const QuizResult& result, const ChordLogic& logic);

    ProgressReport report(const ChordLogic& logic, int recentLimit = 5, int missedLimit = 5) const;

private:
    void migrate();

    std::unique_ptr<SQLite::Database> db;
};
