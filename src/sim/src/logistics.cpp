#include "door_walk.hpp"
#include "footprint_pos.hpp"
#include "kr/core/random.hpp"
#include "kr/sim/rng_domain.hpp"
#include "kr/sim/world.hpp"
#include "logistics_cost.hpp"
#include "ware_slot.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <vector>

// The assignment pass, economy-g1-logistics.md L9-L16 (ADR-0015 pkt 9); its costing is in
// logistics_cost.hpp.
namespace kr::sim {

    using detail::Bid;
    using detail::chooseBest;
    using detail::FreeCarrier;
    using detail::kNoiseRange;
    using detail::kStoreExtra;
    using detail::kTile;
    using detail::Pair;

    void World::updateLogistics() {
        const auto walkArea = [this](TilePos tile) {
            return terrain().containsTile(tile.x, tile.y)
                       ? m_terrainState.passability().walkConnectAt(tile.x, tile.y, Passability::Walk)
                       : kNoArea;
        };
        const auto exactLeg = [this](TilePos from, TilePos to, RouteMode mode) {
            return detail::exactLength(from, to, [&] { return routeLength100(from, to, mode); });
        };
        // L11: a carrier walks to the offer by road first, on foot without a road route.
        const auto carrierLeg = [&](const FreeCarrier& carrier, const Pair& pair) {
            return exactLeg(carrier.start, pair.from,
                            roadConnected(carrier.start, pair.from) ? RouteMode::Road : RouteMode::Free);
        };
        // Both still live: the pass's own assignments use offers and demands up.
        const auto open = [this](const Pair& pair) {
            return offeredWares(pair.source, pair.ware) > 0 &&
                   (pair.targetUnit.empty() ? openDemand(pair.target, pair.ware) > 0
                                            : builderDemandOpen(pair.targetUnit, pair.ware) ||
                                                  foodDemandOpen(pair.targetUnit, pair.ware));
        };
        // G2 L4: the carrier leaves the road for a builder, so that leg is on foot. A case A pair has no such
        // leg (G5 R6, KaM Remake skips it in the exact phase too); the pass required a road there already.
        const auto demandLeg = [&](const Pair& pair) {
            return pair.noDistance ? std::optional<std::int64_t>(0)
                                   : exactLeg(pair.from, pair.to,
                                              pair.targetUnit.empty() ? RouteMode::Road : RouteMode::Free);
        };
        const auto fastDemandLeg = [](const Pair& pair) {
            return pair.noDistance ? 0 : diagLength100(pair.from, pair.to);
        };
        // Tie-break key of the demand; a builder's never equals a house's.
        const auto demandKey = [](const Pair& pair) {
            return pair.targetUnit.empty() ? pair.target.slot
                                           : (std::uint32_t{1} << 16) | pair.targetUnit.slot;
        };
        // Last tie-break of a site's demands: its slot, so timber before stone, as KaM Remake creates the
        // wood demand first and builders use wood first. Other demands keep 0.
        const auto siteSlot = [this](const Pair& pair) -> std::uint32_t {
            const House* site = pair.targetUnit.empty() ? m_houses.get(pair.target) : nullptr;
            return site != nullptr && site->buildState != BuildState::Done
                       ? static_cast<std::uint32_t>(inputSlot(m_houseEconomy, m_buildWares, *site, pair.ware))
                       : 0;
        };
        // G2 L4: the unit's own tile or one of its 4 straight neighbours lies in the offer's Walk area, as
        // KaM Remake's route check of radius 1 for a unit demand takes the tiles at distance 1 or less; a
        // diagonal neighbour does not count, so a unit cut off by a blocked diagonal step gets nothing.
        const auto besideIn = [&](TilePos tile, AreaId area) {
            const std::array<TilePos, 5> near{{{.x = tile.x, .y = tile.y},
                                               {.x = tile.x, .y = tile.y - 1},
                                               {.x = tile.x - 1, .y = tile.y},
                                               {.x = tile.x + 1, .y = tile.y},
                                               {.x = tile.x, .y = tile.y + 1}}};
            return std::ranges::any_of(near, [&](TilePos candidate) { return walkArea(candidate) == area; });
        };

        struct BuilderDemand {
            EntityId<Unit> id;
            TilePos tile;
            std::uint8_t ware = 0;
        };
        for (std::uint8_t owner = 0; owner < kMaxPlayers; ++owner) {
            std::vector<FreeCarrier> carriers;
            std::vector<BuilderDemand> builders; // G2 L3: open builder demands in slot order
            m_units.forEachAlive([&](EntityId<Unit> id, Unit& unit) {
                // I2, I8: a hungry free serf with an inn to go to eats first; with none it works on.
                if (unit.owner == owner && isFreeCarrier(unit) && !sendToEat(id, unit)) {
                    const TilePos start =
                        unit.insideHouse ? TilePos{.x = unit.next.x, .y = unit.next.y + 1} : unit.next;
                    carriers.push_back(
                        {.id = id, .start = start, .area = standArea(start, Passability::Walk)});
                }
                const auto* task = std::get_if<BuildTask>(&unit.task);
                const std::optional<std::uint8_t> ware =
                    task != nullptr ? buildDemandWare(*task) : std::optional<std::uint8_t>{};
                if (unit.owner == owner && ware && builderDemandOpen(id, *ware)) {
                    builders.push_back({.id = id, .tile = unit.tile, .ware = *ware});
                }
            });
            std::vector<BuilderDemand> warriors; // ADR-0020 §10: open food demands in unit id order
            for (const EntityId<Unit> id : m_foodDemands) {
                if (const Unit& unit = *m_units.get(id); unit.owner == owner) {
                    warriors.push_back({.id = id, .tile = unit.tile});
                }
            }
            if (carriers.empty()) {
                continue;
            }
            std::array<bool, kWareCount> barred{}; // per ware: no store takes it then
            for (std::uint8_t ware = 0; ware < kWareCount; ++ware) {
                barred[ware] = storeBarred(owner, ware);
            }
            const auto reaches = [&carriers](const Pair& pair) {
                return std::ranges::any_of(
                    carriers, [&](const FreeCarrier& c) { return !c.taken && c.area == pair.area; });
            };

            // L15: the possible deliveries, greedily over the offers and the valid demands in slot order.
            std::vector<Pair> pairs;
            std::vector<std::uint16_t> takenCounts; // per pair: open demand the count took
            std::int64_t possible = 0;
            m_houses.forEachAlive([&](EntityId<House> sourceId, const House& source) {
                const TilePos from = doorOf(*this, source);
                if (source.owner != owner || walkArea(from) == kNoArea) {
                    return;
                }
                const bool storeSource = isStore(m_houseTypes, source);
                std::array<std::int32_t, kWareCount> left{}; // per ware: offered pieces no pair took
                for (std::uint8_t ware = 0; ware < kWareCount; ++ware) {
                    std::int32_t& remaining = left[ware];
                    remaining = offeredWares(sourceId, ware);
                    if (remaining == 0) {
                        continue;
                    }
                    m_houses.forEachAlive([&](EntityId<House> targetId, const House& target) {
                        const TilePos to = doorOf(*this, target);
                        const bool storeTarget = isStore(m_houseTypes, target);
                        const std::uint16_t demand = openDemand(targetId, ware);
                        // D4: a house not in Delivery keeps its demands but gets no serf.
                        if (target.owner != owner || targetId == sourceId || demand == 0 ||
                            target.deliveryMode != DeliveryMode::Delivery ||
                            !stockPairAllowed(source, target, ware, source.deliveryMode) ||
                            (storeTarget && barred[ware]) || !roadConnected(from, to)) {
                            return;
                        }
                        const Pair pair{.source = sourceId,
                                        .target = targetId,
                                        .ware = ware,
                                        .from = from,
                                        .to = to,
                                        .area = walkArea(from),
                                        .importance = detail::demandImportance(target)};
                        if (!reaches(pair)) {
                            return;
                        }
                        std::int32_t taken = 0;
                        if (isStockTarget(m_houseTypes, target)) {
                            taken = remaining;
                        } else {
                            std::int32_t untaken = demand;
                            for (std::size_t i = 0; i < pairs.size(); ++i) {
                                if (pairs[i].target == targetId && pairs[i].ware == ware) {
                                    untaken -= takenCounts[i];
                                }
                            }
                            taken = std::min(remaining, std::max(untaken, 0));
                        }
                        remaining -= taken;
                        possible += taken;
                        // L12: the noise of a finished house, a site's terms instead, both with the noise of
                        // the distribution value (G5 R5); case A replaces the distance with a base (R6).
                        const core::RngKey key{.seed = m_seed,
                                               .domain = static_cast<std::uint16_t>(RngDomain::Logistics),
                                               .salt = detail::passSalt(LogisticsSalt::Pass, ware),
                                               .subject = (sourceId.slot << 16) | targetId.slot,
                                               .nonce = m_tick};
                        const std::uint8_t distr = distributionCap(owner, ware, target.type);
                        pairs.push_back(pair);
                        pairs.back().noDistance =
                            detail::sharesScarceOffer(m_houseTypes, m_houseEconomy, m_buildWares, target,
                                                      ware, offeredWares(sourceId, ware));
                        pairs.back().extra =
                            detail::noiseOrSiteExtra(m_houseEconomy, m_buildWares, target, ware, key, distr) +
                            detail::pairExtra(m_houseTypes, m_houseEconomy, m_buildWares, storeSource, target,
                                              ware) +
                            (pairs.back().noDistance ? detail::sharedShareBase(distr) : 0);
                        takenCounts.push_back(static_cast<std::uint16_t>(taken));
                    });
                    // G2 L1, L4: each builder demands one piece, High4, from any offer with a walk route
                    // from the tile below its entrance; unlike a house demand, no road at the door.
                    for (const BuilderDemand& builder : builders) {
                        if (builder.ware != ware || !besideIn(builder.tile, walkArea(from))) {
                            continue;
                        }
                        const Pair pair{.source = sourceId,
                                        .targetUnit = builder.id,
                                        .ware = ware,
                                        .from = from,
                                        .to = builder.tile,
                                        .area = walkArea(from),
                                        .importance = detail::DemandImportance::High4};
                        if (!reaches(pair)) {
                            continue;
                        }
                        std::int32_t untaken = 1;
                        for (std::size_t i = 0; i < pairs.size(); ++i) {
                            if (pairs[i].targetUnit == builder.id) {
                                untaken -= takenCounts[i];
                            }
                        }
                        const std::int32_t taken = std::min(remaining, std::max(untaken, 0));
                        remaining -= taken;
                        possible += taken;
                        const core::RngKey key{.seed = m_seed,
                                               .domain = static_cast<std::uint16_t>(RngDomain::Logistics),
                                               .salt = detail::passSalt(LogisticsSalt::PassBuilder, ware),
                                               .subject = (sourceId.slot << 16) | builder.id.slot,
                                               .nonce = m_tick};
                        pairs.push_back(pair);
                        pairs.back().extra = core::RandomStream(key).below(kNoiseRange) * kTile +
                                             (storeSource ? kStoreExtra : 0);
                        takenCounts.push_back(static_cast<std::uint16_t>(taken));
                    }
                }
                // ADR-0020 F3, §10: one pair per offer and warrior, walked to like a builder, High2. Of the
                // offered food the ware with pieces left and the lowest preference goes; drawn per offer,
                // ware and warrior with the tick as nonce, so every recomputation in a tick costs the same.
                for (const BuilderDemand& warrior : warriors) {
                    if (!besideIn(warrior.tile, walkArea(from))) {
                        continue;
                    }
                    std::optional<std::uint8_t> food;
                    std::int32_t preference = 0;
                    for (std::uint8_t ware = 0; ware < kWareCount; ++ware) {
                        const std::uint16_t count = offeredWares(sourceId, ware);
                        if (!isFoodWare(m_wares, ware) || count == 0) {
                            continue;
                        }
                        const core::RngKey key{
                            .seed = m_seed,
                            .domain = static_cast<std::uint16_t>(RngDomain::FoodPreference),
                            .salt = static_cast<std::uint16_t>(sourceId.slot * kWareCount + ware),
                            .subject = warrior.id.slot,
                            .nonce = m_tick};
                        const std::int32_t draw = detail::foodPreference(key, count);
                        if (!food ||
                            std::tuple(left[ware] == 0, draw) < std::tuple(left[*food] == 0, preference)) {
                            food = ware;
                            preference = draw;
                        }
                    }
                    if (!food) {
                        continue;
                    }
                    const Pair pair{.source = sourceId,
                                    .targetUnit = warrior.id,
                                    .ware = *food,
                                    .from = from,
                                    .to = warrior.tile,
                                    .area = walkArea(from),
                                    .importance = detail::DemandImportance::High2};
                    if (!reaches(pair)) {
                        continue;
                    }
                    std::int32_t untaken = 1;
                    for (std::size_t i = 0; i < pairs.size(); ++i) {
                        if (pairs[i].targetUnit == warrior.id) {
                            untaken -= takenCounts[i];
                        }
                    }
                    const std::int32_t taken = std::min(left[*food], std::max(untaken, 0));
                    left[*food] -= taken;
                    possible += taken;
                    pairs.push_back(pair);
                    pairs.back().extra = preference * kTile + (storeSource ? kStoreExtra : 0);
                    takenCounts.push_back(static_cast<std::uint16_t>(taken));
                }
            });
            const auto assign = [&](const Pair& pair, FreeCarrier& carrier) {
                const EntityId<Delivery> delivery =
                    pair.targetUnit.empty() ? openDelivery(pair.source, pair.ware, pair.target)
                                            : openBuilderDelivery(pair.source, pair.ware, pair.targetUnit);
                if (!delivery.empty()) {
                    assignCarrier(carrier.id, delivery);
                    carrier.taken = true;
                }
            };

            std::vector<Bid> bids;
            if (possible > static_cast<std::int64_t>(carriers.size())) {
                // Each free carrier in slot order takes its own best delivery, its walk to the offer
                // included.
                for (std::size_t c = 0; c < carriers.size(); ++c) {
                    bids.clear();
                    for (std::size_t p = 0; p < pairs.size(); ++p) {
                        const Pair& pair = pairs[p];
                        if (pair.area == carriers[c].area && open(pair)) {
                            bids.push_back(
                                {.importance = pair.importance,
                                 .cost = std::int64_t{diagLength100(carriers[c].start, pair.from)} +
                                         fastDemandLeg(pair) + pair.extra,
                                 .pair = p,
                                 .carrier = c,
                                 .key0 = pair.source.slot,
                                 .key1 = demandKey(pair),
                                 .key2 = (siteSlot(pair) << 8) | pair.ware});
                        }
                    }
                    const std::optional<Bid> best =
                        chooseBest(bids, [&](const Bid& bid) -> std::optional<std::int64_t> {
                            const Pair& pair = pairs[bid.pair];
                            const auto toOffer = carrierLeg(carriers[c], pair);
                            const auto toDemand = demandLeg(pair);
                            if (!toOffer || !toDemand) {
                                return std::nullopt;
                            }
                            return *toOffer + *toDemand + pair.extra;
                        });
                    if (best) {
                        assign(pairs[best->pair], carriers[c]);
                    }
                }
                continue;
            }
            // As many rounds as deliveries: the best pair without a carrier (E10, KaM Remake bids it with no
            // serf), then the free carrier nearest its offer.
            for (std::int64_t round = 0; round < possible; ++round) {
                bids.clear();
                for (std::size_t p = 0; p < pairs.size(); ++p) {
                    const Pair& pair = pairs[p];
                    if (open(pair) && reaches(pair)) {
                        bids.push_back({.importance = pair.importance,
                                        .cost = std::int64_t{fastDemandLeg(pair)} + pair.extra,
                                        .pair = p,
                                        .key0 = pair.source.slot,
                                        .key1 = demandKey(pair),
                                        .key2 = (siteSlot(pair) << 8) | pair.ware});
                    }
                }
                const std::optional<Bid> bestPair =
                    chooseBest(bids, [&](const Bid& bid) -> std::optional<std::int64_t> {
                        const Pair& pair = pairs[bid.pair];
                        const auto toDemand = demandLeg(pair);
                        return toDemand ? std::optional<std::int64_t>(*toDemand + pair.extra) : std::nullopt;
                    });
                if (!bestPair) {
                    break; // nothing changed, so no later round finds one either
                }
                const Pair& pair = pairs[bestPair->pair];
                bids.clear();
                for (std::size_t c = 0; c < carriers.size(); ++c) {
                    if (!carriers[c].taken && carriers[c].area == pair.area) {
                        bids.push_back({.cost = diagLength100(carriers[c].start, pair.from),
                                        .carrier = c,
                                        .key1 = pair.ware,
                                        .key2 = carriers[c].id.slot});
                    }
                }
                const std::optional<Bid> bestCarrier =
                    chooseBest(bids, [&](const Bid& bid) { return carrierLeg(carriers[bid.carrier], pair); });
                if (!bestCarrier) {
                    break;
                }
                assign(pair, carriers[bestCarrier->carrier]);
            }
        }
    }

}
