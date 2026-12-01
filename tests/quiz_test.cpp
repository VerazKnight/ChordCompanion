// Tests for quiz generation and grading (quiz.hpp).

#include <gtest/gtest.h>

#include "testSupport.hpp"

#include <algorithm>
#include <random>

namespace {

using Keys = std::unordered_set<int>;

TEST(QuizGenerator, SameSeedGivesTheSameQuiz) {
    TestEngine engine;
    std::mt19937 first(42);
    std::mt19937 second(42);
    const auto a = engine.quizGenerator.generate({}, first);
    const auto b = engine.quizGenerator.generate({}, second);
    EXPECT_EQ(a.keyPc, b.keyPc);
    EXPECT_EQ(a.questions, b.questions);
}

TEST(QuizGenerator, EveryStepIsOneOfTheIdeasForTheChordBefore) {
    TestEngine engine;
    for (std::uint32_t seed = 0; seed < 50; ++seed) {
        std::mt19937 rng(seed);
        QuizSettings settings;
        settings.length = 12;
        const auto quiz = engine.quizGenerator.generate(settings, rng);
        ASSERT_EQ(quiz.questions.size(), 12u);

        const auto starters = engine.suggestions.starters(quiz.keyPc);
        EXPECT_TRUE(std::any_of(starters.begin(), starters.end(), [&](const Suggestion& s) {
            return s.chord() == quiz.questions.front().chord;
        }));

        for (std::size_t i = 1; i < quiz.questions.size(); ++i) {
            const auto ideas = engine.suggestions.next(quiz.keyPc, quiz.questions[i - 1].chord);
            EXPECT_TRUE(std::any_of(ideas.begin(), ideas.end(), [&](const Suggestion& s) {
                return s.chord() == quiz.questions[i].chord;
            })) << "seed " << seed << ", question " << i;
        }
        for (const QuizQuestion& q : quiz.questions) {
            EXPECT_GE(q.inversion, 0);
            EXPECT_LT(q.inversion, static_cast<int>(engine.logic.chordSize(q.chord.typeIndex)));
        }
    }
}

TEST(QuizGenerator, SettingsChooseTheKeyAndRootPositionOnly) {
    TestEngine engine;
    std::mt19937 rng(7);
    QuizSettings settings;
    settings.keyPc = 3;
    settings.includeInversions = false;
    const auto quiz = engine.quizGenerator.generate(settings, rng);
    EXPECT_EQ(quiz.keyPc, 3);
    for (const QuizQuestion& q : quiz.questions) {
        EXPECT_EQ(q.inversion, 0);
    }
}

TEST(QuizGrading, RightChordRightInversionIsCorrect) {
    TestEngine engine;
    const QuizQuestion cFirstInversion{{0, engine.major()}, 1};
    EXPECT_TRUE(engine.quiz.grade(cFirstInversion, {64, 67, 72}).correct);  // E G C
}

TEST(QuizGrading, WrongInversionIsIncorrect) {
    TestEngine engine;
    const QuizQuestion cFirstInversion{{0, engine.major()}, 1};
    const QuizAnswer answer = engine.quiz.grade(cFirstInversion, {60, 64, 67});  // root position
    EXPECT_FALSE(answer.correct);
    ASSERT_TRUE(answer.played);
    EXPECT_EQ(answer.played->chord(), cFirstInversion.chord);
    EXPECT_EQ(answer.played->inversion, 0);
}

TEST(QuizGrading, AnyReadingOfASymmetricChordCounts) {
    TestEngine engine;
    // C E G# is C aug in root position and also E aug in 2nd inversion.
    const QuizQuestion eAugSecond{{4, engine.augmented()}, 2};
    EXPECT_TRUE(engine.quiz.grade(eAugSecond, {60, 64, 68}).correct);
}

TEST(Quiz, AnswersAreGradedWhenTheChordIsCompleteThenWaitForRelease) {
    TestEngine engine;
    Quiz& quiz = engine.quiz;
    QuizSettings settings;
    settings.length = 2;
    quiz.start(settings);
    ASSERT_EQ(quiz.state(), Quiz::State::WaitingForRelease);

    quiz.update({}, 0.0);
    ASSERT_EQ(quiz.state(), Quiz::State::Listening);

    // Play the asked-for chord one note at a time.
    const QuizQuestion first = *quiz.currentQuestion();
    const std::vector<int> notes = engine.logic.chordNotes(first.chord, first.inversion);
    Keys held;
    for (std::size_t i = 0; i + 1 < notes.size(); ++i) {
        held.insert(notes[i]);
        quiz.update(held, 1.0);
        EXPECT_EQ(quiz.state(), Quiz::State::Listening);  // not complete yet
    }
    held.insert(notes.back());
    quiz.update(held, 2.5);
    ASSERT_EQ(quiz.state(), Quiz::State::ShowingAnswer);
    ASSERT_EQ(quiz.answers().size(), 1u);
    EXPECT_TRUE(quiz.answers()[0].correct);
    EXPECT_DOUBLE_EQ(quiz.answers()[0].responseSeconds, 2.5);

    // Still holding: no new question yet. Releasing moves on.
    quiz.update(held, 3.0);
    EXPECT_EQ(quiz.currentIndex(), 0u);
    quiz.update({}, 3.5);
    EXPECT_EQ(quiz.currentIndex(), 1u);
    EXPECT_EQ(quiz.state(), Quiz::State::Listening);

    // Skipping the last question finishes the quiz and gives a result once.
    quiz.skip();
    EXPECT_EQ(quiz.state(), Quiz::State::Finished);
    const auto result = quiz.takeResult();
    ASSERT_TRUE(result);
    EXPECT_EQ(result->answers.size(), 2u);
    EXPECT_EQ(result->correctCount(), 1);
    EXPECT_TRUE(result->answers[1].skipped);
    EXPECT_FALSE(quiz.takeResult());
}

TEST(Quiz, StoppingRecordsNothing) {
    TestEngine engine;
    engine.quiz.start({});
    engine.quiz.update({}, 0.0);
    engine.quiz.skip();
    engine.quiz.stop();
    EXPECT_EQ(engine.quiz.state(), Quiz::State::Idle);
    EXPECT_FALSE(engine.quiz.takeResult());
}

}  // namespace
