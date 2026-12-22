#include "build_progress.hpp"

#include <kr/core/random.hpp>
#include <kr/data/house_footprint.hpp>
#include <kr/sim/rng_domain.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <variant>

// Builders hit a Wood or Stone site from the cells around it (economy-g2-construction.md S12, S13, S19).

namespace kr::sim {

    namespace {

        // S13: the wind-up and the swing the hit starts, 11 ticks a hit as measured in Remake
        // (economy-construction-hit-ticks.md); the next wind-up starts as the swing ends.
        constexpr std::array<std::uint16_t, 2> kHitStageTicks = {5, 6};
        // The stay that turns the builder to the house on arrival at a spot, before the first wind-up.
        constexpr std::uint16_t kTurnTicks = 1;
        // S14: the progress one hit adds.
        constexpr std::int32_t kProgressPerHit = 5;
        // R2: the damage one repair hit takes away.
        constexpr std::int32_t kRepairPerHit = 5;
        using detail::kProgressPerWare;

        // S12: the sides in hitSpots order, each with the builder's facing toward the house.
        struct Side {
            std::int32_t dx;
            std::int32_t dy;
            Direction facing;
        };
        constexpr std::array<Side, 4> kSides = {Side{0, -1, Direction::S}, Side{1, 0, Direction::W},
                                                Side{0, 1, Direction::N}, Side{-1, 0, Direction::E}};

        struct HitSpot {
            TilePos tile;
            Direction facing;
        };

        [[nodiscard]] HitSpot hitSpotAt(const data::HouseTypeDefinition& type, const House& site,
                                        std::uint8_t index) {
            HitSpot spot{};
            std::uint8_t tile = 0;
            data::forEachFootprintTile(
                type, site.x, site.y, [&](data::FootprintTile at, data::HousePlanTile) {
                    if (tile++ == index / 4) {
                        const Side& side = kSides[index % 4];
                        spot = HitSpot{.tile = {.x = at.x + side.dx, .y = at.y + side.dy},
                                       .facing = side.facing};
                    }
                });
            return spot;
        }

    }

    std::uint64_t World::hitSpotsOf(const House& site, const Unit& unit) const {
        const data::HouseTypeDefinition& type = m_houseTypes.types[site.type];
        const Passability passability = passabilityOf(unit.type);
        std::uint64_t spots = 0;
        std::uint8_t tile = 0;
        data::forEachFootprintTile(type, site.x, site.y, [&](data::FootprintTile at, data::HousePlanTile) {
            for (std::uint8_t side = 0; side < kSides.size(); ++side) {
                const std::int32_t x = at.x + kSides[side].dx;
                const std::int32_t y = at.y + kSides[side].dy;
                const std::int32_t row = y - site.y + static_cast<std::int32_t>(data::kHousePlanPositionRow);
                const std::int32_t column =
                    x - site.x + static_cast<std::int32_t>(data::kHousePlanPositionColumn);
                const auto size = static_cast<std::int32_t>(data::kHousePlanSize);
                const bool inside =
                    row >= 0 && row < size && column >= 0 && column < size &&
                    type.plan[static_cast<std::size_t>(row)][static_cast<std::size_t>(column)] !=
                        data::HousePlanTile::None;
                if (!inside && x >= 0 && y >= 0 && x < terrain().width() && y < terrain().height() &&
                    m_terrainState.passability().passable(x, y, passability)) {
                    spots |= std::uint64_t{1} << (tile * 4U + side);
                }
            }
            ++tile;
        });
        return spots;
    }

