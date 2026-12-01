#include "theory/chordLogic.hpp"

#include "theory/pitch.hpp"

#include <algorithm>
#include <bit>
#include <set>

using Pitch::pitchClass;

ChordLogic::ChordLogic(ChordLibrary library) : chordLibrary(std::move(library)) {
    const auto& types = chordLibrary.types();
    for (std::size_t i = 0; i < types.size(); ++i) {
        shapes[types[i].mask].push_back(static_cast<int>(i));
    }
    for (auto& [mask, indexes] : shapes) {
        std::stable_sort(indexes.begin(), indexes.end(), [&types](int a, int b) {
            return types[static_cast<std::size_t>(a)].priority <
                   types[static_cast<std::size_t>(b)].priority;
        });
    }
}

std::size_t ChordLogic::maxChordNotes() const {
    // At least 4, so a library of triads still names 4-note clusters as
    // "unnamed" rather than "too many".
    return std::max<std::size_t>(4, chordLibrary.maxChordSize());
}

std::string ChordLogic::noteName(int pc) {
    return Pitch::noteName(pc);
}

std::string ChordLogic::midiNoteName(int midiKey) {
    return Pitch::midiNoteName(midiKey);
}

std::string ChordLogic::describeNotes(const std::vector<int>& midiNotes) {
    std::string text;
    for (int note : midiNotes) {
        if (!text.empty()) text += " ";
        text += Pitch::midiNoteName(note);
    }
    return text;
}

std::string ChordLogic::inversionName(int inversion) {
    switch (inversion) {
        case 0: return "root position";
        case 1: return "1st inversion";
        case 2: return "2nd inversion";
        case 3: return "3rd inversion";
        default: return std::to_string(inversion) + "th inversion";
    }
}

std::string ChordLogic::figuredBass(std::size_t chordSize, int inversion) {
    if (chordSize == 3) {
        static const char* const triad[] = {"", "6", "64"};
        return (inversion >= 0 && inversion < 3) ? triad[inversion] : "";
    }
    if (chordSize == 4) {
        static const char* const seventh[] = {"", "65", "43", "42"};
        return (inversion >= 0 && inversion < 4) ? seventh[inversion] : "";
    }
    return "";
}

std::string ChordLogic::identifyChord(const std::unordered_set<int>& pressedKeys) const {
    return analyze(pressedKeys).label;
}

ChordAnalysis ChordLogic::analyze(const std::unordered_set<int>& midiKeys) const {
    const std::vector<int> keys(midiKeys.begin(), midiKeys.end());
    return analyze(std::span<const int>(keys));
}

ChordAnalysis ChordLogic::analyze(std::span<const int> midiKeys) const {
    ChordAnalysis result;
    if (midiKeys.empty()) return result;

    const int lowestKey = *std::min_element(midiKeys.begin(), midiKeys.end());
    const int bass = pitchClass(lowestKey);

    unsigned pcMask = 0;
    for (int key : midiKeys) {
        pcMask |= (1u << pitchClass(key));
    }

    const int count = std::popcount(pcMask);
    result.distinctNotes = count;

    if (count == 1) {
        result.status = ChordAnalysis::Status::SingleNote;
        result.label = noteName(bass);
        return result;
    }

    if (static_cast<std::size_t>(count) > maxChordNotes()) {
        result.status = ChordAnalysis::Status::TooManyNotes;
        result.label = "Too many notes";
        return result;
    }

    // Try every held note as the root.
    struct Candidate {
        int root;
        int typeIndex;
    };
    std::vector<Candidate> candidates;
    for (int root = 0; root < 12; ++root) {
        if (!(pcMask & (1u << root))) continue;

        const auto rel = static_cast<std::uint16_t>(
            ((pcMask >> root) | (pcMask << (12 - root))) & 0xFFF);
        const auto found = shapes.find(rel);
        if (found == shapes.end()) continue;

        for (int typeIndex : found->second) {
            candidates.push_back({root, typeIndex});
        }
    }

    // Two-note shapes: only the lowest note can be the root.
    if (count == 2) {
        std::erase_if(candidates, [bass](const Candidate& c) { return c.root != bass; });
    }

    // Root position first, then by priority. Symmetric chords (aug, dim7)
    // match several roots: lowest root first.
    const auto& types = chordLibrary.types();
    std::sort(candidates.begin(), candidates.end(),
              [bass, &types](const Candidate& a, const Candidate& b) {
                  const bool aInv = a.root != bass;
                  const bool bInv = b.root != bass;
                  if (aInv != bInv) return !aInv;
                  const int aPriority = types[static_cast<std::size_t>(a.typeIndex)].priority;
                  const int bPriority = types[static_cast<std::size_t>(b.typeIndex)].priority;
                  if (aPriority != bPriority) return aPriority < bPriority;
                  return a.root < b.root;
              });

    if (candidates.empty()) {
        // No name: describe it by semitone distances above the lowest note.
        result.status = ChordAnalysis::Status::Unnamed;
        result.label = noteName(bass) + " (unnamed:";
        for (int step = 1; step < 12; ++step) {
            if (pcMask & (1u << ((bass + step) % 12))) {
                result.label += " +" + std::to_string(step);
            }
        }
        result.label += ")";
        return result;
    }

    for (const Candidate& c : candidates) {
        const ChordType& type = types[static_cast<std::size_t>(c.typeIndex)];
        const ChordRef chord{c.root, c.typeIndex};

        ChordMatch m;
        m.root = c.root;
        m.bass = bass;
        m.typeIndex = c.typeIndex;
        m.suffix = type.suffix;
        m.typeName = type.name;
        m.inversion = std::max(0, inversionForBass(chord, bass));
        m.name = chordSymbol(chord, m.inversion);
        result.matches.push_back(std::move(m));
    }

    result.status = ChordAnalysis::Status::Recognized;
    result.label = result.matches.front().name;
    return result;
}

