#pragma once

#include <kr/content/map_document.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/mapgen/numbers.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace kr::mapgen {

    inline constexpr std::int32_t kMinPlayers = 2;
    inline constexpr std::int32_t kMaxPlayers = 12;

    struct GeneratorSettings {
        std::uint64_t seed = 1;
        std::int32_t players = 2; // kMinPlayers..kMaxPlayers
        std::int32_t teams = 0;   // 0: free for all, else 2..players teams of consecutive players
        std::int32_t size = 0;    // map edge in tiles within the numbers' range; 0: from the player count
        // Elements left out, by name: "meadow", "start", "grove". The others draw as they do with all of
        // them. An unknown name gives no map and a failure.
        std::vector<std::string> without{};
    };

    // What generate() reads; borrowed for the call.
    struct GeneratorRules {
        const content::SimData& sim;
        const content::ImportData& import;
        const GeneratorNumbers& numbers;
    };

    struct Report {
        std::int32_t size = 0;               // map edge in tiles; 0 when there is no map
        std::vector<std::string> failures{}; // why there is no map, or what the game's checks say against it
    };

    struct GenerateResult {
        // A meadow in relief with the players, their teams and start positions, at each start a stocked
        // storehouse with a road and a crew of serfs and builders, and a wood near it.
        // Empty when the settings are out of range.
        std::optional<content::MapDocument> map;
        bool accepted = false; // the map passes the game's own checks of a map
        // Each player's calm ground, where the relief is gentle: per tile, row-major, the player's number
        // + 1, or 0. Every player has the same number of tiles, in one piece that holds their start.
        // Empty when there is no map.
        std::vector<std::uint8_t> calm{};
        Report report;
    };

    // The edge recommended for `players`, within the numbers' range.
    [[nodiscard]] std::int32_t recommendedEdge(std::int32_t players, const GeneratorNumbers& numbers);

    // The smallest edge, within the numbers' range, that gives each of `players` enough ground.
    [[nodiscard]] std::int32_t smallestEdge(std::int32_t players, const GeneratorNumbers& numbers);

    // A pure function of its arguments: equal settings and rules give an equal map. Safe to call from
    // several threads on the same rules.
    [[nodiscard]] GenerateResult generate(const GeneratorSettings& settings, const GeneratorRules& rules);

}
