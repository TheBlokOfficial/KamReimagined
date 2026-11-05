#include "kr/core/random.hpp"
#include "kr/sim/rng_domain.hpp"
#include "kr/sim/world.hpp"
#include "logistics_cost.hpp"
#include "ware_slot.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

// A new target for a delivery outside the assignment pass: a better one at pickup and one for a piece in a
// carrier's hands (economy-g1-logistics.md L19, L20).
namespace kr::sim {

    namespace {

        struct Candidate {
            EntityId<House> house;
            TilePos door;
            std::int32_t extra = 0; // L12, drawn once, so the exact phase keeps it
        };

    }

    EntityId<House> World::findNewTarget(EntityId<Unit> carrierId, const Delivery& delivery) {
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
        // the noise is added, neither the store extra nor the pieces already in the target (rules 5-8).
        const auto exact = [&](const detail::Bid& bid) -> std::optional<std::int64_t> {
            const Candidate& candidate = candidates[bid.pair];
            const RouteMode mode = roadConnected(from, candidate.door) ? RouteMode::Road : RouteMode::Free;
            const std::optional<std::int64_t> length = detail::exactLength(
                from, candidate.door, [&] { return routeLength100(from, candidate.door, mode); });
            return length ? std::optional<std::int64_t>(*length + candidate.extra) : std::nullopt;
        };
        // Another house demanding the ware first, a store only without one; G1 stores have no flags, so
        // every standing store accepts.
        for (const bool stores : {false, true}) {
            candidates.clear();
            bids.clear();
            m_houses.forEachAlive([&](EntityId<House> id, const House& house) {
                const TilePos door{.x = house.x + m_houseTypes.types[house.type].entranceOffsetX(),
                                   .y = house.y + 1};
                if (house.owner != carrier.owner || id == delivery.target ||
                    isStore(m_houseTypes, house) != stores ||
                    (!stores && openDemand(id, delivery.ware) == 0) ||
                    !m_terrain.containsTile(door.x, door.y) ||
                    m_passability.walkConnectAt(door.x, door.y, Passability::Walk) != area) {
                    return;
                }
                const core::RngKey key{.seed = m_seed,
                                       .domain = static_cast<std::uint16_t>(RngDomain::Logistics),
                                       .salt = static_cast<std::uint16_t>(LogisticsSalt::NewTarget),
                                       .subject = (carrierId.slot << 16) | id.slot,
                                       .nonce = m_tick};
                const std::int32_t noise = core::RandomStream(key).below(detail::kNoiseRange) * detail::kTile;
                bids.push_back({.cost = std::int64_t{diagLength100(from, door)} + noise,
                                .pair = candidates.size(),
                                .key1 = id.slot});
                candidates.push_back({.house = id, .door = door, .extra = noise});
            });
            if (const std::optional<detail::Bid> best = detail::chooseBest(bids, exact)) {
                return candidates[best->pair].house;
            }
        }
        return {};
    }

    EntityId<House> World::findBetterTarget(const Delivery& delivery) {
        const House& source = *m_houses.get(delivery.source);
        const TilePos from{.x = source.x + m_houseTypes.types[source.type].entranceOffsetX(),
                           .y = source.y + 1};
        const bool storeSource = isStore(m_houseTypes, source);
        std::vector<Candidate> candidates;
        std::vector<detail::Bid> bids;
        // L19: every demand of the ware with importance >= the current one's (all Norm in G1), stores too,
        // under the pass's pair rules and extras (L9-L12), the carrier left out of the cost.
        m_houses.forEachAlive([&](EntityId<House> id, const House& house) {
            const TilePos door{.x = house.x + m_houseTypes.types[house.type].entranceOffsetX(),
                               .y = house.y + 1};
            const bool storeTarget = isStore(m_houseTypes, house);
            // The old demand competes as if this delivery were not booked against it.
            const bool old = id == delivery.target;
            if (house.owner != source.owner || id == delivery.source || (storeSource && storeTarget) ||
                (!old && openDemand(id, delivery.ware) == 0) || !roadConnected(from, door)) {
                return;
            }
            const core::RngKey key{.seed = m_seed,
                                   .domain = static_cast<std::uint16_t>(RngDomain::Logistics),
                                   .salt = static_cast<std::uint16_t>(LogisticsSalt::BetterTarget),
                                   .subject = (delivery.source.slot << 16) | id.slot,
                                   .nonce = m_tick};
            std::int32_t extra = core::RandomStream(key).below(detail::kNoiseRange) * detail::kTile;
            if (storeSource || storeTarget) {
                extra += detail::kStoreExtra;
            }
            if (const std::size_t slot = wareSlot(m_houseEconomy, house.type, true, delivery.ware);
                !storeTarget && slot < data::kHouseWareSlots) {
                extra += detail::kWareInExtra * house.wareIn[slot];
            }
            // The old demand wins a tie: another must be strictly better.
            bids.push_back({.cost = std::int64_t{diagLength100(from, door)} + extra,
                            .pair = candidates.size(),
                            .key1 = old ? 0 : id.slot + 1});
            candidates.push_back({.house = id, .door = door, .extra = extra});
        });
        const std::optional<detail::Bid> best =
            detail::chooseBest(bids, [&](const detail::Bid& bid) -> std::optional<std::int64_t> {
                const Candidate& candidate = candidates[bid.pair];
                const std::optional<std::int64_t> length = detail::exactLength(from, candidate.door, [&] {
                    return routeLength100(from, candidate.door, RouteMode::Road);
                });
                return length ? std::optional<std::int64_t>(*length + candidate.extra) : std::nullopt;
            });
        return best && candidates[best->pair].house != delivery.target ? candidates[best->pair].house
                                                                       : EntityId<House>{};
    }

}
