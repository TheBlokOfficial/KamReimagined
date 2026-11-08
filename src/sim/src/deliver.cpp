#include "ware_slot.hpp"

#include <kr/core/random.hpp>
#include <kr/sim/rng_domain.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <cstdint>
#include <variant>

// A carrier takes a ware from house to house (economy-g1-logistics.md L16, L18, L21-L23).

namespace kr::sim {

    namespace {

        constexpr std::uint32_t kMaxWares = 0xFFFF;
        constexpr std::uint16_t kIdleStayTicks = 60;    // L23: Stay(60)
        constexpr std::int32_t kBesideBuilder100 = 142; // G2 L6: within 1.42 of the builder

        [[nodiscard]] bool isIdle(const Unit& unit) noexcept {
            const auto* stay = std::get_if<StayAction>(&unit.action);
            return stay != nullptr && stay->ticksLeft == 0 && !unit.isStepping();
        }

        [[nodiscard]] std::uint16_t plusOne(std::uint16_t count) noexcept {
            return static_cast<std::uint16_t>(std::min<std::uint32_t>(count + 1U, kMaxWares));
        }

    }

    // After updateWork, once the action is over, so a phase starts in the tick the previous one ended.
    void World::updateDeliver(EntityId<Unit> id, Unit& unit) {
        auto* task = std::get_if<DeliverTask>(&unit.task);
        if (task == nullptr) {
            if (!isFreeCarrier(unit) || !isIdle(unit)) {
                return;
            }
            // L23: a free serf left inside by its hand-over steps out, then stays 60 ticks at a time, free
            // throughout (L16), each stay with an even chance of `?` (KaM Remake drops an old `?` first).
            if (unit.insideHouse) {
                static_cast<void>(leaveHouse(id));
                return;
            }
            // A locked stay never ends, so it never starts the next one (KaM Remake: only an action's end
            // does).
            if (std::get<StayAction>(unit.action).locked) {
                return;
            }
            const core::RngKey key{.seed = m_seed,
                                   .domain = static_cast<std::uint16_t>(RngDomain::Logistics),
                                   .salt = static_cast<std::uint16_t>(LogisticsSalt::IdleThought),
                                   .subject = id.slot,
                                   .nonce = m_tick};
            unit.thought = core::RandomStream(key).below(2) == 0 ? UnitThought::Quest : UnitThought::None;
            unit.action = StayAction{.ticksLeft = kIdleStayTicks};
            return;
        }
        const EntityId<Delivery> recordId = task->delivery;
        Delivery& delivery = *m_deliveries.get(recordId);
        // L20, checked only while the carrier is visible: before pickup the record ends and the piece stays
        // at the source. With the piece, a new target costed from here and a pause with `?`, then the walk
        // on from here; with none the piece is lost.
        const auto abandon = [&] {
            const EntityId<House> next = delivery.pickedUp ? findNewTarget(id, delivery) : EntityId<House>{};
            if (next.empty()) {
                static_cast<void>(closeDelivery(recordId));
                return;
            }
            retargetDelivery(recordId, next);
            unit.thought = UnitThought::Quest;
            *task =
                DeliverTask{.delivery = recordId, .phase = DeliverPhase::Rethink, .ticksLeft = kRethinkTicks};
        };
        switch (task->phase) {
        case DeliverPhase::ToSource:
        case DeliverPhase::ToTarget: {
            const bool toSource = task->phase == DeliverPhase::ToSource;
            const EntityId<House> houseId = toSource ? delivery.source : delivery.target;
            // Not alive: the target was destroyed after the pickup (World::destroyHouse).
            House* const found = m_houses.isAlive(houseId) ? m_houses.get(houseId) : nullptr;
            if (found != nullptr && unit.insideHouse && unit.insideOf == houseId) {
                House& house = *found;
                // L18, L19: a better target, then the piece comes off the source as the stay inside starts.
                if (const EntityId<House> better = toSource ? findBetterTarget(delivery) : EntityId<House>{};
                    !better.empty()) {
                    retargetDelivery(recordId, better);
                }
                if (toSource && isStore(m_houseTypes, house)) {
                    --house.stock[delivery.ware];
                    --house.reserved[delivery.ware];
                } else if (const std::size_t slot =
                               wareSlot(m_houseEconomy, house.type, false, delivery.ware);
                           toSource && slot < data::kHouseWareSlots) {
                    --house.wareOut[slot];
                    --house.reservedOut[slot];
                }
                delivery.pickedUp = delivery.pickedUp || toSource;
                *task = DeliverTask{.delivery = recordId,
                                    .phase = toSource ? DeliverPhase::InSource : DeliverPhase::InTarget,
                                    .ticksLeft = kDeliveryStayTicks};
                return;
            }
            if (!isIdle(unit)) {
                return;
            }
            // Inside another house (the last hand-over's): out first, retried while the way out is held.
            if (unit.insideHouse) {
                static_cast<void>(leaveHouse(id));
                return;
            }
            if (!toSource && !delivery.targetUnit.empty()) {
                // TODO(G2-11b-2): L6's re-walk and 5-tick hand-over (handOverBuildWare). Until then the
                // carrier walks next to the builder, alive while the record names it (L7), and holds the
                // piece there.
                const TilePos builder = m_units.get(delivery.targetUnit)->tile;
                if (diagLength100(unit.tile, builder) <= kBesideBuilder100) {
                    return;
                }
                if (task->walking ||
                    !walkUnitTo(id, RouteGoal{.target = builder, .distance100 = kBesideBuilder100},
                                RouteMode::Free)) {
                    abandon();
                    return;
                }
                task->walking = true;
                return;
            }
            if (found == nullptr) {
                abandon();
                return;
            }
            const TilePos door{.x = found->x + m_houseTypes.types[found->type].entranceOffsetX(),
                               .y = found->y + 1};
            if (unit.tile == door && !toSource && found->buildState != BuildState::Done) {
                // L5: a site is not entered; the piece goes over facing the door after one tick.
                unit.direction = Direction::N;
                *task = DeliverTask{.delivery = recordId, .phase = DeliverPhase::InTarget, .ticksLeft = 1};
                return;
            }
            if (unit.tile == door) {
                // Retried each tick while the entrance tile is held.
                static_cast<void>(enterHouse(id, houseId));
                return;
            }
            // To the source as the pass costed it (L11); with the ware by road, on foot to it after a step
            // out to the side of the door.
            const RouteMode mode = roadConnected(unit.tile, door) ? RouteMode::Road
                                   : toSource                     ? RouteMode::Free
                                                                  : RouteMode::RoadLeadIn;
            if (task->walking || !walkUnitTo(id, RouteGoal{.target = door}, mode)) {
                abandon(); // no route, or the walk ended away from the door
                return;
            }
            task->walking = true;
            return;
        }
        case DeliverPhase::Rethink:
            if (task->ticksLeft > 0 && --task->ticksLeft > 0) {
                return;
            }
            unit.thought = UnitThought::None;
            *task = DeliverTask{.delivery = recordId, .phase = DeliverPhase::ToTarget};
            updateDeliver(id, unit); // the walk starts in the tick the pause ends
            return;
        case DeliverPhase::InSource:
        case DeliverPhase::InTarget:
            if (task->ticksLeft > 0 && --task->ticksLeft > 0) {
                return;
            }
            if (task->phase == DeliverPhase::InSource) {
                // Retried while the way out is held.
                if (leaveHouse(id)) {
                    *task = DeliverTask{.delivery = recordId, .phase = DeliverPhase::ToTarget};
                }
                return;
            }
            // A site's hand-over is outside it, so the site may have gone meanwhile (World::destroyHouse).
            if (!m_houses.isAlive(delivery.target)) {
                abandon();
                return;
            }
            // L18 hand-over: the piece goes in here, and closeDelivery takes it off inTransitDemand and
            // recomputes the demand (L5) with it counted, so every counter changes exactly once (L21).
            House& target = *m_houses.get(delivery.target);
            const bool site = target.buildState != BuildState::Done;
            if (isStore(m_houseTypes, target)) {
                target.stock[delivery.ware] = plusOne(target.stock[delivery.ware]);
            } else if (const std::size_t slot =
                           inputSlot(m_houseEconomy, m_buildWares, target, delivery.ware);
                       slot < data::kHouseWareSlots) {
                target.wareIn[slot] = plusOne(target.wareIn[slot]);
                if (site) {
                    // A site's demand is met for good (L2), so the record ends with no target to reopen.
                    --target.inTransitDemand[slot];
                    delivery.target = {};
                }
            }
            if (site) {
                static_cast<void>(closeDelivery(recordId)); // free at the door, no order out of a site
                return;
            }
            // The carrier is free inside the target (L16) and takes an order out of it on the spot, before
            // the next pass (L17); the inside-the-source branch above picks the piece up in this tick.
            const EntityId<House> here = delivery.target;
            static_cast<void>(closeDelivery(recordId));
            if (takeOrderFrom(id, here)) {
                updateDeliver(id, unit);
            }
            return;
        }
    }

}
