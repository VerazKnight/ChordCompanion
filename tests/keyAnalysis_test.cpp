// Tests for keys (keyAnalysis.hpp) and "what next" ideas (suggestions.hpp).

#include <gtest/gtest.h>

#include "testSupport.hpp"

namespace {

const TestEngine& engine() {
    static const TestEngine instance;
    return instance;
}

constexpr int C = 0;
constexpr int D = 2;
constexpr int E = 4;
constexpr int F = 5;
constexpr int G = 7;
constexpr int A = 9;
constexpr int B = 11;

TEST(KeyAnalysis, EachDegreeHasTheRightTriad) {
    const auto& keys = engine().keys;
    EXPECT_EQ(keys.chordAt(C, 0), (ChordRef{C, engine().major()}));       // I   C
    EXPECT_EQ(keys.chordAt(C, 1), (ChordRef{D, engine().minor()}));       // ii  Dm
    EXPECT_EQ(keys.chordAt(C, 6), (ChordRef{B, engine().diminished()}));  // vii Bdim
    EXPECT_EQ(keys.chordAt(G, 4), (ChordRef{D, engine().major()}));       // V of G is D
}

TEST(KeyAnalysis, DiatonicMeansEveryNoteIsInTheKey) {
    const auto& keys = engine().keys;
    EXPECT_TRUE(keys.isDiatonic(C, {A, engine().minor()}));
    EXPECT_FALSE(keys.isDiatonic(C, {D, engine().major()}));     // F# is not in C major
    EXPECT_FALSE(keys.isDiatonic(C, {C, engine().augmented()})); // G# is not either
    EXPECT_EQ(keys.degreeIndex(C, {F, engine().major()}), 3);
}

TEST(KeyAnalysis, KeyNamesUseTheFixedNoteNames) {
    EXPECT_EQ(KeyAnalysis::keyName(3), "Eb major");
    EXPECT_EQ(KeyAnalysis::keyName(6), "F# major");
}

TEST(Suggestions, AfterTheHomeChordComeTheClassicMoves) {
    const auto ideas = engine().suggestions.next(C, {C, engine().major()});
    ASSERT_EQ(ideas.size(), 4u);
    EXPECT_EQ(ideas[0].chord(), (ChordRef{F, engine().major()}));  // IV
    EXPECT_EQ(ideas[1].chord(), (ChordRef{D, engine().minor()}));  // ii
    EXPECT_EQ(ideas[2].chord(), (ChordRef{E, engine().minor()}));  // iii
    EXPECT_EQ(ideas[3].chord(), (ChordRef{G, engine().major()}));  // V
}

TEST(Suggestions, OutsideChordBridgesToItsTarget) {
    // D major is not in C major but leads to G (a fourth above).
    const ChordRef dMajor{D, engine().major()};
    EXPECT_EQ(engine().suggestions.bridgeTarget(C, dMajor), 4);
    const auto ideas = engine().suggestions.next(C, dMajor);
    ASSERT_FALSE(ideas.empty());
    EXPECT_EQ(ideas.front().chord(), (ChordRef{G, engine().major()}));
    EXPECT_NE(engine().suggestions.bridgeMessage(C, dMajor).find("leads naturally to G"),
              std::string::npos);
}

TEST(Suggestions, StartersAreInTheRequestedKey) {
    const auto starters = engine().suggestions.starters(3);  // Eb major
    ASSERT_EQ(starters.size(), 4u);
    for (const Suggestion& s : starters) {
        EXPECT_TRUE(engine().keys.isDiatonic(3, s.chord()));
    }
}

TEST(Suggestions, FeedbackNamesTheIdeaThatWasPlayed) {
    const auto ideas = engine().suggestions.next(C, {C, engine().major()});
    const std::string reply = engine().suggestions.feedback(ideas, C, {G, engine().major()});
    EXPECT_EQ(reply, "Nice! G Major was idea 4. You are getting it!");
}

TEST(Suggestions, IdeasStartFreshFromAChordOutsideTheKey) {
    const auto& s = engine().suggestions;
    EXPECT_EQ(s.ideasKeyFor(C, {F, engine().major()}), C);            // in the key
    EXPECT_EQ(s.ideasKeyFor(C, {D, engine().major()}), D);            // major: its own key
    EXPECT_EQ(s.ideasKeyFor(C, {B, engine().minor()}), D);            // Bm is vi of D major
    EXPECT_EQ(s.ideasKeyFor(C, {1, engine().diminished()}), D);       // Dbdim is vii of D major
}

}  // namespace
