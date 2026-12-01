#pragma once

// appPaths.hpp
//
// Where the app keeps its files. Both databases live in a per-user data
// folder, never in the source tree or build folder:
//   Linux    $XDG_DATA_HOME/ChordCompanion  (default ~/.local/share/ChordCompanion)
//   macOS    ~/Library/Application Support/ChordCompanion
//   Windows  %APPDATA%\ChordCompanion
// Set CHORDCOMPANION_DATA_DIR to use another folder (handy for development).

#include <filesystem>

namespace AppPaths {

// The data folder. Created if it does not exist.
std::filesystem::path dataDirectory();

std::filesystem::path chordDatabase();  // chords.db
std::filesystem::path quizHistory();    // quiz_history.db

}  // namespace AppPaths
