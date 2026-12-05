#pragma once

// chordLogic.hpp
//
// The chord detector and namer. ChordLogic is built from a ChordLibrary (the
// chord types in chords.db) and answers questions about single chords:
// which chord do these keys make, what is a chord called, which notes make
// up a chord or one of its inversions, and which chords could the pressed
// notes still become.
//
// Note names come from pitch.hpp: one fixed name per semitone.
// Keys and progressions live in keyAnalysis.hpp and suggestions.hpp.

#include "theory/chordLibrary.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

struct ChordMatch {
    int root = 0;          // root pitch class
    int bass = 0;          // pitch class of the lowest note
    int typeIndex = 0;     // index into ChordLibrary::types()
    std::string suffix;    // "", "m", "dim", ...
    std::string typeName;  // "Major", "Minor", ...
    std::string name;      // "Eb", "Cm/Eb"
    int inversion = 0;     // 0 = root position, 1 = first inversion, ...

    ChordRef chord() const { return {root, typeIndex}; }
};

struct ChordAnalysis {
    enum class Status {
        Empty,        // nothing held
        SingleNote,   // one pitch class
        Recognized,   // matches at least one named chord
        Unnamed,      // a few notes, but no match
        TooManyNotes  // more notes than the biggest chord type
    };

    Status status = Status::Empty;
    int distinctNotes = 0;
    std::vector<ChordMatch> matches;  // best reading first
    std::string label;                // ready to display

    const ChordMatch* best() const { return matches.empty() ? nullptr : &matches.front(); }
};

// A chord type the pressed notes could still become, with the lowest pressed
// note as the root.
struct ChordCandidate {
    int typeIndex = 0;
    bool possible = false;                // false = a pressed note does not belong
    std::vector<int> missingPcs;          // notes still needed
    std::vector<std::string> missingNames;
    std::vector<std::string> extraNames;  // pressed notes that rule it out
    std::string name;                     // "C Major"
};

class ChordLogic {
public:
    explicit ChordLogic(ChordLibrary library);

    const ChordLibrary& library() const { return chordLibrary; }

    // More distinct notes than this is "Too many notes".
    std::size_t maxChordNotes() const;

    ChordAnalysis analyze(std::span<const int> midiKeys) const;
    ChordAnalysis analyze(const std::unordered_set<int>& midiKeys) const;
    std::string identifyChord(const std::unordered_set<int>& pressedKeys) const;

    // Pitch classes of a chord, in interval order (root first).
    std::vector<int> chordPitchClasses(int rootPc, int typeIndex) const;
    std::vector<int> chordPitchClasses(int rootPc, const std::string& suffix) const;
    std::size_t chordSize(int typeIndex) const;

    // "Eb Major"
    std::string chordName(ChordRef chord) const;
    // "Eb", "Eb/G" (an inversion adds the bass note)
    std::string chordSymbol(ChordRef chord, int inversion = 0) const;
    // "Eb Major, 1st inversion"
    std::string describe(ChordRef chord, int inversion) const;

    // Which chord tone (0 = root, 1 = next note up, ...) is the bass, or -1.
    int inversionForBass(ChordRef chord, int bassPc) const;

    // MIDI notes of a chord on the on-screen piano (C4 = 60 to B5 = 83).
    // In an inversion, the notes below the chosen bass move up an octave.
    std::vector<int> chordNotes(ChordRef chord, int inversion) const;

    // Lowest pressed note as root: which chord types are still possible.
    std::vector<ChordCandidate> possibleChords(const std::unordered_set<int>& pressedKeys) const;

    static std::string inversionName(int inversion);  // "root position", "1st inversion"
    // Figured-bass numbers for an inversion, read top to bottom: triads
    // "" (root position), "6", "64"; seventh chords "", "65", "43", "42".
    // Empty when there is no standard figure.
    static std::string figuredBass(std::size_t chordSize, int inversion);
    // Pitch class name (flats, except F#).
    static std::string noteName(int pitchClass);
    // MIDI key name with octave.
    static std::string midiNoteName(int midiKey);
    // "Eb4 G4 Bb4"
    static std::string describeNotes(const std::vector<int>& midiNotes);

private:
    ChordLibrary chordLibrary;
    // Chord type indexes by pitch class mask, best priority first.
    std::unordered_map<std::uint16_t, std::vector<int>> shapes;
};
