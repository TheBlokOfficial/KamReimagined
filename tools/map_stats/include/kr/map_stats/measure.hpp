#pragma once

#include <kr/data/terrain_kinds.hpp>
#include <kr/sim/direction.hpp>
#include <kr/sim/passability.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/terrain_kind.hpp>
#include <kr/sim/tree_growth.hpp>
#include <kr/sim/walk_connect.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

// Measures of a map's terrain, to calibrate and judge generated maps against hand-made ones. All functions
// are pure and deterministic.
namespace kr::map_stats {

    inline constexpr std::size_t kKinds = sim::kTerrainKindCount;
    inline constexpr std::size_t kHeightBins = 256;
    inline constexpr std::size_t kResources = 4; // data::DepositResource order: stone, coal, iron, gold
    // Walking distances, in tiles, within which the buildable area around a start is counted.
    inline constexpr std::array<std::int32_t, 3> kRadii{20, 40, 60};
    inline constexpr std::int32_t kUnreachable = -1;
    // Unit of walking distances: a straight step costs kStep, a diagonal one 14 (tenths of a tile).
    inline constexpr std::int32_t kStep = 10;

    // Counts of values 0..kHeightBins - 1 in KaM Remake height units (the map editor's, not Terrain's).
    using Histogram = std::array<std::uint64_t, kHeightBins>;

    // counts[a][b] is the number of horizontal or vertical neighbour vertex pairs with kinds a and b. The
    // table is symmetric; a pair of equal kinds is counted once on the diagonal.
    using Adjacency = std::array<std::array<std::uint64_t, kKinds>, kKinds>;

    [[nodiscard]] Adjacency kindAdjacency(const sim::Terrain& terrain);

    // Walking distance from `from` to every tile (row-major), in tenths of a tile, by the game's eight-way
    // movement over tiles passable for Walk; kUnreachable where there is no way. All unreachable when
    // `from` is off the map or not walkable.
    [[nodiscard]] std::vector<std::int32_t> walkDistances(const sim::PassabilityCache& cache,
                                                          sim::TilePos from);

    // Sizes in marked cells of the patches of non-zero cells of the row-major `mask`, in row-major order of
    // each patch's first cell. Two cells belong together when both offsets between them are at most `reach`
    // (1: eight-connected).
    [[nodiscard]] std::vector<std::uint32_t> patchSizes(std::int32_t width, std::int32_t height,
                                                        std::span<const std::uint8_t> mask,
                                                        std::int32_t reach = 1);

    struct StartStats {
        sim::TilePos tile; // the walkable tile measured from
        // Buildable tiles whose walking distance is at most kRadii[i] tiles.
        std::array<std::uint32_t, kRadii.size()> buildableWithin{};
        // Walking distance in tenths to the nearest tile on or next to a deposit of the resource, and next to
        // water; kUnreachable when there is none.
        std::array<std::int32_t, kResources> toDeposit{};
        std::int32_t toWater = kUnreachable;
        // Walking distance in tenths to every start, in the order of MapInput::starts.
        std::vector<std::int32_t> toStarts;
    };

    struct MapStats {
        std::int32_t width = 0; // tiles
        std::int32_t height = 0;
        std::array<std::uint64_t, kKinds> kindVertices{};
        std::uint64_t walkableTiles = 0;
        // Tiles whose ground can carry a house, the free tile at the map edge included in the rule; judged
        // tile by tile, fields and houses on the map are not considered.
        std::uint64_t buildableTiles = 0;
        std::uint64_t waterTiles = 0;
        std::uint64_t treeTiles = 0; // growing or full trees, stumps excluded
        Adjacency adjacency{};
        Histogram slopes{}; // height difference over every neighbour vertex pair
        // The same for pairs whose two vertices have that kind.
        std::array<Histogram, kKinds> kindSlopes{};
        Histogram shoreLandHeights{};  // land vertex of every land-water pair
        Histogram shoreWaterHeights{}; // water vertex of the same pairs
        Histogram shoreDiffs{};        // their height difference
        std::vector<std::uint32_t> forestPatches;
        std::array<std::vector<std::uint32_t>, kResources> depositPatches; // exhausted deposits excluded
        std::vector<StartStats> starts;
    };

    // Everything measured, borrowed for the call. A start that is not walkable is moved to the nearest
    // walkable tile within 10 tiles.
    struct MapInput {
        const sim::Terrain& terrain;
        const sim::PassabilityRules& rules;
        const data::TerrainKindTable& kinds;
        const sim::TreeRules& trees;
        std::span<const sim::TilePos> starts;
    };

    [[nodiscard]] MapStats measureMap(const MapInput& input);

}
