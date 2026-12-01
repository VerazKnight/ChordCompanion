#pragma once

// chordLibrary.hpp
//
// The chord types the app knows about, as loaded from chords.db. A chord
// type is defined by its intervals: the semitones above the root
// ("0 4 7" major, "0 3 7" minor, "0 4 7 10" dominant seventh), so adding a
// chord type is only a new row in the database.
//
// No SQLite here: ChordDatabase fills a ChordLibrary, and everything else
// only sees the library.

#include <cstdint>
#include <string>
#include <vector>

struct ChordType {
    std::string suffix;          // "", "m", "dim", "aug", "7", "maj7", ...
    std::string name;            // "Major", "Minor", "Dominant 7th", ...
    std::vector<int> intervals;  // semitones above the root, root (0) first
    std::uint16_t mask = 0;      // 12-bit pitch class set, relative to the root
    int priority = 0;            // lower wins when two types share the same notes

    std::size_t size() const { return intervals.size(); }
};

// A chord without a voicing: a root pitch class and an index into
// ChordLibrary::types().
struct ChordRef {
    int rootPc = 0;
    int typeIndex = 0;

    bool operator==(const ChordRef&) const = default;
};

// "0 4 7" (spaces or commas) -> {0, 4, 7}. Intervals are 0-23 and must
// start with 0, the root. Throws std::invalid_argument if not usable.
std::vector<int> parseChordIntervals(const std::string& text);

// Builds the 12-bit pitch class mask of a list of intervals.
std::uint16_t chordMask(const std::vector<int>& intervals);

class ChordLibrary {
public:
    ChordLibrary() = default;
    // Types are kept in the given order (the display order). Throws
    // std::invalid_argument on duplicate suffixes.
    explicit ChordLibrary(std::vector<ChordType> types);

    // Parses the intervals and fills in the mask.
    static ChordType makeType(std::string suffix, std::string name, const std::string& intervals,
                              int priority);

    const std::vector<ChordType>& types() const { return chordTypes; }
    std::size_t size() const { return chordTypes.size(); }
    bool empty() const { return chordTypes.empty(); }
    const ChordType& at(int typeIndex) const;

    // -1 if not found.
    int indexOfSuffix(const std::string& suffix) const;
    // The type with exactly these notes (lowest priority value wins), or -1.
    int indexOfMask(std::uint16_t mask) const;

    // Most notes in any chord type (at least 1).
    std::size_t maxChordSize() const;

private:
    std::vector<ChordType> chordTypes;
};
