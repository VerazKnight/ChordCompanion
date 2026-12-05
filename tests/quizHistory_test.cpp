// Tests for quiz_history.db (quizHistory.hpp), using an in-memory database.

#include <gtest/gtest.h>

#include "storage/quizHistory.hpp"
#include "testSupport.hpp"

#include <filesystem>
#include <random>

namespace {

QuizAnswer answer(ChordRef chord, int inversion, bool correct) {
    QuizAnswer a;
    a.question = {chord, inversion};
    a.correct = correct;
    a.playedLabel = correct ? "right" : "wrong";
    a.responseSeconds = 1.5;
    return a;
}

TEST(QuizHistory, RecordedQuizzesShowUpInTheReport) {
    TestEngine engine;
    QuizHistory history(":memory:");
    const int major = engine.major();
    const int minor = engine.minor();

    QuizResult result;
    result.keyPc = 3;  // Eb major
    result.startedAt = std::chrono::system_clock::now();
    result.finishedAt = result.startedAt;
    result.answers = {
        answer({3, major}, 0, true),
        answer({3, major}, 1, false),
        answer({5, minor}, 0, true),
        answer({3, major}, 1, false),
    };
    EXPECT_GT(history.record(result, engine.logic), 0);

    const ProgressReport report = history.report(engine.logic);
    EXPECT_EQ(report.sessions, 1);
    EXPECT_EQ(report.answers, 4);
    EXPECT_EQ(report.correct, 2);

    ASSERT_EQ(report.recent.size(), 1u);
    EXPECT_EQ(report.recent[0].keyName, "Eb major");
    EXPECT_EQ(report.recent[0].correct, 2);

    ASSERT_EQ(report.byChordType.size(), 2u);
    EXPECT_EQ(report.byChordType[0].label, "Major");
    EXPECT_EQ(report.byChordType[0].attempts, 3);
    EXPECT_EQ(report.byChordType[0].correct, 1);

    ASSERT_EQ(report.byInversion.size(), 2u);
    EXPECT_EQ(report.byInversion[1].label, "1st inversion");
    EXPECT_EQ(report.byInversion[1].correct, 0);

    // Eb major in 1st inversion was missed twice, spelled as in the quiz.
    ASSERT_EQ(report.mostMissed.size(), 1u);
    EXPECT_EQ(report.mostMissed[0].label, "Eb/G");
    EXPECT_EQ(report.mostMissed[0].attempts, 2);
}

TEST(QuizHistory, EmptyHistoryHasAnEmptyReport) {
    TestEngine engine;
    QuizHistory history(":memory:");
    const ProgressReport report = history.report(engine.logic);
    EXPECT_EQ(report.sessions, 0);
    EXPECT_EQ(report.answers, 0);
    EXPECT_TRUE(report.recent.empty());
}

TEST(QuizHistory, HistoryIsKeptInTheFileBetweenRuns) {
    TestEngine engine;
    const auto path = std::filesystem::temp_directory_path() /
                      ("quiz_history_test_" + std::to_string(std::random_device{}()) + ".db");
    QuizResult result;
    result.keyPc = 0;
    result.answers = {answer({0, engine.major()}, 0, true)};
    {
        QuizHistory history(path.string());
        history.record(result, engine.logic);
    }
    {
        QuizHistory history(path.string());  // schema already there: no error
        history.record(result, engine.logic);
        EXPECT_EQ(history.report(engine.logic).sessions, 2);
    }
    std::filesystem::remove(path);
}

}  // namespace
