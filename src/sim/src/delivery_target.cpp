#include "kr/core/random.hpp"
#include "kr/sim/rng_domain.hpp"
#include "kr/sim/world.hpp"
#include "logistics_cost.hpp"
#include "ware_slot.hpp"

#include <cstdint>
#include <optional>
#include <vector>

// A new target for a piece in a carrier's hands, outside the assignment pass (economy-g1-logistics.md L20).
namespace kr::sim {

    namespace {

        struct Candidate {
            EntityId<House> house;
            TilePos door;
            std::int32_t noise = 0;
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
            const std::int32_t fast = diagLength100(from, candidate.door);
            if (fast >= detail::kExactBelow) {
                return std::int64_t{fast} + candidate.noise;
            }
            const RouteMode mode = roadConnected(from, candidate.door) ? RouteMode::Road : RouteMode::Free;
            const std::optional<std::int32_t> length = routeLength100(from, candidate.door, mode);
            return length ? std::optional<std::int64_t>(std::int64_t{*length} * 9 / 10 + candidate.noise)
                          : std::nullopt;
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
                candidates.push_back({.house = id, .door = door, .noise = noise});
            });
            if (const std::optional<detail::Bid> best = detail::chooseBest(bids, exact)) {
                return candidates[best->pair].house;
            }
        }
        return {};
    }

}
