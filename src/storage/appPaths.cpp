#include "storage/appPaths.hpp"

#include <cstdlib>

namespace AppPaths {

namespace {

std::filesystem::path fromEnv(const char* name) {
    const char* value = std::getenv(name);
    return (value != nullptr && value[0] != '\0') ? std::filesystem::path(value)
                                                  : std::filesystem::path();
}

std::filesystem::path platformDirectory() {
#if defined(_WIN32)
    if (auto appData = fromEnv("APPDATA"); !appData.empty()) {
        return appData / "ChordCompanion";
    }
#elif defined(__APPLE__)
    if (auto home = fromEnv("HOME"); !home.empty()) {
        return home / "Library" / "Application Support" / "ChordCompanion";
    }
#else
    if (auto xdg = fromEnv("XDG_DATA_HOME"); !xdg.empty()) {
        return xdg / "ChordCompanion";
    }
    if (auto home = fromEnv("HOME"); !home.empty()) {
        return home / ".local" / "share" / "ChordCompanion";
    }
#endif
    return std::filesystem::current_path() / "ChordCompanionData";
}

}  // namespace

std::filesystem::path dataDirectory() {
    std::filesystem::path directory = fromEnv("CHORDCOMPANION_DATA_DIR");
    if (directory.empty()) {
        directory = platformDirectory();
    }
    std::filesystem::create_directories(directory);
    return directory;
}

std::filesystem::path chordDatabase() {
    return dataDirectory() / "chords.db";
}

std::filesystem::path quizHistory() {
    return dataDirectory() / "quiz_history.db";
}

}  // namespace AppPaths
