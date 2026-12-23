#include <kr/mapdoc/deposit_veins.hpp>
#include <kr/sim/world.hpp>

#include <array>
#include <cstddef>
#include <optional>

namespace kr::mapdoc {

    namespace {

        constexpr std::int32_t kPoint = 256;

        // Wares one dig of each mined resource gives, in VeinResource's order: a quarry gets several
        // stones from one stage of a tile.
        std::array<std::int32_t, 4> waresPerDig(const sim::World& world) {
            std::array<std::int32_t, 4> wares{1, 1, 1, 1};
            for (const data::HouseEconomy& house : world.houseEconomy()) {
                if (house.oreArea) {
                    wares[static_cast<std::size_t>(house.oreArea->ore)] = house.resProduction;
                }
                for (const data::FieldWork& work : house.fieldWork) {
                    if (work.kind == data::FieldWorkKind::Stone) {
                        wares[static_cast<std::size_t>(VeinResource::Stone)] = house.resProduction;
                    }
                }
            }
            return wares;
        }

    }

    std::vector<DepositVein> depositVeins(const sim::World& world) {
        const sim::Terrain& terrain = world.terrain();
        const std::int32_t width = terrain.width();
        const std::int32_t height = terrain.height();
        const auto indexOf = [width](std::int32_t x, std::int32_t y) {
            return static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
                   static_cast<std::size_t>(x);
        };
        const auto tiles = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);

        std::vector<std::int32_t> fish(tiles, 0);
        world.units().forEachAlive([&](sim::EntityId<sim::Unit>, const sim::Unit& unit) {
            if (unit.fishCount > 0 && terrain.containsTile(unit.tile.x, unit.tile.y)) {
                fish[indexOf(unit.tile.x, unit.tile.y)] += unit.fishCount;
            }
        });

        const std::array<std::int32_t, 4> wares = waresPerDig(world);
        std::vector<DepositVein> veins;
        std::vector<std::uint8_t> seen;
        std::vector<sim::TilePos> open;
        for (int number = 0; number <= static_cast<int>(VeinResource::Fish); ++number) {
            const auto resource = static_cast<VeinResource>(number);
            // What the tile adds to a vein of `resource`; nothing when it is no part of one.
            const auto yield = [&](std::int32_t x, std::int32_t y) -> std::optional<std::int32_t> {
                if (resource == VeinResource::Fish) {
                    if (!world.passability().passable(x, y, sim::Passability::Fish)) {
                        return std::nullopt;
                    }
                    return fish[indexOf(x, y)];
                }
                const std::optional<data::Deposit> deposit = sim::decodeDeposit(terrain.depositAt(x, y));
                if (!deposit || deposit->exhausted || static_cast<int>(deposit->resource) != number) {
                    return std::nullopt;
                }
                return deposit->stage * wares[static_cast<std::size_t>(number)];
            };
            seen.assign(tiles, 0);
            for (std::int32_t startY = 0; startY < height; ++startY) {
                for (std::int32_t startX = 0; startX < width; ++startX) {
                    if (seen[indexOf(startX, startY)] != 0 || !yield(startX, startY)) {
                        continue;
                    }
                    std::int64_t count = 0;
                    std::int64_t sumX = 0;
                    std::int64_t sumY = 0;
                    std::int32_t amount = 0;
                    seen[indexOf(startX, startY)] = 1;
                    open.assign(1, {startX, startY});
                    while (!open.empty()) {
                        const sim::TilePos tile = open.back();
                        open.pop_back();
                        ++count;
                        sumX += tile.x;
                        sumY += tile.y;
                        amount += *yield(tile.x, tile.y);
                        for (std::int32_t y = tile.y - 1; y <= tile.y + 1; ++y) {
                            for (std::int32_t x = tile.x - 1; x <= tile.x + 1; ++x) {
                                if (terrain.containsTile(x, y) && seen[indexOf(x, y)] == 0 && yield(x, y)) {
                                    seen[indexOf(x, y)] = 1;
                                    open.push_back({x, y});
                                }
                            }
                        }
                    }
                    if (count > 1 && amount > 0) {
                        veins.push_back(
                            {.resource = resource,
                             .amount = amount,
                             .centreX = static_cast<std::int32_t>(sumX * kPoint / count) + kPoint / 2,
                             .centreY = static_cast<std::int32_t>(sumY * kPoint / count) + kPoint / 2});
                    }
                }
            }
        }
        return veins;
    }

}
