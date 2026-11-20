#include "footprint_pos.hpp"
#include "kr/core/random.hpp"
#include "kr/sim/rng_domain.hpp"
#include "kr/sim/world.hpp"
#include "logistics_cost.hpp"
#include "ware_slot.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <variant>
#include <vector>

// A new target for a delivery outside the assignment pass: a better one at pickup and one for a piece in a
// carrier's hands, and an order taken on the spot after a hand-over (economy-g1-logistics.md L17, L19, L20).
namespace kr::sim {

    namespace {

        struct Candidate {
            EntityId<House> house;
            TilePos door;
            EntityId<Unit> unit{};   // a warrior's food demand instead, `door` its tile (ADR-0020 F5)
            std::int32_t extra = 0;  // L12, drawn once, so the exact phase keeps it
            bool noDistance = false; // G5 R6 case A: `extra` is the whole cost to the demand
        };

    }

    World::DeliveryTarget World::findNewTarget(EntityId<Unit> carrierId, const Delivery& delivery) {
        const Unit& carrier = *m_units.get(carrierId);
        const TilePos from = carrier.tile;
        if (!m_terrain.containsTile(from.x, from.y)) {
            return {};
        }
        const AreaId area = m_passability.walkConnectAt(from.x, from.y, Passability::Walk);
        if (area == kNoArea) {
            return {};
        }
        std::vector<Candidate> candidates;
        std::vector<detail::Bid> bids;
        // L11 from the carrier's tile: by road where it stands on the door's network, else on foot. L20: only
        // the noise (a site's terms instead) is added, neither the store extra nor the pieces already in the
        // target (rules 5-8).
        const auto exact = [&](const detail::Bid& bid) -> std::optional<std::int64_t> {
            const Candidate& candidate = candidates[bid.pair];
            if (candidate.noDistance) {
                return candidate.extra;
            }
            const RouteMode mode = candidate.unit.empty() && roadConnected(from, candidate.door)
                                       ? RouteMode::Road
                                       : RouteMode::Free;
            const std::optional<std::int64_t> length = detail::exactLength(
                from, candidate.door, [&] { return routeLength100(from, candidate.door, mode); });
            return length ? std::optional<std::int64_t>(*length + candidate.extra) : std::nullopt;
        };
        // Another house in Delivery demanding the ware first, then a store in Delivery, then any store
        // (D6), but no arms ware to a store while the hand has a barracks.
        const bool barred = storeBarred(carrier.owner, delivery.ware);
        const std::optional<std::size_t> ironSmithy = detail::ironSmithyType(m_houseTypes);
        for (const int round : {0, 1, 2}) {
            const bool stores = round > 0;
            candidates.clear();
            bids.clear();
            m_houses.forEachAlive([&](EntityId<House> id, const House& house) {
                const TilePos door =
                    toTilePos(data::tileBelowEntrance(m_houseTypes.types[house.type], house.x, house.y));
                const bool open = house.deliveryMode == DeliveryMode::Delivery;
                // The store just closed may be the last resort itself, then forced (D6); a store refusing
                // the ware has no demand and is never one (D8).
                if (house.owner != carrier.owner || (id == delivery.target && round < 2) ||
                    isStore(m_houseTypes, house) != stores || (stores && barred) || (round < 2 && !open) ||
                    (round == 2 && open) || openDemand(id, delivery.ware) == 0 ||
                    !m_terrain.containsTile(door.x, door.y) ||
                    m_passability.walkConnectAt(door.x, door.y, Passability::Walk) != area) {
                    return;
                }
                const core::RngKey key{.seed = m_seed,
                                       .domain = static_cast<std::uint16_t>(RngDomain::Logistics),
                                       .salt = static_cast<std::uint16_t>(LogisticsSalt::NewTarget),
                                       .subject = (carrierId.slot << 16) | id.slot,
                                       .nonce = m_tick};
                // G5 R5, R6 as the pass bids; the piece in hand is an offer of one (KaM Remake passes 1).
                const std::uint8_t distr = distributionCap(carrier.owner, delivery.ware, house.type);
                const bool noDistance = detail::sharesScarceOffer(m_houseTypes, m_houseEconomy, m_buildWares,
                                                                  ironSmithy, house, delivery.ware, 1);
                const std::int32_t noise =
                    detail::noiseOrSiteExtra(m_houseEconomy, m_buildWares, house, delivery.ware, key, distr) +
                    (noDistance ? detail::sharedShareBase(distr) : 0);
                bids.push_back({.importance = detail::demandImportance(house),
                                .cost = (noDistance ? 0 : std::int64_t{diagLength100(from, door)}) + noise,
                                .pair = candidates.size(),
                                .key1 = id.slot});
                candidates.push_back(
                    {.house = id, .door = door, .unit = {}, .extra = noise, .noDistance = noDistance});
            });
            // ADR-0020 F5 (WF §2, KaM Remake DeliveryFindBestDemand): food may go to another warrior's open
            // demand, High2 so above every house, walked to off road, costed as a house is from here.
            for (const EntityId<Unit> warriorId : m_foodDemands) {
                const Unit& warrior = *m_units.get(warriorId);
                if (stores || !isFoodWare(m_wares, delivery.ware) || warrior.owner != carrier.owner ||
                    m_passability.walkConnectAt(warrior.tile.x, warrior.tile.y, Passability::Walk) != area) {
                    continue;
                }
                const core::RngKey key{.seed = m_seed,
                                       .domain = static_cast<std::uint16_t>(RngDomain::Logistics),
                                       .salt = static_cast<std::uint16_t>(LogisticsSalt::NewTargetUnit),
                                       .subject = (carrierId.slot << 16) | warriorId.slot,
                                       .nonce = m_tick};
                const std::int32_t noise = core::RandomStream(key).below(detail::kNoiseRange) * detail::kTile;
                bids.push_back({.importance = detail::DemandImportance::High2,
                                .cost = std::int64_t{diagLength100(from, warrior.tile)} + noise,
                                .pair = candidates.size(),
                                .key1 = (std::uint32_t{1} << 16) | warriorId.slot});
                candidates.push_back({.house = {}, .door = warrior.tile, .unit = warriorId, .extra = noise});
            }
            if (const std::optional<detail::Bid> best = detail::chooseBest(bids, exact)) {
                return {.house = candidates[best->pair].house, .unit = candidates[best->pair].unit};
            }
        }
        return {};
    }

