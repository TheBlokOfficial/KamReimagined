#include "kr/core/random.hpp"
#include "kr/sim/rng_domain.hpp"
#include "kr/sim/world.hpp"
#include "ware_slot.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <tuple>
#include <vector>

// The assignment pass, economy-g1-logistics.md L9-L16 (ADR-0015 pkt 9). Costs are fixed-point x 100 of a
// tile; Remake's extras are in tiles, so they are scaled by 100 too.
namespace kr::sim {

    namespace {

        // L7: every G1 demand is Norm; construction gets High4 in G2. Lower is more important.
        enum class DemandImportance : std::uint8_t { Norm = 0 };
        [[nodiscard]] DemandImportance demandImportance() noexcept {
            return DemandImportance::Norm;
        }

        constexpr std::size_t kExactBids = 5;        // BIDS_TO_COMPARE
        constexpr std::int32_t kExactBelow = 4000;   // d < 40
        constexpr std::int32_t kStoreExtra = 100000; // +1000
        constexpr std::int32_t kWareInExtra = 2000;  // +20 per piece already in the target
        constexpr std::int32_t kNoiseRange = 10;     // Rnd(10)
        constexpr std::int32_t kTile = 100;

        struct FreeCarrier {
            EntityId<Unit> id;
            TilePos start; // L16: a carrier inside a house counts from the tile below its entrance
            AreaId area = kNoArea;
            bool taken = false;
        };

        // A valid offer-demand pair (L9) of one pass; its extras are drawn once, so the exact phase keeps
        // them.
        struct Pair {
            EntityId<House> source;
            EntityId<House> target;
            std::uint8_t ware = 0;
            TilePos from;
            TilePos to;
            AreaId area = kNoArea; // Walk area of the offer's door
            std::int32_t extra = 0;
        };

        struct Bid {
            std::int64_t cost = 0;
            std::size_t pair = 0;
            std::size_t carrier = 0;
            std::uint32_t key0 = 0;
            std::uint32_t key1 = 0;
            std::uint32_t key2 = 0;
        };

        // L10: higher importance, then lower cost; ties by the offer's, the demand's, then the carrier's
        // slot.
        [[nodiscard]] bool better(const Bid& a, const Bid& b) noexcept {
            return std::tuple(demandImportance(), a.cost, a.key0, a.key1, a.key2) <
                   std::tuple(demandImportance(), b.cost, b.key0, b.key1, b.key2);
        }

        // L11: the fast cost of all bids, the exact one of the 5 best when there are more than one; a bid
        // whose exact cost has no route drops out.
        template <class Exact> std::optional<Bid> chooseBest(std::vector<Bid>& bids, Exact&& exact) {
            if (bids.size() <= 1) {
                return bids.empty() ? std::nullopt : std::optional<Bid>(bids.front());
            }
            const std::size_t count = std::min(kExactBids, bids.size());
            std::partial_sort(bids.begin(), bids.begin() + static_cast<std::ptrdiff_t>(count), bids.end(),
                              better);
            std::optional<Bid> best;
            for (std::size_t i = 0; i < count; ++i) {
                Bid bid = bids[i];
                const std::optional<std::int64_t> cost = exact(bid);
                if (!cost) {
                    continue;
                }
                bid.cost = *cost;
                if (!best || better(bid, *best)) {
                    best = bid;
                }
            }
            return best;
        }

    }

    void World::updateLogistics() {
        const auto doorOf = [this](const House& house) {
            return TilePos{.x = house.x + m_houseTypes.types[house.type].entranceOffsetX(), .y = house.y + 1};
        };
        // As world.cpp's isStore: a store's stock is its offer and its demand is any ware (L4, L6).
        const auto isStoreType = [this](const House& house) {
            return m_houseTypes.types[house.type].accepts == data::HouseAccepts::Any;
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
                const bool storeSource = isStoreType(source);
                for (std::uint8_t ware = 0; ware < kWareCount; ++ware) {
                    std::int32_t remaining = offeredWares(sourceId, ware);
                    if (remaining == 0) {
                        continue;
                    }
                    m_houses.forEachAlive([&](EntityId<House> targetId, const House& target) {
                        const TilePos to = doorOf(target);
                        const bool storeTarget = isStoreType(target);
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
