#pragma once

#include <kr/content/map_document.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/mapgen/numbers.hpp>
#include <kr/mapgen/plan.hpp>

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
    };

    // What generate() reads; borrowed for the call.
    struct GeneratorRules {
        const content::SimData& sim;
        const content::ImportData& import;
        const GeneratorNumbers& numbers;
    };

    // Coal tiles of one player that lie together.
    struct CoalField {
        std::int32_t tiles = 0;
        // Walking tiles from the player's nearest mine of each metal to the field; -1 without one.
        std::int32_t ironWalk = -1;
        std::int32_t goldWalk = -1;
    };

    // The coal of one player: what is theirs, being nearer their start on foot than anyone's.
    struct CoalHolding {
        std::int32_t tiles = 0;
        std::int32_t units = 0;          // wares the tiles hold
        std::vector<CoalField> fields{}; // those of 10 tiles or more
    };

    struct Report {
        std::int32_t size = 0;
        std::int32_t teams = 0; // the number of sides, one per player in a free for all
        std::int32_t attempt = 0;
        std::int32_t mapsBuilt = 0;
        // Shares of all tiles, per mille.
        std::int32_t walkable = 0;
        std::int32_t buildable = 0;
        std::int32_t water = 0;
        std::int32_t trees = 0;              // before the single trees past the woods are added
        std::int32_t smallObjects = 0;       // per mille of the land tiles
        std::int32_t coalReach = 0;          // walking tiles from a mine within which this map's fields begin
        std::vector<CoalHolding> coal{};     // by player
        std::vector<std::string> failures{}; // the conditions of play the returned map does not meet
    };

    struct GenerateResult {
        // Players with starts and teams, terrain, deposits, trees and small objects; no houses or units.
        // Empty only when the settings are out of range.
        std::optional<content::MapDocument> map;
        bool accepted = false; // the map meets every condition of play
        Report report;
        Plan plan; // of the returned map
    };

    // The edge recommended for `players`, within the numbers' range.
    [[nodiscard]] std::int32_t recommendedEdge(std::int32_t players, const GeneratorNumbers& numbers);

    // A pure function of its arguments: equal settings and rules give an equal map.
    [[nodiscard]] GenerateResult generate(const GeneratorSettings& settings, const GeneratorRules& rules);

}
