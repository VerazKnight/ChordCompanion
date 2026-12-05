#include "storage/chordDatabase.hpp"

#include "chords_seed_sql.h"

#include <SQLiteCpp/SQLiteCpp.h>

#include <stdexcept>

ChordDatabase::ChordDatabase(const std::string& path)
    : db(std::make_unique<SQLite::Database>(path, SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE)) {
    SQLite::Transaction transaction(*db);
    db->exec(seedSql());
    transaction.commit();
}

ChordDatabase::~ChordDatabase() = default;

const char* ChordDatabase::seedSql() {
    return chords_seed_sql;
}

ChordLibrary ChordDatabase::load(std::vector<std::string>* warnings) const {
    SQLite::Statement query(*db,
        "SELECT suffix, name, intervals, priority FROM chord_types "
        "ORDER BY display_order, id");

    std::vector<ChordType> types;
    while (query.executeStep()) {
        const std::string suffix = query.getColumn(0).getString();
        const std::string name = query.getColumn(1).getString();
        const std::string intervals = query.getColumn(2).getString();
        const int priority = query.getColumn(3).getInt();
        try {
            types.push_back(ChordLibrary::makeType(suffix, name, intervals, priority));
        } catch (const std::invalid_argument& error) {
            if (warnings) {
                warnings->push_back("chords.db: skipped \"" + name + "\" (" + error.what() + ")");
            }
        }
    }
    return ChordLibrary(std::move(types));
}

void ChordDatabase::saveChordType(const std::string& suffix, const std::string& name,
                                  const std::string& intervals, int priority, int displayOrder) {
    // Fail before writing anything the app could not read back.
    parseChordIntervals(intervals);

    SQLite::Statement insert(*db,
        "INSERT INTO chord_types (suffix, name, intervals, priority, display_order) "
        "VALUES (?, ?, ?, ?, ?) "
        "ON CONFLICT (suffix) DO UPDATE SET name = excluded.name, intervals = excluded.intervals, "
        "priority = excluded.priority, display_order = excluded.display_order");
    insert.bind(1, suffix);
    insert.bind(2, name);
    insert.bind(3, intervals);
    insert.bind(4, priority);
    insert.bind(5, displayOrder);
    insert.exec();
}
