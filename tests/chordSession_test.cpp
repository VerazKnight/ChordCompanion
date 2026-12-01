// Tests for the free-play session (chordSession.hpp): history, key and the
// ideas that appear after a pause. Time is passed in, so no waiting.

#include <gtest/gtest.h>

#include "testSupport.hpp"

namespace {

using Keys = std::unordered_set<int>;

TEST(ChordSession, NewChordsGoIntoTheHistoryOnce) {
    TestEngine engine;
    ChordSession& session = engine.session;

    session.update({60, 64, 67}, 0.0);  // C
    session.update({60, 64, 67}, 0.1);  // still C: no new entry
    session.update({}, 0.2);
    session.update({65, 69, 72}, 0.3);  // F

    ASSERT_EQ(session.history().size(), 2u);
    EXPECT_EQ(session.history()[1], (ChordRef{5, engine.major()}));
    ASSERT_TRUE(session.currentChord());
    EXPECT_EQ(session.currentChord()->name, "F");
}

TEST(ChordSession, KeyIsDetectedFromThePlayedChords) {
    TestEngine engine;
    ChordSession& session = engine.session;

    // Bb, Eb, F: key of Bb major. Then Eb with G lowest is Eb/G.
    session.update({58, 62, 65}, 0.0);
    session.update({63, 67, 70}, 0.5);
    session.update({65, 69, 72}, 1.0);
    EXPECT_EQ(session.keyPc(), 10);

    session.update({67, 70, 75}, 1.5);
    EXPECT_EQ(session.analysis().label, "Eb/G");
}

TEST(ChordSession, IdeasAppearAfterAPauseOnlyWhileLearning) {
    TestEngine engine;
    ChordSession& session = engine.session;
    session.setIdleSeconds(5.0);

    session.update({60, 64, 67}, 0.0);
    session.update({60, 64, 67}, 10.0);
    EXPECT_FALSE(session.suggestionsVisible());  // not learning

    session.setLearning(true);
    session.update({60, 64, 67}, 11.0);
    EXPECT_FALSE(session.suggestionsVisible());  // a full pause starts now
    session.update({60, 64, 67}, 16.5);
    ASSERT_TRUE(session.suggestionsVisible());
    EXPECT_TRUE(session.suggestedByPause());
    EXPECT_EQ(session.suggestions().size(), 4u);
}

TEST(ChordSession, PlayingAnIdeaGivesFeedbackAndHidesIdeas) {
    TestEngine engine;
    ChordSession& session = engine.session;
    session.setLearning(true);

    session.update({60, 64, 67}, 0.0);  // C
    session.requestSuggestions();
    session.update({60, 64, 67}, 0.1);
    ASSERT_TRUE(session.suggestionsVisible());
    EXPECT_FALSE(session.suggestedByPause());

    session.update({}, 0.2);
    session.update({65, 69, 72}, 0.3);  // F: idea 1 after C
    EXPECT_FALSE(session.suggestionsVisible());
    EXPECT_EQ(session.feedback(), "Nice! F Major was idea 1. You are getting it!");
}

}  // namespace
