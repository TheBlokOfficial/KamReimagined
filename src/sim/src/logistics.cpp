#include "kr/core/random.hpp"
#include "kr/sim/rng_domain.hpp"
#include "kr/sim/world.hpp"
#include "logistics_cost.hpp"
#include "ware_slot.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <vector>

// The assignment pass, economy-g1-logistics.md L9-L16 (ADR-0015 pkt 9); its costing is in
// logistics_cost.hpp.
namespace kr::sim {

    using detail::Bid;
    using detail::chooseBest;
    using detail::FreeCarrier;
    using detail::kExactBelow;
    using detail::kNoiseRange;
    using detail::kStoreExtra;
    using detail::kTile;
    using detail::kWareInExtra;
    using detail::Pair;

    void World::updateLogistics() {
        const auto doorOf = [this](const House& house) {
            return TilePos{.x = house.x + m_houseTypes.types[house.type].entranceOffsetX(), .y = house.y + 1};
        };
        const auto wareInOf = [this](const House& house, std::uint8_t ware) -> std::int32_t {
            const std::size_t slot = house.type < m_houseEconomy.size()
                                         ? slotOf(m_houseEconomy[house.type].inputs, ware)
                                         : data::kHouseWareSlots;
            return slot < data::kHouseWareSlots ? house.wareIn[slot] : 0;
        };
        const auto walkArea = [this](TilePos tile) {
            return m_terrain.containsTile(tile.x, tile.y)
                       ? m_passability.walkConnectAt(tile.x, tile.y, Passability::Walk)
                       : kNoArea;
        };
        // L11: the route length x 0.9 below the threshold, else the fast distance.
        const auto exactLeg = [this](TilePos from, TilePos to,
                                     RouteMode mode) -> std::optional<std::int64_t> {
            const std::int32_t fast = diagLength100(from, to);
            if (fast >= kExactBelow) {
                return fast;
            }
            const std::optional<std::int32_t> length = routeLength100(from, to, mode);
            return length ? std::optional<std::int64_t>(*length * 9 / 10) : std::nullopt;
        };
        // L11: a carrier walks to the offer by road first, on foot without a road route.
        const auto carrierLeg = [&](const FreeCarrier& carrier, const Pair& pair) {
            return exactLeg(carrier.start, pair.from,
                            roadConnected(carrier.start, pair.from) ? RouteMode::Road : RouteMode::Free);
        };
        // Both still live: the pass's own assignments use offers and demands up.
        const auto open = [this](const Pair& pair) {
            return offeredWares(pair.source, pair.ware) > 0 && openDemand(pair.target, pair.ware) > 0;
        };

        for (std::uint8_t owner = 0; owner < kMaxPlayers; ++owner) {
            std::vector<FreeCarrier> carriers;
            m_units.forEachAlive([&](EntityId<Unit> id, const Unit& unit) {
                if (unit.owner == owner && isFreeCarrier(unit)) {
                    const TilePos start =
                        unit.insideHouse ? TilePos{.x = unit.next.x, .y = unit.next.y + 1} : unit.next;
                    carriers.push_back({.id = id, .start = start, .area = walkArea(start)});
                }
            });
            if (carriers.empty()) {
                continue;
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
                const TilePos from = doorOf(source);
                if (source.owner != owner || walkArea(from) == kNoArea) {
                    return;
                }
                const bool storeSource = isStore(m_houseTypes, source);
                for (std::uint8_t ware = 0; ware < kWareCount; ++ware) {
                    std::int32_t remaining = offeredWares(sourceId, ware);
                    if (remaining == 0) {
                        continue;
                    }
                    m_houses.forEachAlive([&](EntityId<House> targetId, const House& target) {
                        const TilePos to = doorOf(target);
                        const bool storeTarget = isStore(m_houseTypes, target);
                        const std::uint16_t demand = openDemand(targetId, ware);
                        if (target.owner != owner || targetId == sourceId || demand == 0 ||
                            (storeSource && storeTarget) || !roadConnected(from, to)) {
                            return;
                        }
                        const Pair pair{.source = sourceId,
                                        .target = targetId,
                                        .ware = ware,
                                        .from = from,
                                        .to = to,
                                        .area = walkArea(from)};
                        if (!reaches(pair)) {
                            return;
                        }
                        std::int32_t taken = 0;
                        if (storeTarget) {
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
                        // L12: the noise of a finished house (all G1 houses are); the proportion noise
                        // Rnd(16 - 3 * 5) = Rnd(1) is always 0 and is skipped.
                        const core::RngKey key{.seed = m_seed,
                                               .domain = static_cast<std::uint16_t>(RngDomain::Logistics),
                                               .salt = static_cast<std::uint16_t>(LogisticsSalt::Pass),
                                               .subject = (sourceId.slot << 16) | targetId.slot,
                                               .nonce = m_tick};
                        std::int32_t extra = core::RandomStream(key).below(kNoiseRange) * kTile;
                        if (storeSource || storeTarget) {
                            extra += kStoreExtra;
                        }
                        if (!storeTarget) {
                            extra += kWareInExtra * wareInOf(target, ware);
                        }
                        pairs.push_back(pair);
                        pairs.back().extra = extra;
                        takenCounts.push_back(static_cast<std::uint16_t>(taken));
                    });
                }
            });
            const auto assign = [&](const Pair& pair, FreeCarrier& carrier) {
                const EntityId<Delivery> delivery = openDelivery(pair.source, pair.ware, pair.target);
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
                                {.cost = std::int64_t{diagLength100(carriers[c].start, pair.from)} +
                                         diagLength100(pair.from, pair.to) + pair.extra,
                                 .pair = p,
                                 .carrier = c,
                                 .key0 = pair.source.slot,
                                 .key1 = pair.target.slot});
                        }
                    }
                    const std::optional<Bid> best =
                        chooseBest(bids, [&](const Bid& bid) -> std::optional<std::int64_t> {
                            const Pair& pair = pairs[bid.pair];
                            const auto toOffer = carrierLeg(carriers[c], pair);
                            const auto toDemand = exactLeg(pair.from, pair.to, RouteMode::Road);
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
                        bids.push_back({.cost = std::int64_t{diagLength100(pair.from, pair.to)} + pair.extra,
                                        .pair = p,
                                        .key0 = pair.source.slot,
                                        .key1 = pair.target.slot});
                    }
                }
                const std::optional<Bid> bestPair =
                    chooseBest(bids, [&](const Bid& bid) -> std::optional<std::int64_t> {
                        const Pair& pair = pairs[bid.pair];
                        const auto toDemand = exactLeg(pair.from, pair.to, RouteMode::Road);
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
