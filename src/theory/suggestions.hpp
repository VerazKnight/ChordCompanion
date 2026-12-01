#pragma once

// suggestions.hpp
//
// Ideas for which chord could come next. The learner screen shows these
// after a pause, and the quiz uses the same logic to build progressions that
// sound like real songs.

#include "theory/keyAnalysis.hpp"

#include <cstdint>

#include <string>
#include <vector>

struct Suggestion {
    int rootPc = 0;
    int typeIndex = 0;
    std::string reason;

    ChordRef chord() const { return {rootPc, typeIndex}; }
};

class Suggestions {
public:
    explicit Suggestions(const KeyAnalysis& keys);

    // Four friendly chords to start with in a key (C major by default).
    std::vector<Suggestion> starters(int keyPc = 0) const;

    // Up to four chords that could come after `last` in a key.
    std::vector<Suggestion> next(int keyPc, ChordRef last) const;

    // If `chord` is a major chord outside the key whose target (a fourth
    // above) is in the key, it works as a bridge to that target. Returns the
    // target's degree (0-6), or -1. Example: in C major, D leads to G.
    int bridgeTarget(int keyPc, ChordRef chord) const;

    // A short sentence about a chord outside the key, or "" if it is in the key.
    std::string bridgeMessage(int keyPc, ChordRef chord) const;

    // A friendly reply when a chord is played while ideas were showing.
    // keyPc is the key before the chord was played (-1 if none).
    std::string feedback(const std::vector<Suggestion>& shown, int keyPc, ChordRef played) const;

    // The key the ideas after `last` are given in. In the key: that key.
    // Outside it, start fresh from the chord: a major chord is "home", a
    // minor chord is the vi of its relative major, a diminished chord is the
    // vii of the key a semitone up.
    int ideasKeyFor(int keyPc, ChordRef last) const;

private:
    Suggestion suggestionFor(int keyPc, int degree, const std::string& reason) const;

    const KeyAnalysis& keys;
};
