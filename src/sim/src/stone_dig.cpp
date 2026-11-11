#include <kr/sim/stone_dig.hpp>
#include <kr/sim/terrain_flatten.hpp>

#include <array>
#include <cstdint>
#include <optional>

namespace kr::sim {

    namespace {

        constexpr std::array<TilePos, 4> kCorners{{{0, 0}, {1, 0}, {0, 1}, {1, 1}}};

        // KaM Remake's stone-to-ground transitions exist only for these kinds.
        [[nodiscard]] bool isStoneGround(TerrainKind kind) noexcept {
            return kind == TerrainKind::Grass || kind == TerrainKind::CoastSand ||
                   kind == TerrainKind::Dirt || kind == TerrainKind::Snow || kind == TerrainKind::SnowOnDirt;
        }

    }

    TerrainKind stoneGroundOfCorners(TerrainKind bottomLeft, TerrainKind bottomRight, TerrainKind topLeft,
                                     TerrainKind topRight) noexcept {
        for (const TerrainKind kind : {bottomLeft, bottomRight, topLeft, topRight}) {
            if (isStoneGround(kind)) {
                return kind;
            }
        }
        return TerrainKind::Grass;
    }

    TerrainKind stoneGroundKind(const Terrain& terrain, TilePos stone) noexcept {
        const TilePos stand{stone.x, stone.y + 1};
        if (!terrain.containsTile(stand.x, stand.y)) {
            return TerrainKind::Grass;
        }
        return stoneGroundOfCorners(terrain.kindAt(stand.x, stand.y + 1),
                                    terrain.kindAt(stand.x + 1, stand.y + 1),
                                    terrain.kindAt(stand.x, stand.y), terrain.kindAt(stand.x + 1, stand.y));
    }

    bool digStone(Terrain& terrain, const PassabilityRules& rules, TilePos stone, TerrainDirty& dirty) {
        const std::optional<data::Deposit> deposit = decodeDeposit(terrain.depositAt(stone.x, stone.y));
        if (!deposit || deposit->resource != data::DepositResource::Stone || deposit->exhausted) {
            return false;
        }
        if (deposit->stage > 1) {
            data::Deposit lowered = *deposit;
            --lowered.stage;
            terrain.setDeposit(stone.x, stone.y, encodeDeposit(lowered));
        } else {
            const TerrainKind ground = stoneGroundKind(terrain, stone);
            terrain.setDeposit(stone.x, stone.y, kDepositNone);
            for (const TilePos corner : kCorners) {
                const std::int32_t x = stone.x + corner.x;
                const std::int32_t y = stone.y + corner.y;
                if (terrain.kindAt(x, y) != ground) {
                    terrain.setVertexKind(x, y, ground);
                    dirty.include(x, y, TerrainDirtyMask::Kind);
                }
            }
        }
        // The tile's top-left vertex stands for the tile, as for a field.
        dirty.include(stone.x, stone.y, TerrainDirtyMask::Deposit);
        flattenTile(terrain, rules, stone, dirty, true);
        return true;
    }

}
