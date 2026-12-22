#include <kr/sim/terrain_flatten.hpp>
#include <kr/sim/world.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

// The flatten of a dug tile (economy-g2-construction.md S8).

namespace kr::sim {

    namespace {

        // The dig's own call is depth 0; deeper calls come from steep neighbours.
        constexpr std::int32_t kMaxDepth = 32;
        constexpr std::int32_t kIgnoreElevateDepth = 16;

        constexpr std::array<TilePos, 4> kCorners{{{0, 0}, {1, 0}, {0, 1}, {1, 1}}};
        constexpr std::array<TilePos, 8> kOuter{
            {{0, -1}, {1, -1}, {-1, 0}, {2, 0}, {-1, 1}, {2, 1}, {0, 2}, {1, 2}}};

        // Delphi Round(sum / n) for sum >= 0, n > 0: a half goes to the even neighbour.
        [[nodiscard]] std::int32_t roundHalfEven(std::int32_t sum, std::int32_t n) noexcept {
            const std::int32_t quotient = sum / n;
            const std::int32_t twiceRest = 2 * (sum % n);
            return twiceRest > n || (twiceRest == n && quotient % 2 != 0) ? quotient + 1 : quotient;
        }

        [[nodiscard]] std::int32_t remakeAt(const Terrain& terrain, std::int32_t x, std::int32_t y) noexcept {
            return remakeHeightOf(terrain.heightAt(x, y));
        }

        // KaM Remake tpFactor: the 4 tiles around the vertex are on the map and its kind is factorable.
        [[nodiscard]] bool factorable(const Terrain& terrain, const PassabilityRules& rules, std::int32_t x,
                                      std::int32_t y) noexcept {
            return x >= 1 && y >= 1 && x < terrain.width() && y < terrain.height() &&
                   rules.factorable(static_cast<std::uint8_t>(terrain.kindAt(x, y)));
        }

        // KaM Remake never sets tpElevate on the last vertex column and row but lets them move anyway.
        [[nodiscard]] bool canElevate(const Terrain& terrain, std::int32_t x, std::int32_t y) noexcept {
            if (x == terrain.width() || y == terrain.height()) {
                return true;
            }
            for (std::int32_t ty = y - 1; ty <= y; ++ty) {
                for (std::int32_t tx = x - 1; tx <= x; ++tx) {
                    if (terrain.containsTile(tx, ty) && terrain.lockAt(tx, ty) == TileLock::House) {
                        return false;
                    }
                }
            }
            return true;
        }

        // Computed from the terrain, not read from the cache: a flatten earlier in the tick left it stale.
        [[nodiscard]] bool walkable(const Terrain& terrain, const PassabilityRules& rules, std::int32_t x,
                                    std::int32_t y) noexcept {
            const TileSurroundings tile = tileSurroundings(terrain, x, y, HeightScale::Terrain);
            return (computePassability(tile, rules) & passabilityBit(Passability::Walk)) != 0;
        }

        void flatten(Terrain& terrain, const PassabilityRules& rules, TilePos tile, std::int32_t depth,
                     bool ignoreElevate, TerrainDirty& dirty) {
            std::array<bool, 9> wasWalkable{};
            for (std::int32_t dy = -1; dy <= 1; ++dy) {
                for (std::int32_t dx = -1; dx <= 1; ++dx) {
                    const std::int32_t x = tile.x + dx;
                    const std::int32_t y = tile.y + dy;
                    wasWalkable[static_cast<std::size_t>((dy + 1) * 3 + dx + 1)] =
                        terrain.containsTile(x, y) && walkable(terrain, rules, x, y);
                }
            }
            std::int32_t sum = 0;
            std::int32_t count = 0;
            for (const TilePos corner : kCorners) {
                sum += remakeAt(terrain, tile.x + corner.x, tile.y + corner.y);
                ++count;
            }
            for (const TilePos outer : kOuter) {
                if (factorable(terrain, rules, tile.x + outer.x, tile.y + outer.y)) {
                    sum += remakeAt(terrain, tile.x + outer.x, tile.y + outer.y);
                    ++count;
                }
            }
            const std::int32_t average = roundHalfEven(sum, count);
            for (const TilePos corner : kCorners) {
                const std::int32_t x = tile.x + corner.x;
                const std::int32_t y = tile.y + corner.y;
                if (!ignoreElevate && depth < kIgnoreElevateDepth && !canElevate(terrain, x, y)) {
                    continue;
                }
                const std::int32_t height = remakeAt(terrain, x, y);
                const std::int32_t flattened = roundHalfEven(average + height, 2);
                if (flattened != height) {
                    terrain.setVertexHeight(x, y, scaleMapHeight(static_cast<std::uint8_t>(flattened)));
                    dirty.include(x, y, TerrainDirtyMask::Height);
                }
            }
            if (depth == kMaxDepth) {
                return;
            }
            for (std::int32_t dy = -1; dy <= 1; ++dy) {
                for (std::int32_t dx = -1; dx <= 1; ++dx) {
                    const TilePos next{tile.x + dx, tile.y + dy};
                    if (wasWalkable[static_cast<std::size_t>((dy + 1) * 3 + dx + 1)] &&
                        !heightAllowsWalking(
                            tileSurroundings(terrain, next.x, next.y, HeightScale::Terrain).cornerHeights,
                            HeightScale::Terrain)) {
                        flatten(terrain, rules, next, depth + 1, ignoreElevate, dirty);
                    }
                }
            }
        }

    }

    void flattenTile(Terrain& terrain, const PassabilityRules& rules, TilePos tile, TerrainDirty& dirty,
                     bool ignoreElevate) {
        flatten(terrain, rules, tile, 0, ignoreElevate, dirty);
    }

    void World::flattenSiteTile(TilePos tile) {
        flattenTile(m_terrainState.legacyTerrain(), passabilityRules(), tile, m_terrainState.legacyPending());
    }

}
