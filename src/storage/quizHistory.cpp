#include "storage/quizHistory.hpp"

#include "theory/pitch.hpp"

#include <SQLiteCpp/SQLiteCpp.h>

#include <stdexcept>

namespace {

std::int64_t unixSeconds(std::chrono::system_clock::time_point time) {
    return std::chrono::duration_cast<std::chrono::seconds>(time.time_since_epoch()).count();
}

const char* const SCHEMA_V1 = R"sql(
CREATE TABLE IF NOT EXISTS quiz_sessions (
    id             INTEGER PRIMARY KEY,
    started_at     TEXT    NOT NULL,  -- UTC, "YYYY-MM-DD HH:MM:SS"
    finished_at    TEXT    NOT NULL,
    key_pc         INTEGER NOT NULL,  -- 0 = C ... 11 = B
    key_name       TEXT    NOT NULL,  -- "Eb major"
    question_count INTEGER NOT NULL,
    correct_count  INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS quiz_answers (
    id                 INTEGER PRIMARY KEY,
    session_id         INTEGER NOT NULL REFERENCES quiz_sessions (id) ON DELETE CASCADE,
    position           INTEGER NOT NULL,  -- 0-based question number
    expected_root_pc   INTEGER NOT NULL,
    expected_suffix    TEXT    NOT NULL,  -- chord_types.suffix in chords.db
    expected_inversion INTEGER NOT NULL,  -- 0 = root position
    expected_name      TEXT    NOT NULL,  -- as shown in the quiz: "Eb/G"
    played_root_pc     INTEGER,           -- NULL: skipped or not a named chord
    played_suffix      TEXT,
    played_inversion   INTEGER,
    played_name        TEXT,              -- what was played; NULL if skipped
    correct            INTEGER NOT NULL CHECK (correct IN (0, 1)),
    skipped            INTEGER NOT NULL DEFAULT 0 CHECK (skipped IN (0, 1)),
    response_ms        INTEGER
);

CREATE INDEX IF NOT EXISTS quiz_answers_session  ON quiz_answers (session_id);
CREATE INDEX IF NOT EXISTS quiz_answers_expected ON quiz_answers (expected_suffix, expected_root_pc, expected_inversion);
)sql";

}  // namespace

QuizHistory::QuizHistory(const std::string& path)
    : db(std::make_unique<SQLite::Database>(path, SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE)) {
    db->exec("PRAGMA foreign_keys = ON");
    migrate();
}

QuizHistory::~QuizHistory() = default;

void QuizHistory::migrate() {
    const int version = db->execAndGet("PRAGMA user_version").getInt();
    if (version > SCHEMA_VERSION) {
        throw std::runtime_error("quiz_history.db was made by a newer version of ChordCompanion");
    }
    if (version < 1) {
        SQLite::Transaction transaction(*db);
        db->exec(SCHEMA_V1);
        db->exec("PRAGMA user_version = 1");
        transaction.commit();
    }
    // Future schema changes: add "if (version < 2) { ... }" here.
}

std::int64_t QuizHistory::record(const QuizResult& result, const ChordLogic& logic) {
    const ChordLibrary& library = logic.library();
    SQLite::Transaction transaction(*db);

    SQLite::Statement session(*db,
        "INSERT INTO quiz_sessions "
        "(started_at, finished_at, key_pc, key_name, question_count, correct_count) "
        "VALUES (datetime(?, 'unixepoch'), datetime(?, 'unixepoch'), ?, ?, ?, ?)");
    session.bind(1, unixSeconds(result.startedAt));
    session.bind(2, unixSeconds(result.finishedAt));
    session.bind(3, result.keyPc);
    session.bind(4, Pitch::keyName(result.keyPc));
    session.bind(5, static_cast<int>(result.answers.size()));
    session.bind(6, result.correctCount());
    session.exec();
    const std::int64_t sessionId = db->getLastInsertRowid();

    SQLite::Statement answer(*db,
        "INSERT INTO quiz_answers "
        "(session_id, position, expected_root_pc, expected_suffix, expected_inversion, "
        " expected_name, played_root_pc, played_suffix, played_inversion, played_name, "
        " correct, skipped, response_ms) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)");
    for (std::size_t i = 0; i < result.answers.size(); ++i) {
        const QuizAnswer& a = result.answers[i];
        const QuizQuestion& q = a.question;

        answer.bind(1, sessionId);
        answer.bind(2, static_cast<int>(i));
        answer.bind(3, q.chord.rootPc);
        answer.bind(4, library.at(q.chord.typeIndex).suffix);
        answer.bind(5, q.inversion);
        answer.bind(6, logic.chordSymbol(q.chord, q.inversion));
        if (a.played) {
            answer.bind(7, a.played->root);
            answer.bind(8, a.played->suffix);
            answer.bind(9, a.played->inversion);
        } else {
            answer.bind(7);
            answer.bind(8);
            answer.bind(9);
        }
        if (a.skipped) {
            answer.bind(10);
        } else {
            answer.bind(10, a.playedLabel);
        }
        answer.bind(11, a.correct ? 1 : 0);
        answer.bind(12, a.skipped ? 1 : 0);
        if (a.skipped) {
            answer.bind(13);
        } else {
            answer.bind(13, static_cast<std::int64_t>(a.responseSeconds * 1000.0));
        }
        answer.exec();
        answer.reset();
        answer.clearBindings();
    }

    transaction.commit();
    return sessionId;
}

