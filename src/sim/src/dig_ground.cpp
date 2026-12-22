#include "dig_ground.hpp"

#include <kr/sim/terrain_state.hpp>

#include <array>
#include <cstddef>
#include <optional>

namespace kr::sim {

    namespace {

        constexpr std::array<TilePos, 4> kCorners{{{0, 0}, {1, 0}, {0, 1}, {1, 1}}};
        constexpr std::array<TilePos, 8> kNeighbours{
            {{-1, -1}, {0, -1}, {1, -1}, {-1, 0}, {1, 0}, {-1, 1}, {0, 1}, {1, 1}}};

        [[nodiscard]] std::int32_t stoneUnitsOn(const Terrain& terrain, std::int32_t x,
                                                std::int32_t y) noexcept {
            if (!terrain.containsTile(x, y)) {
                return 0;
            }
            const std::optional<data::Deposit> deposit = decodeDeposit(terrain.depositAt(x, y));
            return deposit && deposit->resource == data::DepositResource::Stone ? deposit->stage : 0;
        }

    }

    std::int32_t stoneUnitsAt(const Terrain& terrain, std::int32_t x, std::int32_t y) noexcept {
        return stoneUnitsOn(terrain, x - 1, y - 1) + stoneUnitsOn(terrain, x, y - 1) +
               stoneUnitsOn(terrain, x - 1, y) + stoneUnitsOn(terrain, x, y);
    }

    void uncoverGround(TerrainState& state, TilePos tile) {
        const Terrain& terrain = state.terrain();
        // A mine may still be placed beside a spent tile, as in the original, but a change of a corner kind
        // drops the mine-site bits of every tile sharing that corner.
        std::array<std::uint8_t, kNeighbours.size()> sites{};
        for (std::size_t i = 0; i < kNeighbours.size(); ++i) {
            const TilePos next{tile.x + kNeighbours[i].x, tile.y + kNeighbours[i].y};
            if (terrain.containsTile(next.x, next.y)) {
                sites[i] = terrain.mineSiteAt(next.x, next.y);
            }
        }
        for (const TilePos corner : kCorners) {
            const std::int32_t x = tile.x + corner.x;
            const std::int32_t y = tile.y + corner.y;
            const TerrainKind kind =
                stoneUnitsAt(terrain, x, y) > 0 ? TerrainKind::Stone : terrain.groundAt(x, y);
            state.setKind(x, y, kind);
        }
        for (std::size_t i = 0; i < kNeighbours.size(); ++i) {
            const TilePos next{tile.x + kNeighbours[i].x, tile.y + kNeighbours[i].y};
            if (terrain.containsTile(next.x, next.y)) {
                state.setMineSite(next.x, next.y, sites[i]);
            }
        }
    }

}
