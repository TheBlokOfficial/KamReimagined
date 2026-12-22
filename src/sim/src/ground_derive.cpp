#include "dig_ground.hpp"

#include <kr/sim/ground_derive.hpp>
#include <kr/sim/stone_dig.hpp>
#include <kr/sim/terrain_flatten.hpp>
#include <kr/sim/terrain_state.hpp>

#include <array>
#include <cstdint>
#include <optional>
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

        // The ground of the tile south of `tile`, Grass when there is none.
        [[nodiscard]] TerrainKind groundSouthOf(const Terrain& terrain, TilePos tile) noexcept {
            const TilePos south{tile.x, tile.y + 1};
            if (!terrain.containsTile(south.x, south.y)) {
                return TerrainKind::Grass;
            }
            return stoneGroundOfCorners(
                terrain.kindAt(south.x, south.y + 1), terrain.kindAt(south.x + 1, south.y + 1),
                terrain.kindAt(south.x, south.y), terrain.kindAt(south.x + 1, south.y));
        }

        // Mines one unit of stone the way KaM Remake shapes a quarried mountain: a spent tile takes the
        // ground south of it and every unit flattens the tile. That is the shape the maps were made for, so
        // it is what their mountains are taken to stand on. False when the tile holds no stone.
        bool quarryOnce(TerrainState& state, TilePos tile) {
            const Terrain& terrain = state.terrain();
            const std::optional<data::Deposit> deposit = decodeDeposit(terrain.depositAt(tile.x, tile.y));
            if (!deposit || deposit->resource != data::DepositResource::Stone) {
                return false;
            }
            if (deposit->stage > 1) {
                data::Deposit lowered = *deposit;
                --lowered.stage;
                state.setDeposit(tile.x, tile.y, encodeDeposit(lowered));
            } else {
                const TerrainKind ground = groundSouthOf(terrain, tile);
                state.setDeposit(tile.x, tile.y, kDepositNone);
                for (const TilePos corner : kCorners) {
                    const std::int32_t x = tile.x + corner.x;
                    const std::int32_t y = tile.y + corner.y;
                    // Written as Stone rather than kept: maps imported from KaM Remake can store another kind
                    // at a stone deposit's corner (editor kinds drift from the tiles), which would show
                    // there.
                    state.setKind(x, y, stoneUnitsAt(terrain, x, y) > 0 ? TerrainKind::Stone : ground);
                }
            }
            flattenTile(state, tile, true);
            return true;
        }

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
                while (quarryOnce(scratch, {x, y})) {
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
