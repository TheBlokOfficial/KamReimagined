#pragma once

#include <kr/data/tile_overlays.hpp>
#include <kr/sim/terrain.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace kr::render {

    // Every picture an overlay can show, in one list: the dig stages Dig1..Dig4, then the road of every
    // neighbour mask 0..15. The terrain atlas gives each entry a texture layer.
    inline constexpr std::size_t kOverlayEntryCount = data::kDigStageCount + data::kRoadMaskCount;

    [[nodiscard]] std::array<data::OverlayTile, kOverlayEntryCount>
    overlayEntries(const data::TileOverlayRules& rules) noexcept;

    // Roads among the 4 neighbours of tile (x, y), as data::kRoadNorth | kRoadEast | ... bits. Only Road
    // overlays connect (a dig stage does not), and a neighbour outside the map is no road (tile-overlays.md
    // §1.1). Precondition: 0 <= x < width, 0 <= y < height.
    [[nodiscard]] std::uint8_t roadNeighbours(const sim::TerrainView& view, std::int32_t x,
                                              std::int32_t y) noexcept;

    // Which overlayEntries() entry tile (x, y) shows: none for no overlay (or an unknown value), its stage's
    // entry for a dig stage, the entry of its roadNeighbours() mask for a road. Same precondition.
    [[nodiscard]] std::optional<std::size_t> overlayEntryAt(const sim::TerrainView& view, std::int32_t x,
                                                            std::int32_t y) noexcept;

    // The picture itself: overlayEntries(rules)[overlayEntryAt(view, x, y)].
    [[nodiscard]] std::optional<data::OverlayTile> overlayTileAt(const sim::TerrainView& view,
                                                                 const data::TileOverlayRules& rules,
                                                                 std::int32_t x, std::int32_t y) noexcept;

}
