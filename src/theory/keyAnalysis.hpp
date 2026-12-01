#pragma once

// keyAnalysis.hpp
//
// Major keys: the seven chords that belong to a key, whether a chord is in a
// key, and a best guess of the key from the chords played so far.
//
// The chords of each key are found in the chord library by their notes
// (major, minor and diminished triads), so chords.db must contain them.
// A chord counts as "in the key" when all of its notes are in the key's
// scale, so seventh chords added to chords.db work too (G7 is in C major).

#include "theory/chordLogic.hpp"

#include <string>
#include <vector>

class KeyAnalysis {
public:
    struct Degree {
        int offset = 0;     // semitones above the key note
        int typeIndex = 0;  // triad on this degree
        std::string numeral;  // "I", "ii", ... "vii"
    };

    // Throws std::runtime_error if the library lacks a triad a key needs.
    explicit KeyAnalysis(const ChordLogic& logic);

    const std::vector<Degree>& degrees() const { return keyDegrees; }

    // The triad on a degree (0-6) of a key.
    ChordRef chordAt(int keyPc, int degree) const;

    // Position (0-6) of a chord's root in a key if the whole chord is in the
    // key, or -1.
    int degreeIndex(int keyPc, ChordRef chord) const;
    bool isDiatonic(int keyPc, ChordRef chord) const;

    // Best guess for the major key of the chords played so far, or -1 if
    // nothing was played. The key with the most chords inside it wins;
    // starting or ending on the key's home chord breaks ties.
    int detectKey(const std::vector<ChordRef>& history) const;

    // Major-sounding: has a major third and a perfect fifth (C, C7, Cmaj7).
    bool isMajorQuality(int typeIndex) const;
    // Minor-sounding: has a minor third and no major third (Cm, Cm7, Cdim).
    bool isMinorQuality(int typeIndex) const;

    // "Eb major"
    static std::string keyName(int keyPc);

    const ChordLogic& logic() const { return chordLogic; }

private:
    const ChordLogic& chordLogic;
    std::vector<Degree> keyDegrees;
};
