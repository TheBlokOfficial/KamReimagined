#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

namespace kr::mapgen {

    // The tunable numbers of the generator, as mapgen/generator.json holds them. Lengths are in tiles.
    struct GeneratorNumbers {
        std::int32_t recommendedEdgeAt8 = 200; // map edge for 8 players
        std::int32_t minEdge = 128;
        std::int32_t maxEdge = 256;
        std::int32_t tilesPerPlayer = 3500; // the least map area a player needs
    };

    struct NumbersResult {
        GeneratorNumbers numbers;
        std::string error; // empty on success: the file and the reason

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    // Reads mapgen/generator.json of the data directory `dataDir`. Every member is required.
    [[nodiscard]] NumbersResult loadGeneratorNumbers(const std::filesystem::path& dataDir);

}
