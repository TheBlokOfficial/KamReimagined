#pragma once

#include <filesystem>

namespace kr::game {

    // What became of one of our own optional data files (units.json, movement.json, ...) at startup.
    enum class DataFileState {
        Loaded,  // present and valid
        Missing, // absent: the game runs without it and only warns
        Invalid  // present but unreadable or wrong: a mistake in the data, the game must not run on it
    };

    // A file that exists but fails to parse must stop the game: running on a half-applied rule set hides the
    // mistake behind a warning nobody reads. Absence stays harmless. `parsedOk` is the reader's verdict.
    [[nodiscard]] DataFileState classifyDataFile(const std::filesystem::path& path, bool parsedOk);

}
