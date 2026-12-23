#include <kr/content/mine_sites.hpp>

#include <cstddef>

namespace kr::content {

    std::uint8_t mineSiteFromCorners(std::array<sim::TerrainKind, 4> corners,
                                     const data::TerrainKindTable& kinds,
                                     std::span<const data::TileDefinition> tiles) {
        const auto isRoadable = [&kinds, tiles](sim::TerrainKind kind) {
            const auto number = static_cast<std::size_t>(kind);
            if (number >= kinds.kinds.size()) {
                return false;
            }
            const std::size_t baseTile = kinds.kinds[number].base.tileId;
            return baseTile < tiles.size() && tiles[baseTile].roadable;
        };
        // The mine is entered from below, so the ground there must take a road.
        if (!isRoadable(corners[2]) || !isRoadable(corners[3])) {
            return 0;
        }
        const auto oreOnTop = [&corners](sim::TerrainKind plain, sim::TerrainKind mount) {
            return (corners[0] == plain || corners[0] == mount) &&
                   (corners[1] == plain || corners[1] == mount);
        };
        return static_cast<std::uint8_t>(
            (oreOnTop(sim::TerrainKind::Iron, sim::TerrainKind::IronMount) ? sim::kMineSiteIron : 0U) |
            (oreOnTop(sim::TerrainKind::Gold, sim::TerrainKind::GoldMount) ? sim::kMineSiteGold : 0U));
    }

    std::uint8_t mineSiteOfTile(const sim::Terrain& terrain, std::int32_t x, std::int32_t y,
                                const data::TerrainKindTable& kinds,
                                std::span<const data::TileDefinition> tiles) {
        return mineSiteFromCorners({terrain.kindAt(x, y), terrain.kindAt(x + 1, y),
                                    terrain.kindAt(x + 1, y + 1), terrain.kindAt(x, y + 1)},
                                   kinds, tiles);
    }

}