std::vector<int> ChordLogic::chordPitchClasses(int rootPc, int typeIndex) const {
    std::vector<int> notes;
    for (int interval : chordLibrary.at(typeIndex).intervals) {
        notes.push_back(pitchClass(rootPc + interval));
    }
    return notes;
}

std::vector<int> ChordLogic::chordPitchClasses(int rootPc, const std::string& suffix) const {
    const int typeIndex = chordLibrary.indexOfSuffix(suffix);
    if (typeIndex < 0) return {};
    return chordPitchClasses(rootPc, typeIndex);
}

std::size_t ChordLogic::chordSize(int typeIndex) const {
    return chordLibrary.at(typeIndex).size();
}

int ChordLogic::inversionForBass(ChordRef chord, int bassPc) const {
    const auto& intervals = chordLibrary.at(chord.typeIndex).intervals;
    for (std::size_t i = 0; i < intervals.size(); ++i) {
        if (pitchClass(chord.rootPc + intervals[i]) == pitchClass(bassPc)) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

std::string ChordLogic::chordName(ChordRef chord) const {
    return noteName(chord.rootPc) + " " + chordLibrary.at(chord.typeIndex).name;
}

std::string ChordLogic::chordSymbol(ChordRef chord, int inversion) const {
    const ChordType& type = chordLibrary.at(chord.typeIndex);
    std::string symbol = noteName(chord.rootPc) + type.suffix;
    if (inversion > 0 && inversion < static_cast<int>(type.size())) {
        symbol += "/" + noteName(chord.rootPc + type.intervals[static_cast<std::size_t>(inversion)]);
    }
    return symbol;
}

std::string ChordLogic::describe(ChordRef chord, int inversion) const {
    return chordName(chord) + ", " + inversionName(inversion);
}

std::vector<int> ChordLogic::chordNotes(ChordRef chord, int inversion) const {
    const auto& intervals = chordLibrary.at(chord.typeIndex).intervals;
    inversion = std::clamp(inversion, 0, static_cast<int>(intervals.size()) - 1);
    const int bassInterval = intervals[static_cast<std::size_t>(inversion)];

    std::vector<int> notes;
    for (int interval : intervals) {
        int note = 60 + pitchClass(chord.rootPc) + interval;
        // Notes below the chosen bass move up an octave.
        if (interval < bassInterval) note += 12;
        notes.push_back(note);
    }
    std::sort(notes.begin(), notes.end());

    // Keep the chord on the piano: move it down while it goes past B5.
    while (notes.back() > 83 && notes.front() - 12 >= 0) {
        for (int& note : notes) note -= 12;
    }
    return notes;
}

std::vector<ChordCandidate> ChordLogic::possibleChords(
    const std::unordered_set<int>& pressedKeys) const {
    std::vector<ChordCandidate> result;
    if (pressedKeys.empty()) return result;

    const int root = pitchClass(*std::min_element(pressedKeys.begin(), pressedKeys.end()));
    std::set<int> pressedPcs;
    for (int note : pressedKeys) {
        pressedPcs.insert(pitchClass(note));
    }

    for (int t = 0; t < static_cast<int>(chordLibrary.size()); ++t) {
        const std::vector<int> chordPcs = chordPitchClasses(root, t);

        ChordCandidate candidate;
        candidate.typeIndex = t;
        candidate.name = chordName({root, t});
        candidate.possible = true;
        for (int pc : pressedPcs) {
            if (std::find(chordPcs.begin(), chordPcs.end(), pc) == chordPcs.end()) {
                candidate.possible = false;
                candidate.extraNames.push_back(noteName(pc));
            }
        }
        for (int pc : chordPcs) {
            if (pressedPcs.count(pc) == 0) {
                candidate.missingPcs.push_back(pc);
                candidate.missingNames.push_back(noteName(pc));
            }
        }
        result.push_back(std::move(candidate));
    }
    return result;
}