    EntityId<House> World::findBetterTarget(const Delivery& delivery) {
        // A builder's ware keeps its builder (G2 L3).
        if (!delivery.targetUnit.empty()) {
            return {};
        }
        const House& source = *m_houses.get(delivery.source);
        const TilePos from =
            toTilePos(data::tileBelowEntrance(m_houseTypes.types[source.type], source.x, source.y));
        const bool storeSource = isStore(m_houseTypes, source);
        std::vector<Candidate> candidates;
        std::vector<detail::Bid> bids;
        // L19: every demand of the ware with importance >= the current one's (a site's High4 over Norm,
        // L7), stores too, under the pass's pair rules and extras (L9-L12), the carrier left out of the cost.
        const detail::DemandImportance current = detail::demandImportance(*m_houses.get(delivery.target));
        const bool barred = storeBarred(source.owner, delivery.ware);
        const std::optional<std::size_t> ironSmithy = detail::ironSmithyType(m_houseTypes);
        const std::int32_t offered = offeredWares(delivery.source, delivery.ware);
        m_houses.forEachAlive([&](EntityId<House> id, const House& house) {
            const TilePos door =
                toTilePos(data::tileBelowEntrance(m_houseTypes.types[house.type], house.x, house.y));
            const bool storeTarget = isStore(m_houseTypes, house);
            const detail::DemandImportance importance = detail::demandImportance(house);
            // The old demand competes as if this delivery were not booked against it.
            const bool old = id == delivery.target;
            // D6: a target not in Delivery takes nothing, the old one included; nor does an old store or
            // barracks or armor workshop that now refuses the ware (D8).
            if (house.owner != source.owner || house.deliveryMode != DeliveryMode::Delivery ||
                id == delivery.source || house.notAccept[delivery.ware] ||
                !stockPairAllowed(source, house, delivery.ware, source.deliveryMode) ||
                (storeTarget && barred) || importance > current ||
                ((!old || isStockTarget(m_houseTypes, house)) && openDemand(id, delivery.ware) == 0) ||
                !roadConnected(from, door)) {
                return;
            }
            const core::RngKey key{.seed = m_seed,
                                   .domain = static_cast<std::uint16_t>(RngDomain::Logistics),
                                   .salt = static_cast<std::uint16_t>(LogisticsSalt::BetterTarget),
                                   .subject = (delivery.carrier.slot << 16) | id.slot,
                                   .nonce = m_tick};
            // G5 R5, R6 as the pass bids, with the source's offer as it stands (KaM Remake's offer count).
            const std::uint8_t distr = distributionCap(source.owner, delivery.ware, house.type);
            const bool noDistance = detail::sharesScarceOffer(m_houseTypes, m_houseEconomy, m_buildWares,
                                                              ironSmithy, house, delivery.ware, offered);
            const std::int32_t extra =
                detail::noiseOrSiteExtra(m_houseEconomy, m_buildWares, house, delivery.ware, key, distr) +
                detail::pairExtra(m_houseTypes, m_houseEconomy, m_buildWares, storeSource, house,
                                  delivery.ware) +
                (noDistance ? detail::sharedShareBase(distr) : 0);
            // The old demand wins a tie: another must be strictly better.
            bids.push_back({.importance = importance,
                            .cost = (noDistance ? 0 : std::int64_t{diagLength100(from, door)}) + extra,
                            .pair = candidates.size(),
                            .key1 = old ? 0 : id.slot + 1});
            candidates.push_back({.house = id, .door = door, .extra = extra, .noDistance = noDistance});
        });
        const std::optional<detail::Bid> best =
            detail::chooseBest(bids, [&](const detail::Bid& bid) -> std::optional<std::int64_t> {
                const Candidate& candidate = candidates[bid.pair];
                if (candidate.noDistance) {
                    return candidate.extra;
                }
                const std::optional<std::int64_t> length = detail::exactLength(from, candidate.door, [&] {
                    return routeLength100(from, candidate.door, RouteMode::Road);
                });
                return length ? std::optional<std::int64_t>(*length + candidate.extra) : std::nullopt;
            });
        return best && candidates[best->pair].house != delivery.target ? candidates[best->pair].house
                                                                       : EntityId<House>{};
    }

