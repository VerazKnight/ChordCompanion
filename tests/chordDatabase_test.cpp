// Tests for chords.db (chordDatabase.hpp) and chord formulas
// (chordLibrary.hpp). Every test uses an in-memory database.

#include <gtest/gtest.h>

#include "storage/chordDatabase.hpp"
#include "theory/chordLogic.hpp"

#include <filesystem>
#include <random>
#include <stdexcept>
#include <unordered_set>

namespace {

using Keys = std::unordered_set<int>;

TEST(ChordIntervals, TextBecomesSemitones) {
    EXPECT_EQ(parseChordIntervals("0 3 6 9"), (std::vector<int>{0, 3, 6, 9}));
    EXPECT_EQ(parseChordIntervals("0,4,7"), (std::vector<int>{0, 4, 7}));
    EXPECT_EQ(parseChordIntervals("0 4 7 14"), (std::vector<int>{0, 4, 7, 14}));  // a 9th
}

TEST(ChordIntervals, BadIntervalsAreRejected) {
    EXPECT_THROW(parseChordIntervals(""), std::invalid_argument);
    EXPECT_THROW(parseChordIntervals("4 7"), std::invalid_argument);     // no root
    EXPECT_THROW(parseChordIntervals("0 x 7"), std::invalid_argument);   // not a number
    EXPECT_THROW(parseChordIntervals("0 4 24"), std::invalid_argument);  // too high
    EXPECT_THROW(parseChordIntervals("0 4 16"), std::invalid_argument);  // same pitch as 4
}

TEST(ChordDatabase, NewDatabaseHasTheBuiltInTriads) {
    ChordDatabase database(":memory:");
    const ChordLibrary library = database.load();

    ASSERT_EQ(library.size(), 4u);
    EXPECT_EQ(library.at(0).name, "Major");
    EXPECT_EQ(library.at(1).suffix, "m");
    EXPECT_EQ(library.at(2).suffix, "dim");
    EXPECT_EQ(library.at(3).intervals, (std::vector<int>{0, 4, 8}));
}

TEST(ChordDatabase, SeventhChordIsOneNewRow) {
    ChordDatabase database(":memory:");
    database.saveChordType("7", "Dominant 7th", "0 4 7 10", 10, 10);

    const ChordLogic logic(database.load());
    EXPECT_EQ(logic.library().size(), 5u);

    // C E G Bb is C7; with Bb lowest it is the 3rd inversion.
    EXPECT_EQ(logic.identifyChord(Keys{60, 64, 67, 70}), "C7");
    const ChordAnalysis inverted = logic.analyze(Keys{58, 60, 64, 67});
    ASSERT_EQ(inverted.status, ChordAnalysis::Status::Recognized);
    EXPECT_EQ(inverted.label, "C7/Bb");
    EXPECT_EQ(inverted.matches.front().inversion, 3);

    // Without the 7th, it is still a C major triad.
    EXPECT_EQ(logic.identifyChord(Keys{60, 64, 67}), "C");
}

TEST(ChordDatabase, SavingTheSameSuffixUpdatesTheRow) {
    ChordDatabase database(":memory:");
    database.saveChordType("7", "Seventh", "0 4 7 10", 10, 10);
    database.saveChordType("7", "Dominant 7th", "0 4 7 10", 10, 10);

    const ChordLibrary library = database.load();
    EXPECT_EQ(library.size(), 5u);
    EXPECT_EQ(library.at(library.indexOfSuffix("7")).name, "Dominant 7th");
}

TEST(ChordDatabase, SavingABadFormulaFailsBeforeWriting) {
    ChordDatabase database(":memory:");
    EXPECT_THROW(database.saveChordType("x", "Broken", "0 12", 10, 10), std::invalid_argument);
    EXPECT_EQ(database.load().size(), 4u);
}

TEST(ChordDatabase, ReopeningAFileKeepsAddedRowsAndDoesNotDuplicate) {
    const auto path = std::filesystem::temp_directory_path() /
                      ("chords_test_" + std::to_string(std::random_device{}()) + ".db");
    {
        ChordDatabase database(path.string());
        database.saveChordType("maj7", "Major 7th", "0 4 7 11", 11, 11);
    }
    {
        // Opening again re-applies chords.sql: built-in rows are updated in
        // place and the hand-added row survives.
        ChordDatabase database(path.string());
        const ChordLibrary library = database.load();
        EXPECT_EQ(library.size(), 5u);
        EXPECT_GE(library.indexOfSuffix("maj7"), 0);
    }
    std::filesystem::remove(path);
}

}  // namespace
