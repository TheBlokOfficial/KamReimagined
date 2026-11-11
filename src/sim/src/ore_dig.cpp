#include <kr/sim/ore_dig.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>

namespace kr::sim {

    namespace {

        constexpr std::array<TilePos, 4> kCorners{{{0, 0}, {1, 0}, {0, 1}, {1, 1}}};

        [[nodiscard]] std::optional<data::Deposit> oreAt(const Terrain& terrain, std::int32_t x,
                                                         std::int32_t y, data::DepositResource ore) noexcept {
            const std::optional<data::Deposit> deposit = decodeDeposit(terrain.depositAt(x, y));
            if (!deposit || deposit->resource != ore || deposit->exhausted) {
                return std::nullopt;
            }
            return deposit;
        }

    }

    std::vector<TilePos> oreCandidates(const Terrain& terrain, TilePos centre, const data::OreArea& area) {
        const std::int32_t x0 = centre.x - area.left;
        const std::int32_t y0 = centre.y - area.top;
        const std::int32_t x1 = centre.x + area.right;
        const std::int32_t y1 = centre.y + area.bottom;
        std::vector<TilePos> tiles;
        std::uint8_t best = 0;
        for (std::int32_t y = std::max(y0, 0); y <= std::min(y1, terrain.height() - 1); ++y) {
            for (std::int32_t x = std::max(x0, 0); x <= std::min(x1, terrain.width() - 1); ++x) {
                const std::optional<data::Deposit> deposit = oreAt(terrain, x, y, area.ore);
                if (!deposit || deposit->stage < best) {
                    continue;
                }
                // D2: a poorer stage counts only farther in from the unclipped rect's edge (stage 1 by 2
                // tiles, stage 2 by 1).
                const std::int32_t margin = std::max(0, 3 - deposit->stage);
                if (x < x0 + margin || x > x1 - margin || y < y0 + margin || y > y1 - margin) {
                    continue;
                }
                if (deposit->stage > best) {
                    best = deposit->stage;
                    tiles.clear();
                }
                tiles.push_back({.x = x, .y = y});
            }
        }
        return tiles;
    }

    bool digOre(Terrain& terrain, TilePos tile, data::DepositResource ore, TerrainDirty& dirty) {
        if (!terrain.containsTile(tile.x, tile.y)) {
            return false;
        }
        const std::optional<data::Deposit> deposit = oreAt(terrain, tile.x, tile.y, ore);
        if (!deposit) {
            return false;
        }
        if (deposit->stage > 1) {
            data::Deposit lowered = *deposit;
            --lowered.stage;
            terrain.setDeposit(tile.x, tile.y, encodeDeposit(lowered));
        } else if (ore != data::DepositResource::Coal) {
            // Iron and gold keep a spent mountain look; the tile stays a deposit.
            terrain.setDeposit(tile.x, tile.y,
                               encodeDeposit({.resource = ore, .stage = 0, .exhausted = true}));
        } else {
            terrain.setDeposit(tile.x, tile.y, kDepositNone);
            for (const TilePos corner : kCorners) {
                const std::int32_t x = tile.x + corner.x;
                const std::int32_t y = tile.y + corner.y;
                if (terrain.kindAt(x, y) != TerrainKind::Dirt) {
                    terrain.setVertexKind(x, y, TerrainKind::Dirt);
                    dirty.include(x, y, TerrainDirtyMask::Kind);
                }
            }
        }
        // The tile's top-left vertex stands for the tile, as for a field.
        dirty.include(tile.x, tile.y, TerrainDirtyMask::Deposit);
        return true;
    }

}