    void World::updateHit(EntityId<Unit> id, Unit& unit, BuildTask& task) {
        House* site = m_houses.isAlive(task.site) ? m_houses.get(task.site) : nullptr;
        // R2: a repair ends once the house is undamaged or its flag is off, checked at every step.
        const bool gone = task.repair ? site == nullptr || site->buildState != BuildState::Done ||
                                            !site->repair || site->damage == 0
                                      : site == nullptr || (site->buildState != BuildState::Wood &&
                                                            site->buildState != BuildState::Stone);
        if (gone) {
            dropBuild(id);
            return;
        }
        // S14, S17: wood in slot 0 feeds the Wood phase, stone in slot 1 the Stone phase; a cycle starts only
        // while the site holds a ware of its phase or has started a band, else the site is dry. A repair
        // takes no wares.
        const std::size_t slot = site->buildState == BuildState::Wood ? 0 : 1;
        const bool bandStarted = site->progress % kProgressPerWare != 0;
        if (!task.repair && (task.phase == BuildPhase::Approach || task.hitStage == 0) && !bandStarted &&
            site->wareIn[slot] == 0) {
            dropBuild(id);
            return;
        }
        const data::HouseTypeDefinition& type = m_houseTypes.types[site->type];
        if (task.phase == BuildPhase::Approach) {
            if (task.hitsLeft == 0) {
                // S12: the candidates the builder can reach, but its own cell, and one random pick.
                const Passability passability = passabilityOf(unit.type);
                const AreaId area =
                    m_terrainState.passability().walkConnectAt(unit.tile.x, unit.tile.y, passability);
                std::array<std::uint8_t, kMaxHitSpots> picks{};
                std::int32_t count = 0;
                for (std::uint8_t index = 0; index < kMaxHitSpots; ++index) {
                    const TilePos tile = hitSpotAt(type, *site, index).tile;
                    if (((task.hitSpots >> index) & 1U) != 0 && tile != unit.tile && area != kNoArea &&
                        m_terrainState.passability().walkConnectAt(tile.x, tile.y, passability) == area) {
                        picks[static_cast<std::size_t>(count++)] = index;
                    }
                }
                if (count == 0) {
                    dropBuild(id);
                    return;
                }
                core::RandomStream random(core::RngKey{.seed = m_seed,
                                                       .domain = static_cast<std::uint16_t>(RngDomain::Work),
                                                       .salt = static_cast<std::uint16_t>(WorkSalt::HitSpot),
                                                       .subject = id.slot,
                                                       .nonce = m_tick});
                task.hitSpot = picks[static_cast<std::size_t>(random.below(count))];
                task.hitsLeft = kHitsPerSpot;
                task.walking = false;
            }
            const HitSpot spot = hitSpotAt(type, *site, task.hitSpot);
            if (unit.tile != spot.tile) {
                if (task.walking || !walkUnitTo(id, RouteGoal{.target = spot.tile})) {
                    dropBuild(id);
                    return;
                }
                task.walking = true;
                return;
            }
            task.walking = false;
            task.phase = BuildPhase::Hit;
            task.hitStage = 0;
            unit.direction = spot.facing;
            unit.action = StayAction{.ticksLeft = kTurnTicks, .locked = true};
            return;
        }
        // S13: the hit lands as the swing starts.
        const std::uint8_t stage = task.hitStage;
        const data::HouseBuildCost cost =
            site->type < m_houseEconomy.size() ? m_houseEconomy[site->type].cost : data::HouseBuildCost{};
        if (stage == 1 && task.repair) {
            site->damage = std::max(site->damage - kRepairPerHit, 0);
        } else if (stage == 1) {
            // S14: a band's first hit takes its ware; one another builder took this tick ends the task.
            if (!bandStarted && site->wareIn[slot] == 0) {
                dropBuild(id);
                return;
            }
            // S2: the footprint turns House as the first hit in Stone starts.
            if (site->buildState == BuildState::Stone) {
                lockSiteFootprint(*site);
            }
            if (!bandStarted) {
                --site->wareIn[slot];
            }
            site->progress += kProgressPerHit;
            // S15: Wood until the wood cost is built in.
            if (site->buildState == BuildState::Wood && site->progress >= cost.wood * kProgressPerWare) {
                site->buildState = BuildState::Stone;
            }
        }
        unit.action = StayAction{.ticksLeft = kHitStageTicks[stage],
                                 .locked = true,
                                 .anim = data::UnitAction::Work,
                                 .animate = true};
        if (stage == 0) {
            unit.animStep = 0;
        }
        task.hitStage = static_cast<std::uint8_t>((stage + 1) % kHitStageTicks.size());
        // S12: the spot's last hit picks the next spot as its swing ends.
        if (stage == 1 && --task.hitsLeft == 0) {
            task.phase = BuildPhase::Approach;
        }
        if (stage == 1 && !task.repair && site->progress >= (cost.wood + cost.stone) * kProgressPerWare) {
            // S15: the last hit completes the site and ends this task with the others on it (S19).
            completeSite(*site);
        }
    }

}
