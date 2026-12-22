#include "dig_ground.hpp"

#include <kr/sim/passability.hpp>
#include <kr/sim/stone_dig.hpp>
#include <kr/sim/terrain_state.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>

namespace kr::sim {

    namespace {

        constexpr std::array<TilePos, 4> kCorners{{{0, 0}, {1, 0}, {0, 1}, {1, 1}}};

        // KaM Remake's stone-to-ground transitions exist only for these kinds.
        [[nodiscard]] bool isStoneGround(TerrainKind kind) noexcept {
            return kind == TerrainKind::Grass || kind == TerrainKind::CoastSand ||
                   kind == TerrainKind::Dirt || kind == TerrainKind::Snow || kind == TerrainKind::SnowOnDirt;
        }

        // Which tiles of the 3 x 3 around `centre` can be walked, row-major. Computed from the terrain,
        // not read from the cache: an earlier change in the tick leaves the cache stale.
        [[nodiscard]] std::array<bool, 9> walkableAround(const TerrainState& state, TilePos centre) noexcept {
            const Terrain& terrain = state.terrain();
            std::array<bool, 9> walkable{};
            for (std::size_t i = 0; i < walkable.size(); ++i) {
                const std::int32_t x = centre.x + static_cast<std::int32_t>(i % 3) - 1;
                const std::int32_t y = centre.y + static_cast<std::int32_t>(i / 3) - 1;
                walkable[i] = terrain.containsTile(x, y) &&
                              (computePassability(tileSurroundings(terrain, x, y, HeightScale::Terrain),
                                                  state.rules()) &
                               passabilityBit(Passability::Walk)) != 0;
            }
            return walkable;
        }

        // Takes back moves of this hit until no tile around `stone` that was walkable is too steep to walk.
        // A corner with its last stone unit (units == 1) keeps its move, as no later hit would make it.
        void keepWalkable(TerrainState& state, TilePos stone, const std::array<bool, 9>& wasWalkable,
                          const std::array<std::int32_t, 4>& units,
                          const std::array<std::uint8_t, 4>& before) noexcept {
            const Terrain& terrain = state.terrain();
            // A move taken back can leave another tile too steep, so repeat until nothing changes; each
            // corner goes back at most once.
            for (bool changed = true; changed;) {
                changed = false;
                for (std::size_t i = 0; i < wasWalkable.size(); ++i) {
                    const std::int32_t x = stone.x + static_cast<std::int32_t>(i % 3) - 1;
                    const std::int32_t y = stone.y + static_cast<std::int32_t>(i / 3) - 1;
                    if (!wasWalkable[i] ||
                        heightAllowsWalking(
                            tileSurroundings(terrain, x, y, HeightScale::Terrain).cornerHeights,
                            HeightScale::Terrain)) {
                        continue;
                    }
                    for (std::size_t c = 0; c < kCorners.size(); ++c) {
                        const std::int32_t vx = stone.x + kCorners[c].x;
                        const std::int32_t vy = stone.y + kCorners[c].y;
                        if (units[c] > 1 && vx >= x && vx <= x + 1 && vy >= y && vy <= y + 1) {
                            changed = state.setHeight(vx, vy, before[c]) || changed;
                        }
                    }
                }
            }
        }

    }

    TerrainKind stoneGroundOfCorners(TerrainKind bottomLeft, TerrainKind bottomRight, TerrainKind topLeft,
                                     TerrainKind topRight) noexcept {
        // Only a single plain ground, alone or in transition with stone, is taken over; any mix falls back
        // to grass, so a mixed edge (grass above, snow below) does not leak its second kind.
        std::optional<TerrainKind> ground;
        for (const TerrainKind kind : {bottomLeft, bottomRight, topLeft, topRight}) {
            if (kind == TerrainKind::Stone) {
                continue;
            }
            if (!isStoneGround(kind) || (ground && *ground != kind)) {
                return TerrainKind::Grass;
            }
            ground = kind;
        }
        return ground.value_or(TerrainKind::Grass);
    }

    bool digStone(TerrainState& state, TilePos stone) {
        const Terrain& terrain = state.terrain();
        const std::optional<data::Deposit> deposit = decodeDeposit(terrain.depositAt(stone.x, stone.y));
        if (!deposit || deposit->resource != data::DepositResource::Stone || deposit->exhausted) {
            return false;
        }
        // Counted before the hit, so the hit that takes the last stone at a corner moves it all the way.
        std::array<std::int32_t, kCorners.size()> units{};
        for (std::size_t i = 0; i < kCorners.size(); ++i) {
            units[i] = stoneUnitsAt(terrain, stone.x + kCorners[i].x, stone.y + kCorners[i].y);
        }
        const std::array<bool, 9> wasWalkable = walkableAround(state, stone);
        if (deposit->stage > 1) {
            data::Deposit lowered = *deposit;
            --lowered.stage;
            state.setDeposit(stone.x, stone.y, encodeDeposit(lowered));
        } else {
            state.setDeposit(stone.x, stone.y, kDepositNone);
            uncoverGround(state, stone);
        }
        // Each hit takes its share of the way left to the target, so the end shape does not depend on the
        // order of the hits.
        std::array<std::uint8_t, kCorners.size()> before{};
        for (std::size_t i = 0; i < kCorners.size(); ++i) {
            const std::int32_t x = stone.x + kCorners[i].x;
            const std::int32_t y = stone.y + kCorners[i].y;
            before[i] = terrain.heightAt(x, y);
            const std::int32_t height = before[i];
            const std::int32_t way = terrain.targetAt(x, y) - height;
            const std::int32_t step = (2 * std::abs(way) + units[i]) / (2 * units[i]);
            state.setHeight(x, y, static_cast<std::uint8_t>(way < 0 ? height - step : height + step));
        }
        keepWalkable(state, stone, wasWalkable, units, before);
        return true;
    }

}
