#pragma once

#include <kr/mapgen/generate.hpp>

#include <filesystem>

namespace tool {

    // Writes contact sheets of composed maps as the game's minimap shows them into `out`, and the maps
    // themselves below `out`/maps. `dataDir` holds the game's data and packs. False when something could
    // not be read or written; the reason goes to stderr.
    bool writeLayoutSheets(const std::filesystem::path& out, const std::filesystem::path& dataDir,
                           const kr::mapgen::GeneratorRules& rules);

}
