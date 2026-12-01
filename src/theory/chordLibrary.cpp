#include "theory/chordLibrary.hpp"

#include "theory/pitch.hpp"

#include <algorithm>
#include <set>
#include <sstream>
#include <stdexcept>

std::vector<int> parseChordIntervals(const std::string& text) {
    std::string cleaned = text;
    std::replace(cleaned.begin(), cleaned.end(), ',', ' ');

    std::vector<int> intervals;
    std::set<int> pitchClasses;
    std::istringstream stream(cleaned);
    std::string token;
    while (stream >> token) {
        std::size_t used = 0;
        int value = 0;
        try {
            value = std::stoi(token, &used);
        } catch (const std::exception&) {
            used = 0;
        }
        if (used != token.size()) {
            throw std::invalid_argument("\"" + token + "\" is not a number of semitones");
        }
        if (value < 0 || value > 23) {
            throw std::invalid_argument("interval " + token + " is outside 0-23");
        }
        if (!pitchClasses.insert(Pitch::pitchClass(value)).second) {
            throw std::invalid_argument("two notes of \"" + text + "\" are the same pitch");
        }
        intervals.push_back(value);
    }

    if (intervals.size() < 2) {
        throw std::invalid_argument("a chord needs at least two notes: \"" + text + "\"");
    }
    if (intervals.front() != 0) {
        throw std::invalid_argument("intervals must start with the root (0): \"" + text + "\"");
    }
    return intervals;
}

std::uint16_t chordMask(const std::vector<int>& intervals) {
    std::uint16_t mask = 0;
    for (int interval : intervals) {
        mask = static_cast<std::uint16_t>(mask | (1u << Pitch::pitchClass(interval)));
    }
    return mask;
}

ChordLibrary::ChordLibrary(std::vector<ChordType> types) : chordTypes(std::move(types)) {
    std::set<std::string> suffixes;
    for (const ChordType& type : chordTypes) {
        if (type.intervals.empty()) {
            throw std::invalid_argument("chord type \"" + type.name + "\" has no notes");
        }
        if (!suffixes.insert(type.suffix).second) {
            throw std::invalid_argument("duplicate chord suffix \"" + type.suffix + "\"");
        }
    }
}

ChordType ChordLibrary::makeType(std::string suffix, std::string name, const std::string& intervals,
                                 int priority) {
    ChordType type;
    type.intervals = parseChordIntervals(intervals);
    type.mask = chordMask(type.intervals);
    type.suffix = std::move(suffix);
    type.name = std::move(name);
    type.priority = priority;
    return type;
}

const ChordType& ChordLibrary::at(int typeIndex) const {
    if (typeIndex < 0 || typeIndex >= static_cast<int>(chordTypes.size())) {
        throw std::out_of_range("chord type index " + std::to_string(typeIndex));
    }
    return chordTypes[static_cast<std::size_t>(typeIndex)];
}

int ChordLibrary::indexOfSuffix(const std::string& suffix) const {
    for (std::size_t i = 0; i < chordTypes.size(); ++i) {
        if (chordTypes[i].suffix == suffix) return static_cast<int>(i);
    }
    return -1;
}

int ChordLibrary::indexOfMask(std::uint16_t mask) const {
    int best = -1;
    for (std::size_t i = 0; i < chordTypes.size(); ++i) {
        if (chordTypes[i].mask != mask) continue;
        if (best < 0 || chordTypes[i].priority < chordTypes[static_cast<std::size_t>(best)].priority) {
            best = static_cast<int>(i);
        }
    }
    return best;
}

std::size_t ChordLibrary::maxChordSize() const {
    std::size_t result = 1;
    for (const ChordType& type : chordTypes) {
        result = std::max(result, type.size());
    }
    return result;
}
