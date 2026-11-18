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
        constexpr std::int32_t kBuilderMoved100 = 150;  // G2 L6: the re-walk once it moved more than 1.5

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
            // ADR-0020 §10: the stay after a food hand-over at T ends at T + 5; hungry, the serf goes to eat,
            // else it is free from this tick.
            if (unit.deliveryHold > 0 && std::holds_alternative<NoTask>(unit.task)) {
                if (--unit.deliveryHold > 0) {
                    return;
                }
                unit.action = StayAction{};
                m_logisticsDirty = true;
                if (sendToEat(id, unit)) {
                    return;
                }
            }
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
            const DeliveryTarget next = delivery.pickedUp ? findNewTarget(id, delivery) : DeliveryTarget{};
            if (next.house.empty() && next.unit.empty()) {
                static_cast<void>(closeDelivery(recordId));
                return;
            }
            retargetDelivery(recordId, next.house, next.unit);
            unit.thought = UnitThought::Quest;
            // D6: only the any-store fallback picks a store not in Delivery.
            const bool forced =
                !next.house.empty() && m_houses.get(next.house)->deliveryMode != DeliveryMode::Delivery;
            *task = DeliverTask{.delivery = recordId,
                                .phase = DeliverPhase::Rethink,
                                .ticksLeft = kRethinkTicks,
                                .forced = forced};
        };
        switch (task->phase) {
        case DeliverPhase::ToSource:
        case DeliverPhase::ToTarget: {
            const bool toSource = task->phase == DeliverPhase::ToSource;
            const EntityId<House> houseId = toSource ? delivery.source : delivery.target;
            // Not alive: the target was destroyed after the pickup (World::destroyHouse).
            House* const found = m_houses.isAlive(houseId) ? m_houses.get(houseId) : nullptr;
            // D5: the input slot of a TakeOut piece out of an ordinary house, else kHouseWareSlots.
            const std::size_t takeOutSlot =
                toSource && found != nullptr && !isStockTarget(m_houseTypes, *found) &&
                        !isMarket(m_houseTypes, *found) &&
                        wareSlot(m_houseEconomy, found->type, false, delivery.ware) >= data::kHouseWareSlots
                    ? wareSlot(m_houseEconomy, found->type, true, delivery.ware)
                    : data::kHouseWareSlots;
            // D5 (Remake ShouldAbandonDeliveryFrom): production may consume a reserved input piece; with none
            // left the serf gives up. Several serfs for fewer pieces go on until one finds none. So does
            // equipping with a barracks' reserved piece (House::reserved).
            const bool consumed =
                (takeOutSlot < data::kHouseWareSlots && takeOutInput(*found, takeOutSlot) < 1) ||
                (toSource && found != nullptr && sim::isBarracks(m_houseTypes, *found) &&
                 found->stock[delivery.ware] < 1);
            if (found != nullptr && unit.insideHouse && unit.insideOf == houseId) {
                House& house = *found;
                // Consumed while the serf went in: it steps out free (L23).
                if (consumed) {
                    static_cast<void>(closeDelivery(recordId));
                    return;
                }
                // L18, L19: a better target, then the piece comes off the source as the stay inside starts.
                if (const EntityId<House> better = toSource ? findBetterTarget(delivery) : EntityId<House>{};
                    !better.empty()) {
                    retargetDelivery(recordId, better);
                }
                if (toSource && isStockTarget(m_houseTypes, house)) {
                    --house.stock[delivery.ware];
                    --house.reserved[delivery.ware];
                } else if (toSource && isMarket(m_houseTypes, house)) {
                    // D5: a TakeOut In piece first, as sourceReservation gives it back.
                    const bool in =
                        &sourceReservation(house, delivery.ware, true) == &house.reserved[delivery.ware];
                    --(in ? house.stock : house.marketOut)[delivery.ware];
                    --(in ? house.reserved : house.marketOutReserved)[delivery.ware];
                } else if (const std::size_t slot =
                               wareSlot(m_houseEconomy, house.type, false, delivery.ware);
                           toSource && slot < data::kHouseWareSlots) {
                    --house.wareOut[slot];
                    --house.reservedOut[slot];
                } else if (const std::size_t in = wareSlot(m_houseEconomy, house.type, true, delivery.ware);
                           toSource && in < data::kHouseWareSlots) {
                    // D5: a TakeOut input piece; the house asks for it again (Remake WareTakeFromIn).
                    --house.wareIn[in];
                    --house.reservedIn[in];
                    updateInputDemand(house);
                }
                delivery.pickedUp = delivery.pickedUp || toSource;
                *task = DeliverTask{.delivery = recordId,
                                    .phase = toSource ? DeliverPhase::InSource : DeliverPhase::InTarget,
                                    .ticksLeft = kDeliveryStayTicks};
                return;
            }
            if (!toSource && !delivery.targetUnit.empty()) {
                // G2 L6: to within 1.42 of the builder, alive while the record names it (L7). A builder
                // more than 1.5 away from where the walk aimed is followed from the walk's next node.
                const TilePos builder = m_units.get(delivery.targetUnit)->tile;
                if (auto* walk = std::get_if<WalkAction>(&unit.action);
                    walk != nullptr && task->walking &&
                    diagLength100(task->aim, builder) > kBuilderMoved100) {
                    walk->newTarget = builder;
                    walk->newDistance100 = kBesideBuilder100;
                    task->aim = builder;
                }
                if (!isIdle(unit)) {
                    return;
                }
                if (unit.insideHouse) {
                    static_cast<void>(leaveHouse(id));
                    return;
                }
                // ADR-0020 F4, F6, tick T: food goes over the tick the walk ends within 1.5 of the warrior,
                // fed meanwhile or not, and fills him up; the serf then stays locked 5 ticks.
                if (Unit& warrior = *m_units.get(delivery.targetUnit);
                    isFoodWare(m_wares, delivery.ware) &&
                    m_unitDefinitions.types.types[static_cast<std::size_t>(warrior.type)].kind ==
                        data::UnitKind::Warrior &&
                    diagLength100(unit.tile, builder) <= kBuilderMoved100) {
                    warrior.condition = m_unitDefinitions.types.rules.maxCondition;
                    warrior.foodRequested = false; // first, so closing the record does not list him again
                    static_cast<void>(closeDelivery(recordId));
                    unit.deliveryHold = kDeliveryStayTicks;
                    unit.action = StayAction{.locked = true};
                    return;
                }
                if (diagLength100(unit.tile, builder) <= kBesideBuilder100) {
                    *task = DeliverTask{.delivery = recordId,
                                        .phase = DeliverPhase::InTarget,
                                        .ticksLeft = kDeliveryStayTicks};
                    return;
                }
                // Also after a walk that ended short of a builder that moved less than the re-walk bound.
                if (!walkUnitTo(id, RouteGoal{.target = builder, .distance100 = kBesideBuilder100},
                                RouteMode::Free)) {
                    abandon();
                    return;
                }
                task->walking = true;
                task->aim = builder;
                return;
            }
            // D6, every step while outside: a target stops taking from its real mode, unless forced. A Closed
            // source keeps giving; a source whose pending mode left TakeOut ends a walk to a TakeOut piece
            // (D5, an input piece or a market's In), at its door too, as does a store or barracks evacuation
            // whose ware the owner keeps in (stockPairAllowed).
            // D8: a store or barracks refusing the ware stops taking it like a Closed one, a forced walk too,
            // since the any-store fallback never picks a store that refuses the ware.
            const bool refused = !toSource && found != nullptr && !unit.insideHouse &&
                                 isStockTarget(m_houseTypes, *found) && found->notAccept[delivery.ware];
            const bool closed = (!toSource && !task->forced && found != nullptr && !unit.insideHouse &&
                                 found->deliveryMode != DeliveryMode::Delivery) ||
                                refused;
            const bool withdrawn =
                toSource && found != nullptr && !unit.insideHouse &&
                ((found->pendingMode != DeliveryMode::TakeOut &&
                  (isMarket(m_houseTypes, *found) ? found->reserved[delivery.ware] > 0
                                                  : takeOutSlot < data::kHouseWareSlots)) ||
                 (m_houses.isAlive(delivery.target) &&
                  !stockPairAllowed(*found, *m_houses.get(delivery.target), delivery.ware,
                                    found->pendingMode)) ||
                 consumed);
            // D8, while walking and at the door: a town hall turns gold back once its stock and the gold
            // taken for it, this piece included, pass its max (economy-g5-townhall-gold.md §2), unless
            // forced.
            const bool overMax = [&] {
                if (toSource || task->forced || found == nullptr || unit.insideHouse ||
                    found->buildState != BuildState::Done || !m_houseTypes.types[found->type].maxGold) {
                    return false;
                }
                const std::size_t slot = inputSlot(m_houseEconomy, m_buildWares, *found, delivery.ware);
                return slot < data::kHouseWareSlots && found->wareIn[slot] + found->inTransitDemand[slot] >
                                                           *m_houseTypes.types[found->type].maxGold;
            }();
            if ((closed || overMax || withdrawn) && task->walking &&
                std::holds_alternative<WalkAction>(unit.action)) {
                // The step under way ends first; retried while an exchange or a push holds the walk.
                static_cast<void>(abandonWalk(id));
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
            if (found == nullptr) {
                abandon();
                return;
            }
            const TilePos door{.x = found->x + m_houseTypes.types[found->type].entranceOffsetX(),
                               .y = found->y + 1};
            // D6: a redirect of the piece; at the door the serf delivers. D8: past a town hall's max, at the
            // door too.
            if ((closed && unit.tile != door) || overMax || withdrawn) {
                abandon();
                return;
            }
            if (unit.tile == door && !toSource && found->buildState != BuildState::Done) {
                // L5: a site is not entered; the piece goes over facing the door in the tick the carrier
                // reaches it, so it leaves the hands as it shows on the site (KaM Remake: one task step).
                unit.direction = Direction::N;
                *task = DeliverTask{.delivery = recordId, .phase = DeliverPhase::InTarget, .ticksLeft = 0};
                updateDeliver(id, unit);
                return;
            }
            if (unit.tile == door && !toSource && isMarket(m_houseTypes, *found) &&
                (found->marketAmount == 0 || found->marketFrom != delivery.ware)) {
                // M10: a market takes only its From while trades are left; checked at the door, so a serf
                // already inside when the trade stops still hands the piece over (to Out).
                abandon();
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
            *task =
                DeliverTask{.delivery = recordId, .phase = DeliverPhase::ToTarget, .forced = task->forced};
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
            if (!delivery.targetUnit.empty()) {
                // G2 L6: a builder gone from beside the carrier is walked to again.
                if (diagLength100(unit.tile, m_units.get(delivery.targetUnit)->tile) > kBesideBuilder100) {
                    *task = DeliverTask{.delivery = recordId, .phase = DeliverPhase::ToTarget};
                    updateDeliver(id, unit);
                    return;
                }
                // F9: taken from the dig2 swing on and consumed with the record, with no refund; retried
                // every five ticks before it.
                if (handOverBuildWare(delivery.targetUnit, delivery.ware)) {
                    static_cast<void>(closeDelivery(recordId));
                } else {
                    task->ticksLeft = kDeliveryStayTicks;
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
            // M9, M10: From while trades are left goes to In and trades on this tick; any other piece goes
            // to Out, offered at once.
            const bool traded = isMarket(m_houseTypes, target) && target.marketAmount > 0 &&
                                target.marketFrom == delivery.ware;
            if (traded) {
                target.stock[delivery.ware] = plusOne(target.stock[delivery.ware]);
            } else if (isMarket(m_houseTypes, target)) {
                target.marketOut[delivery.ware] = plusOne(target.marketOut[delivery.ware]);
            } else if (isStockTarget(m_houseTypes, target)) {
                target.stock[delivery.ware] = plusOne(target.stock[delivery.ware]);
            } else if (const std::size_t slot =
                           inputSlot(m_houseEconomy, m_buildWares, target, delivery.ware);
                       slot < data::kHouseWareSlots) {
                target.wareIn[slot] = plusOne(target.wareIn[slot]);
                startTraining(target); // S4: on the gold's delivery tick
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
            // the next pass (L17); the inside-the-source branch above picks the piece up in this tick, and
            // with no order the free carrier starts out in this tick too (KaM Remake phase 8).
            const EntityId<House> here = delivery.target;
            static_cast<void>(closeDelivery(recordId));
            if (traded) {
                exchangeMarket(here, target);
            }
            if (unit.condition >= m_unitDefinitions.types.rules.hungryBelow) {
                static_cast<void>(takeOrderFrom(id, here));
            } else if (innSeats(target)) {
                // I2, I3: hungry, it takes no order out; in an inn that seats it, it eats from this tick,
                // the piece just handed over already in stock.
                unit.task = EatTask{.inn = here, .phase = EatPhase::Enter};
                unit.thought = UnitThought::None;
                updateEat(id, unit);
                return;
            }
            updateDeliver(id, unit);
            return;
        }
    }

}
