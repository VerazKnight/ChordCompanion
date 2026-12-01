#pragma once

// chordDatabase.hpp
//
// chords.db: the SQLite file that holds every chord type the app knows.
// Opening it creates the table if needed and applies the built-in rows from
// resources/chords.sql (embedded in the app). Rows added by hand are kept.
//
// Use ":memory:" as the path for a throwaway database (tests).

#include "theory/chordLibrary.hpp"

#include <memory>
#include <string>
#include <vector>

namespace SQLite {
class Database;
}

class ChordDatabase {
public:
    explicit ChordDatabase(const std::string& path);
    ~ChordDatabase();
    ChordDatabase(const ChordDatabase&) = delete;
    ChordDatabase& operator=(const ChordDatabase&) = delete;

    // All chord types, in display order. Rows with intervals that cannot be
    // used are skipped; a message for each is added to warnings (if given).
    ChordLibrary load(std::vector<std::string>* warnings = nullptr) const;

    // Insert a chord type, or update the one with the same suffix.
    void saveChordType(const std::string& suffix, const std::string& name,
                       const std::string& intervals, int priority, int displayOrder);

    // The embedded contents of resources/chords.sql.
    static const char* seedSql();

private:
    std::unique_ptr<SQLite::Database> db;
};
