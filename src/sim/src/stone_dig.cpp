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

        [[nodiscard]] bool holdsStone(const Terrain& terrain, std::int32_t x, std::int32_t y) noexcept {
            if (!terrain.containsTile(x, y)) {
                return false;
            }
            const std::optional<data::Deposit> deposit = decodeDeposit(terrain.depositAt(x, y));
            return deposit && deposit->resource == data::DepositResource::Stone;
        }

        // A vertex is stone while any of the up to four tiles around it still holds a stone deposit: the
        // spent tile then blends into the remaining stone along that edge or corner, as Remake's transition
        // tiles do, instead of showing plain ground against a full stone tile.
        [[nodiscard]] bool vertexUnderStone(const Terrain& terrain, std::int32_t x, std::int32_t y) noexcept {
            return holdsStone(terrain, x - 1, y - 1) || holdsStone(terrain, x, y - 1) ||
                   holdsStone(terrain, x - 1, y) || holdsStone(terrain, x, y);
        }

    }

    TerrainKind stoneGroundOfCorners(TerrainKind bottomLeft, TerrainKind bottomRight, TerrainKind topLeft,
                                     TerrainKind topRight) noexcept {
        // Remake reads the ground from the tile below and knows it only when that tile is one plain ground
        // or that ground's stone transition; any mix falls back to grass. A mixed edge tile (grass above,
        // snow below) must not leak its second kind up the mined column.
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
                // Written as Stone rather than kept: maps imported from KaM Remake can store another kind at
                // a stone deposit's corner (editor kinds drift from the tiles), which would show there.
                const TerrainKind kind = vertexUnderStone(terrain, x, y) ? TerrainKind::Stone : ground;
                if (terrain.kindAt(x, y) != kind) {
                    terrain.setVertexKind(x, y, kind);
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
