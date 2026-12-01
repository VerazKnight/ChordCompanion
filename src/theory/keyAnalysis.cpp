#include "theory/keyAnalysis.hpp"

#include "theory/pitch.hpp"

#include <stdexcept>

using Pitch::pitchClass;

namespace {

constexpr int MAJOR_STEPS[7] = {0, 2, 4, 5, 7, 9, 11};

std::uint16_t scaleMask(int keyPc) {
    std::uint16_t mask = 0;
    for (int step : MAJOR_STEPS) {
        mask = static_cast<std::uint16_t>(mask | (1u << pitchClass(keyPc + step)));
    }
    return mask;
}

bool hasInterval(std::uint16_t mask, int semitones) {
    return (mask & (1u << semitones)) != 0;
}

}  // namespace

KeyAnalysis::KeyAnalysis(const ChordLogic& logic) : chordLogic(logic) {
    const ChordLibrary& library = logic.library();
    for (int i = 0; i < 7; ++i) {
        // Stack two thirds from this degree, using only notes of the scale.
        const int root = MAJOR_STEPS[i];
        const int third = MAJOR_STEPS[(i + 2) % 7];
        const int fifth = MAJOR_STEPS[(i + 4) % 7];
        const auto mask = static_cast<std::uint16_t>(
            1u | (1u << pitchClass(third - root)) | (1u << pitchClass(fifth - root)));

        const int typeIndex = library.indexOfMask(mask);
        if (typeIndex < 0) {
            throw std::runtime_error(
                "chords.db is missing a triad that major keys need (intervals 0, " +
                std::to_string(pitchClass(third - root)) + ", " +
                std::to_string(pitchClass(fifth - root)) + ")");
        }

        static const char* const NUMERALS[7] = {"I", "ii", "iii", "IV", "V", "vi", "vii"};
        keyDegrees.push_back({root, typeIndex, NUMERALS[i]});
    }
}

ChordRef KeyAnalysis::chordAt(int keyPc, int degree) const {
    const Degree& d = keyDegrees.at(static_cast<std::size_t>(degree));
    return {pitchClass(keyPc + d.offset), d.typeIndex};
}

int KeyAnalysis::degreeIndex(int keyPc, ChordRef chord) const {
    const std::uint16_t scale = scaleMask(keyPc);
    for (int pc : chordLogic.chordPitchClasses(chord.rootPc, chord.typeIndex)) {
        if (!hasInterval(scale, pc)) return -1;
    }
    for (int i = 0; i < 7; ++i) {
        if (pitchClass(keyPc + MAJOR_STEPS[i]) == pitchClass(chord.rootPc)) return i;
    }
    return -1;
}

bool KeyAnalysis::isDiatonic(int keyPc, ChordRef chord) const {
    return degreeIndex(keyPc, chord) >= 0;
}

bool KeyAnalysis::isMajorQuality(int typeIndex) const {
    const std::uint16_t mask = chordLogic.library().at(typeIndex).mask;
    return hasInterval(mask, 4) && hasInterval(mask, 7) && !hasInterval(mask, 3);
}

bool KeyAnalysis::isMinorQuality(int typeIndex) const {
    const std::uint16_t mask = chordLogic.library().at(typeIndex).mask;
    return hasInterval(mask, 3) && !hasInterval(mask, 4);
}

int KeyAnalysis::detectKey(const std::vector<ChordRef>& history) const {
    if (history.empty()) return -1;

    int bestKey = -1;
    int bestScore = -1;
    for (int key = 0; key < 12; ++key) {
        int score = 0;
        for (const ChordRef& chord : history) {
            if (isDiatonic(key, chord)) score += 10;
        }
        const ChordRef& first = history.front();
        const ChordRef& last = history.back();
        if (degreeIndex(key, first) == 0) score += 3;
        if (degreeIndex(key, last) == 0) score += 2;
        // A song that ends on a minor chord is often in its relative major.
        if (isMinorQuality(last.typeIndex) && pitchClass(last.rootPc + 3) == key) score += 2;

        if (score > bestScore) {
            bestScore = score;
            bestKey = key;
        }
    }
    return bestKey;
}

std::string KeyAnalysis::keyName(int keyPc) {
    return Pitch::keyName(keyPc);
}
