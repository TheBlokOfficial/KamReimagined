#pragma once

#include <kr/data/kam_tiles.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/terrain_kind.hpp>

#include <array>
#include <cstdint>
#include <span>

namespace kr::content {

    // The mine sites a tile offers by the terrain kinds of its corners, as sim::kMineSiteIron and
    // sim::kMineSiteGold bits. A site is the south-facing foot of a mountain: both top corners are ore of
    // that metal (plain or mountain kind) and both bottom corners are kinds whose base tile is roadable.
    // `corners`: top left, top right, then the two bottom ones in either order. `kinds` and `tiles` give each
    // kind's base tile; a kind or base tile outside them is not roadable. A tile can also be a mine site
    // through its picture, which this function does not see.
    [[nodiscard]] std::uint8_t mineSiteFromCorners(std::array<sim::TerrainKind, 4> corners,
                                                   const data::TerrainKindTable& kinds,
                                                   std::span<const data::TileDefinition> tiles);

    // mineSiteFromCorners of the four vertices of tile (x, y), which must be a tile of `terrain`.
    [[nodiscard]] std::uint8_t mineSiteOfTile(const sim::Terrain& terrain, std::int32_t x, std::int32_t y,
                                              const data::TerrainKindTable& kinds,
                                              std::span<const data::TileDefinition> tiles);

}
