#include "theory/suggestions.hpp"

#include "theory/pitch.hpp"

using Pitch::pitchClass;

Suggestions::Suggestions(const KeyAnalysis& keyAnalysis) : keys(keyAnalysis) {}

Suggestion Suggestions::suggestionFor(int keyPc, int degree, const std::string& reason) const {
    const ChordRef chord = keys.chordAt(keyPc, degree);
    return Suggestion{chord.rootPc, chord.typeIndex, reason};
}

std::vector<Suggestion> Suggestions::starters(int keyPc) const {
    return {
        suggestionFor(keyPc, 0, "A friendly place to start"),
        suggestionFor(keyPc, 4, "Bright and open"),
        suggestionFor(keyPc, 5, "Soft and a little sad"),
        suggestionFor(keyPc, 3, "Warm, used in many songs"),
    };
}

std::vector<Suggestion> Suggestions::next(int keyPc, ChordRef last) const {
    std::vector<Suggestion> result;
    const int degree = keys.degreeIndex(keyPc, last);

    if (degree >= 0) {
        // Each row: the chord to suggest (degree in the key) and why.
        struct Next {
            int degree;
            const char* reason;
        };
        static const std::vector<std::vector<Next>> table = {
            /* I    */ {{3, "Classic next step in this key"},
                        {1, "Softer mood, often leads to the V chord"},
                        {2, "Gentle, still in the key"},
                        {4, "Go to the tense chord"}},
            /* ii   */ {{4, "The classic move: ii leads to V"},
                        {3, "Smooth and open"},
                        {5, "Soft and a little sad"},
                        {0, "Go back home"}},
            /* iii  */ {{5, "A natural flow downward"},
                        {3, "Lift to a brighter chord"},
                        {1, "A gentle step down"},
                        {0, "Go back home"}},
            /* IV   */ {{4, "Build tension"},
                        {0, "Relax back home"},
                        {1, "Soft, leads to the V chord"},
                        {5, "A softer landing"}},
            /* V    */ {{0, "Resolve home: the strongest ending"},
                        {5, "A surprise, softer landing"},
                        {3, "Step back, keep it open"},
                        {2, "Gentle, still in the key"}},
            /* vi   */ {{3, "Very common: vi then IV"},
                        {1, "Soft, leads to the V chord"},
                        {4, "Build tension"},
                        {0, "Brighten and go home"}},
            /* vii  */ {{0, "Resolves strongly home"},
                        {2, "Gentle, still in the key"},
                        {5, "Soft and a little sad"},
                        {4, "Build tension"}},
        };
        for (const Next& n : table[static_cast<std::size_t>(degree)]) {
            result.push_back(suggestionFor(keyPc, n.degree, n.reason));
        }
        return result;
    }

    // The last chord is outside the key.
    const int target = bridgeTarget(keyPc, last);
    if (target >= 0) {
        result.push_back(suggestionFor(keyPc, target, "It leads naturally here"));
    }
    const int fallback[3] = {0, 4, 3};
    const char* reasons[3] = {"Go back home", "Build tension", "Classic next step in this key"};
    for (int i = 0; i < 3 && result.size() < 4; ++i) {
        if (fallback[i] != target) {
            result.push_back(suggestionFor(keyPc, fallback[i], reasons[i]));
        }
    }
    return result;
}

int Suggestions::bridgeTarget(int keyPc, ChordRef chord) const {
    if (!keys.isMajorQuality(chord.typeIndex) || keys.isDiatonic(keyPc, chord)) {
        return -1;
    }
    // The target is a fourth above. It must be the key's major or minor
    // chord on that note (a perfect fifth, so not the diminished one).
    const int targetRoot = pitchClass(chord.rootPc + 5);
    for (int degree = 0; degree < 7; ++degree) {
        const ChordRef target = keys.chordAt(keyPc, degree);
        if (target.rootPc != targetRoot) continue;
        const std::uint16_t mask = keys.logic().library().at(target.typeIndex).mask;
        return (mask & (1u << 7)) != 0 ? degree : -1;
    }
    return -1;
}

std::string Suggestions::bridgeMessage(int keyPc, ChordRef chord) const {
    if (keys.isDiatonic(keyPc, chord)) return "";

    const ChordLogic& logic = keys.logic();
    const int target = bridgeTarget(keyPc, chord);
    if (target >= 0) {
        return ChordLogic::noteName(chord.rootPc) +
               " isn't in this key, but it's a common bridge move. It leads naturally to " +
               logic.chordSymbol(keys.chordAt(keyPc, target)) + ".";
    }
    return logic.chordSymbol(chord) +
           " isn't in this key. That is fine, it adds color. Going back to " +
           logic.chordSymbol(keys.chordAt(keyPc, 0)) + " will feel like home.";
}

std::string Suggestions::feedback(const std::vector<Suggestion>& shown, int keyPc,
                                  ChordRef played) const {
    const std::string name = keys.logic().chordName(played);
    for (std::size_t i = 0; i < shown.size(); ++i) {
        if (shown[i].chord() == played) {
            return "Nice! " + name + " was idea " + std::to_string(i + 1) + ". You are getting it!";
        }
    }
    if (keyPc >= 0 && keys.isDiatonic(keyPc, played)) {
        return "Oh, " + name + "! Not on the list, but it fits the key. Love the detour.";
    }
    if (keyPc >= 0) {
        return "Ooh, " + name + " steps outside the key. Bold! That adds color, keep going.";
    }
    return name + " is a fine choice. Play on!";
}

int Suggestions::ideasKeyFor(int keyPc, ChordRef last) const {
    if (keyPc >= 0 && keys.isDiatonic(keyPc, last)) {
        return keyPc;
    }
    // Start fresh from the chord itself.
    const std::uint16_t mask = keys.logic().library().at(last.typeIndex).mask;
    const bool minorThird = (mask & (1u << 3)) != 0;
    const bool perfectFifth = (mask & (1u << 7)) != 0;
    const bool flatFifth = (mask & (1u << 6)) != 0;
    if (minorThird && perfectFifth) {
        return pitchClass(last.rootPc + 3);  // minor: the vi chord of its relative major
    }
    if (minorThird && flatFifth) {
        return pitchClass(last.rootPc + 1);  // diminished: the vii chord, leads up a semitone
    }
    return pitchClass(last.rootPc);          // major (and others): home
}
