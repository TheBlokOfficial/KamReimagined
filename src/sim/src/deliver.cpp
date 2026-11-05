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
        constexpr std::uint16_t kIdleStayTicks = 60; // L23: Stay(60)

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
        switch (task->phase) {
        case DeliverPhase::ToSource:
        case DeliverPhase::ToTarget: {
            const bool toSource = task->phase == DeliverPhase::ToSource;
            const EntityId<House> houseId = toSource ? delivery.source : delivery.target;
            House& house = *m_houses.get(houseId);
            if (unit.insideHouse && unit.insideOf == houseId) {
                // L18: the piece comes off the source as the stay inside starts.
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
            const TilePos door{.x = house.x + m_houseTypes.types[house.type].entranceOffsetX(),
                               .y = house.y + 1};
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
                // No route, or the walk ended away from the door: the record ends and a piece in hand is
                // lost. G1-9b replaces this with the abandonment and its new target (L20).
                static_cast<void>(closeDelivery(recordId));
                return;
            }
            task->walking = true;
            return;
        }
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
            // L18 hand-over: the piece goes in here, and closeDelivery takes it off inTransitDemand and
            // recomputes the demand (L5) with it counted, so every counter changes exactly once (L21).
            House& target = *m_houses.get(delivery.target);
            if (isStore(m_houseTypes, target)) {
                target.stock[delivery.ware] = plusOne(target.stock[delivery.ware]);
            } else if (const std::size_t slot = wareSlot(m_houseEconomy, target.type, true, delivery.ware);
                       slot < data::kHouseWareSlots) {
                target.wareIn[slot] = plusOne(target.wareIn[slot]);
            }
            // The carrier is free inside the target (L16, L17).
            static_cast<void>(closeDelivery(recordId));
            return;
        }
    }

}