    bool World::takeOrderFrom(EntityId<Unit> carrierId, EntityId<House> houseId) {
        const House* const found = m_houses.isAlive(houseId) ? m_houses.get(houseId) : nullptr;
        if (found == nullptr || found->owner != m_units.get(carrierId)->owner) {
            return false;
        }
        const House& source = *found;
        const TilePos from =
            toTilePos(data::tileBelowEntrance(m_houseTypes.types[source.type], source.x, source.y));
        if (!m_terrain.containsTile(from.x, from.y) ||
            m_passability.walkConnectAt(from.x, from.y, Passability::Walk) == kNoArea) {
            return false;
        }
        const bool storeSource = isStore(m_houseTypes, source);
        // L12 and G5 R5, R6 as the pass draws them, so the order and the takeover rate a pair as the pass
        // does.
        struct Extra {
            std::int32_t extra = 0;
            bool noDistance = false; // R6 case A: `extra` is the whole cost to the demand
        };
        const std::optional<std::size_t> ironSmithy = detail::ironSmithyType(m_houseTypes);
        const auto extraOf = [&](EntityId<House> targetId, std::uint8_t ware) {
            const House& target = *m_houses.get(targetId);
            const core::RngKey key{.seed = m_seed,
                                   .domain = static_cast<std::uint16_t>(RngDomain::Logistics),
                                   .salt = detail::passSalt(LogisticsSalt::Pass, ware),
                                   .subject = (houseId.slot << 16) | targetId.slot,
                                   .nonce = m_tick};
            const std::uint8_t distr = distributionCap(source.owner, ware, target.type);
            const bool noDistance =
                detail::sharesScarceOffer(m_houseTypes, m_houseEconomy, m_buildWares, ironSmithy, target,
                                          ware, offeredWares(houseId, ware));
            return Extra{
                .extra =
                    detail::noiseOrSiteExtra(m_houseEconomy, m_buildWares, target, ware, key, distr) +
                    detail::pairExtra(m_houseTypes, m_houseEconomy, m_buildWares, storeSource, target, ware) +
                    (noDistance ? detail::sharedShareBase(distr) : 0),
                .noDistance = noDistance};
        };
        const auto fastCost = [&](EntityId<House> targetId, const Extra& extra) {
            const House& target = *m_houses.get(targetId);
            const TilePos to =
                toTilePos(data::tileBelowEntrance(m_houseTypes.types[target.type], target.x, target.y));
            return (extra.noDistance ? 0 : std::int64_t{diagLength100(from, to)}) + extra.extra;
        };
        // L17 own order: the pass's pairs (L9-L12) out of this house, the carrier's leg 0 as it stands in it.
        struct Order {
            EntityId<House> target;
            std::uint8_t ware = 0;
            Extra extra;
        };
        std::vector<Order> orders;
        std::vector<detail::Bid> bids;
        for (std::uint8_t ware = 0; ware < kWareCount; ++ware) {
            if (offeredWares(houseId, ware) == 0) {
                continue;
            }
            const bool barred = storeBarred(source.owner, ware);
            m_houses.forEachAlive([&](EntityId<House> id, const House& house) {
                const bool storeTarget = isStore(m_houseTypes, house);
                if (house.owner != source.owner || id == houseId ||
                    house.deliveryMode != DeliveryMode::Delivery || openDemand(id, ware) == 0 ||
                    !stockPairAllowed(source, house, ware, source.deliveryMode) || (storeTarget && barred) ||
                    !roadConnected(from, toTilePos(data::tileBelowEntrance(m_houseTypes.types[house.type],
                                                                           house.x, house.y)))) {
                    return;
                }
                const Extra extra = extraOf(id, ware);
                bids.push_back({.importance = detail::demandImportance(house),
                                .cost = fastCost(id, extra),
                                .pair = orders.size(),
                                .key0 = houseId.slot,
                                .key1 = id.slot,
                                .key2 = ware});
                orders.push_back({.target = id, .ware = ware, .extra = extra});
            });
        }
        const std::optional<detail::Bid> best =
            detail::chooseBest(bids, [&](const detail::Bid& bid) -> std::optional<std::int64_t> {
                const Extra& extra = orders[bid.pair].extra;
                if (extra.noDistance) {
                    return extra.extra;
                }
                const House& target = *m_houses.get(orders[bid.pair].target);
                const TilePos to =
                    toTilePos(data::tileBelowEntrance(m_houseTypes.types[target.type], target.x, target.y));
                const std::optional<std::int64_t> length =
                    detail::exactLength(from, to, [&] { return routeLength100(from, to, RouteMode::Road); });
                return length ? std::optional<std::int64_t>(*length + extra.extra) : std::nullopt;
            });
        if (best) {
            const EntityId<Delivery> delivery =
                openDelivery(houseId, orders[best->pair].ware, orders[best->pair].target);
            if (!delivery.empty()) {
                assignCarrier(carrierId, delivery);
            }
            return !delivery.empty();
        }
        // L17 takeover: a delivery out of this house whose carrier still walks to it, by the fast cost with
        // this carrier (its leg 0), no exact phase.
        EntityId<Delivery> taken;
        std::optional<detail::Bid> takenBid;
        m_deliveries.forEachAlive([&](EntityId<Delivery> id, const Delivery& delivery) {
            const Unit* const old =
                m_units.isAlive(delivery.carrier) ? m_units.get(delivery.carrier) : nullptr;
            const auto* task = old == nullptr ? nullptr : std::get_if<DeliverTask>(&old->task);
            // Not once it steps in at the source (KaM Remake: only while walking to it).
            // TODO(G2-later): a builder's record is not taken over yet; its cost needs the builder's tile.
            if (delivery.source != houseId || delivery.pickedUp || !delivery.targetUnit.empty() ||
                task == nullptr || task->delivery != id || task->phase != DeliverPhase::ToSource ||
                old->insideOf == houseId) {
                return;
            }
            const detail::Bid bid{.importance = detail::demandImportance(*m_houses.get(delivery.target)),
                                  .cost = fastCost(delivery.target, extraOf(delivery.target, delivery.ware)),
                                  .key1 = delivery.target.slot,
                                  .key2 = id.slot};
            if (!takenBid || detail::better(bid, *takenBid)) {
                takenBid = bid;
                taken = id;
            }
        });
        if (taken.empty()) {
            return false;
        }
        Delivery& delivery = *m_deliveries.get(taken);
        // The old carrier is free where it stands (L16, L23); a walk it cannot give up yet ends on its own.
        m_units.get(delivery.carrier)->task = NoTask{};
        static_cast<void>(abandonWalk(delivery.carrier));
        delivery.carrier = {};
        assignCarrier(carrierId, taken);
        markLogisticsDirty(); // L14: a carrier became free
        return true;
    }

}