ProgressReport QuizHistory::report(const ChordLogic& logic, int recentLimit, int missedLimit) const {
    ProgressReport report;

    {
        SQLite::Statement totals(*db,
            "SELECT (SELECT COUNT(*) FROM quiz_sessions), COUNT(*), COALESCE(SUM(correct), 0) "
            "FROM quiz_answers");
        if (totals.executeStep()) {
            report.sessions = totals.getColumn(0).getInt();
            report.answers = totals.getColumn(1).getInt();
            report.correct = totals.getColumn(2).getInt();
        }
    }

    {
        SQLite::Statement recent(*db,
            "SELECT id, finished_at, key_name, question_count, correct_count "
            "FROM quiz_sessions ORDER BY finished_at DESC, id DESC LIMIT ?");
        recent.bind(1, recentLimit);
        while (recent.executeStep()) {
            QuizSessionSummary s;
            s.id = recent.getColumn(0).getInt64();
            s.finishedAt = recent.getColumn(1).getString();
            s.keyName = recent.getColumn(2).getString();
            s.questions = recent.getColumn(3).getInt();
            s.correct = recent.getColumn(4).getInt();
            report.recent.push_back(std::move(s));
        }
    }

    {
        SQLite::Statement byType(*db,
            "SELECT expected_suffix, COUNT(*), SUM(correct) FROM quiz_answers "
            "GROUP BY expected_suffix ORDER BY COUNT(*) DESC");
        const ChordLibrary& library = logic.library();
        while (byType.executeStep()) {
            const std::string suffix = byType.getColumn(0).getString();
            const int typeIndex = library.indexOfSuffix(suffix);
            AccuracyRow row;
            row.label = typeIndex >= 0 ? library.at(typeIndex).name : "\"" + suffix + "\"";
            row.attempts = byType.getColumn(1).getInt();
            row.correct = byType.getColumn(2).getInt();
            report.byChordType.push_back(std::move(row));
        }
    }

    {
        SQLite::Statement byInversion(*db,
            "SELECT expected_inversion, COUNT(*), SUM(correct) FROM quiz_answers "
            "GROUP BY expected_inversion ORDER BY expected_inversion");
        while (byInversion.executeStep()) {
            AccuracyRow row;
            row.label = ChordLogic::inversionName(byInversion.getColumn(0).getInt());
            row.attempts = byInversion.getColumn(1).getInt();
            row.correct = byInversion.getColumn(2).getInt();
            report.byInversion.push_back(std::move(row));
        }
    }

    {
        SQLite::Statement missed(*db,
            "SELECT MAX(expected_name), COUNT(*), SUM(correct) FROM quiz_answers "
            "GROUP BY expected_root_pc, expected_suffix, expected_inversion "
            "HAVING SUM(correct) < COUNT(*) "
            "ORDER BY (COUNT(*) - SUM(correct)) DESC, CAST(SUM(correct) AS REAL) / COUNT(*) ASC "
            "LIMIT ?");
        missed.bind(1, missedLimit);
        while (missed.executeStep()) {
            AccuracyRow row;
            row.label = missed.getColumn(0).getString();
            row.attempts = missed.getColumn(1).getInt();
            row.correct = missed.getColumn(2).getInt();
            report.mostMissed.push_back(std::move(row));
        }
    }

    return report;
}
