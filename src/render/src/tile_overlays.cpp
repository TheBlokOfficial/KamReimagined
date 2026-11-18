#include <kr/render/tile_overlays.hpp>

#include <algorithm>

namespace kr::render {

    namespace {

        bool isRoad(const sim::TerrainView& view, std::int32_t x, std::int32_t y) noexcept {
            return x >= 0 && x < view.width && y >= 0 && y < view.height &&
                   view.overlays[view.tileIndex(x, y)] == static_cast<std::uint8_t>(sim::TileOverlay::Road);
        }

    }

    std::array<data::OverlayTile, kOverlayEntryCount>
    overlayEntries(const data::TileOverlayRules& rules) noexcept {
        std::array<data::OverlayTile, kOverlayEntryCount> entries{};
        const auto roads = std::copy(rules.digStages.begin(), rules.digStages.end(), entries.begin());
        std::copy(rules.roads.begin(), rules.roads.end(), roads);
        return entries;
    }

    std::uint8_t roadNeighbours(const sim::TerrainView& view, std::int32_t x, std::int32_t y) noexcept {
        const auto bit = [&](std::int32_t nx, std::int32_t ny, std::uint8_t value) {
            return isRoad(view, nx, ny) ? value : 0U;
        };
        return static_cast<std::uint8_t>(bit(x, y - 1, data::kRoadNorth) | bit(x + 1, y, data::kRoadEast) |
                                         bit(x, y + 1, data::kRoadSouth) | bit(x - 1, y, data::kRoadWest));
    }

    std::optional<std::size_t> overlayEntryAt(const sim::TerrainView& view, std::int32_t x,
                                              std::int32_t y) noexcept {
        const auto overlay = static_cast<sim::TileOverlay>(view.overlays[view.tileIndex(x, y)]);
        switch (overlay) {
        case sim::TileOverlay::Dig1:
        case sim::TileOverlay::Dig2:
        case sim::TileOverlay::Dig3:
        case sim::TileOverlay::Dig4:
            return static_cast<std::size_t>(overlay) - static_cast<std::size_t>(sim::TileOverlay::Dig1);
        case sim::TileOverlay::Road:
            return data::kDigStageCount + roadNeighbours(view, x, y);
        case sim::TileOverlay::None:
        case sim::TileOverlay::WineSoil: // a ground, drawn with the tile's look (applyWineSoil)
            break;
        }
        return std::nullopt;
    }

    std::optional<data::OverlayTile> overlayTileAt(const sim::TerrainView& view,
                                                   const data::TileOverlayRules& rules, std::int32_t x,
                                                   std::int32_t y) noexcept {
        const std::optional<std::size_t> entry = overlayEntryAt(view, x, y);
        if (!entry) {
            return std::nullopt;
        }
        return overlayEntries(rules)[*entry];
    }

}
