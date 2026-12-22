#include <kr/sim/ground_derive.hpp>
#include <kr/sim/stone_dig.hpp>
#include <kr/sim/terrain_state.hpp>

#include <array>
#include <cstdint>
#include <vector>

namespace kr::sim {

    namespace {

        // The tiles that hold a deposit of `resource`, row-major.
        [[nodiscard]] std::vector<TilePos> tilesWith(const Terrain& terrain, data::DepositResource resource) {
            std::vector<TilePos> tiles;
            for (std::int32_t y = 0; y < terrain.height(); ++y) {
                for (std::int32_t x = 0; x < terrain.width(); ++x) {
                    const auto deposit = decodeDeposit(terrain.depositAt(x, y));
                    if (deposit && deposit->resource == resource) {
                        tiles.push_back({x, y});
                    }
                }
            }
            return tiles;
        }

        constexpr std::array<TilePos, 4> kCorners{{{0, 0}, {1, 0}, {0, 1}, {1, 1}}};

    }

    void deriveGround(Terrain& terrain, const PassabilityRules& rules) {
        terrain.resetGround();
        // Before the stone, which decides at a vertex the two share.
        for (const TilePos tile : tilesWith(terrain, data::DepositResource::Coal)) {
            for (const TilePos corner : kCorners) {
                terrain.setVertexGround(tile.x + corner.x, tile.y + corner.y, TerrainKind::Dirt);
            }
        }
        const std::vector<TilePos> stones = tilesWith(terrain, data::DepositResource::Stone);
        if (stones.empty()) {
            return;
        }
        TerrainState scratch(terrain, rules);
        // South to north: the ground of a spent tile is read from the tile south of it, which is then mined.
        // Up to four tiles share a vertex and the one spent last decides it, so the order is fixed.
        for (std::int32_t y = terrain.height() - 1; y >= 0; --y) {
            for (std::int32_t x = 0; x < terrain.width(); ++x) {
                const auto deposit = decodeDeposit(terrain.depositAt(x, y));
                if (!deposit || deposit->resource != data::DepositResource::Stone) {
                    continue;
                }
                while (digStone(scratch, {x, y})) {
                    scratch.clearJournals();
                }
            }
        }
        // Only vertices of stone tiles: the flatten of a dig also moves vertices further out, where there is
        // no mountain.
        for (const TilePos tile : stones) {
            for (const TilePos corner : kCorners) {
                const std::int32_t x = tile.x + corner.x;
                const std::int32_t y = tile.y + corner.y;
                terrain.setVertexGround(x, y, scratch.terrain().kindAt(x, y));
                terrain.setVertexTarget(x, y, scratch.terrain().heightAt(x, y));
            }
        }
    }

}
