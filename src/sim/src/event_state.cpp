#include "command_visit.hpp"
#include "condition_visit.hpp"

#include <kr/core/archive.hpp>
#include <kr/sim/event_state.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace kr::sim {

    namespace {

        template <class Variant, std::size_t... Index>
        bool emplaceAction(Variant& action, std::size_t index, std::index_sequence<Index...> /*all*/) {
            return ((index == Index ? (action.template emplace<Index>(), true) : false) || ...);
        }

        template <class Ar, class Action> void visitActionFields(Ar& ar, Action& action) {
            using T = std::remove_const_t<Action>;
            if constexpr (std::is_same_v<T, MessageAction>) {
                ar.value(action.hand);
                ar.value(action.text);
            } else if constexpr (std::is_same_v<T, GroupWalkAction>) {
                visitCommand(ar, action.order);
            } else if constexpr (std::is_same_v<T, GroupAttackHouseAction>) {
                EntityId<Group>::visit(ar, action.group);
                ar.value(action.house.x);
                ar.value(action.house.y);
            } else {
                static_assert(std::is_same_v<T, GroupHaltAction> || std::is_same_v<T, GroupAttackUnitAction>);
                EntityId<Group>::visit(ar, action.group);
            }
        }

        [[nodiscard]] bool isValidFilter(const EventFilter& filter) noexcept {
            switch (filter.kind) {
            case EventFilterKind::None:
                return filter == EventFilter{};
            case EventFilterKind::Attacked:
                return filter.hand < kMaxPlayers && filter.by < kMaxPlayers && filter.hand != filter.by;
            }
            return false;
        }

        // The first non-reciprocal UnitAttacked among `tickEvents` that `filter` waits for, or null.
        [[nodiscard]] const UnitAttacked* findAttack(const EventFilter& filter,
                                                     std::span<const WorldEvent> tickEvents) noexcept {
            for (const WorldEvent& tickEvent : tickEvents) {
                const auto* attack = std::get_if<UnitAttacked>(&tickEvent);
                if (attack != nullptr && !attack->reciprocal && attack->victimHand == filter.hand &&
                    attack->attackerHand == filter.by) {
                    return attack;
                }
            }
            return nullptr;
        }

        // u8 alternative index, then the alternative's fields; a load with an unknown index fails.
        template <class Ar, class Action> void visitAction(Ar& ar, Action& action) {
            if constexpr (Ar::kLoading) {
                std::uint8_t index = 0;
                ar.value(index);
                if (!ar.ok()) {
                    return;
                }
                if (!emplaceAction(action, index,
                                   std::make_index_sequence<std::variant_size_v<EventAction>>{})) {
                    ar.check(false);
                    return;
                }
            } else {
                ar.value(static_cast<std::uint8_t>(action.index()));
            }
            std::visit([&ar](auto& alternative) { visitActionFields(ar, alternative); }, action);
        }

        template <class Ar, class Event> void visitEvent(Ar& ar, Event& event) {
            visitConditionNodes(ar, event.when);
            ar.value(event.on.kind);
            ar.value(event.on.hand);
            ar.value(event.on.by);
            auto actionCount = static_cast<std::uint32_t>(event.actions.size());
            ar.count(actionCount, kMaxEventActions);
            if constexpr (Ar::kLoading) {
                if (ar.ok()) {
                    event.actions.resize(actionCount);
                }
            }
            for (auto& action : event.actions) {
                visitAction(ar, action);
                if (!ar.ok()) {
                    return;
                }
            }
            ar.value(event.fired);
        }

    }

    bool isValidEvent(const MissionEvent& event, std::size_t houseTypeCount,
                      std::size_t unitTypeCount) noexcept {
        const bool bindsAttacker = event.on.kind == EventFilterKind::Attacked;
        return isValidFilter(event.on) && !event.actions.empty() &&
               event.actions.size() <= kMaxEventActions &&
               isValidCondition(event.when, houseTypeCount, unitTypeCount) &&
               std::ranges::all_of(event.actions, [bindsAttacker](const EventAction& action) {
                   // Group and house references go stale in play and are skipped when the event fires.
                   if (const auto* message = std::get_if<MessageAction>(&action)) {
                       return message->hand < kMaxPlayers;
                   }
                   return bindsAttacker || !std::holds_alternative<GroupAttackUnitAction>(action);
               });
    }

    bool EventState::isValid(std::size_t houseTypeCount, std::size_t unitTypeCount,
                             std::uint32_t tick) const noexcept {
        if (events.size() > kMaxMissionEvents) {
            return false;
        }
        std::array<std::size_t, kMaxPlayers> delivered{};
        for (const MissionEvent& event : events) {
            if (!isValidEvent(event, houseTypeCount, unitTypeCount)) {
                return false;
            }
            for (const EventAction& action : event.actions) {
                if (const auto* message = std::get_if<MessageAction>(&action);
                    message != nullptr && event.fired) {
                    ++delivered[message->hand];
                }
            }
        }
        for (std::size_t hand = 0; hand < kMaxPlayers; ++hand) {
            const std::vector<MessageLogEntry>& log = logs[hand];
            if (log.size() > delivered[hand] || !std::ranges::is_sorted(log, {}, &MessageLogEntry::tick) ||
                (!log.empty() && log.back().tick > tick)) {
                return false;
            }
        }
        return true;
    }

    template <class Ar, class Self> void EventState::visit(Ar& ar, Self& self) {
        ar.marker("events");
        auto eventCount = static_cast<std::uint32_t>(self.events.size());
        ar.count(eventCount, kMaxMissionEvents);
        if constexpr (Ar::kLoading) {
            if (ar.ok()) {
                self.events.resize(eventCount);
            }
        }
        for (auto& event : self.events) {
            visitEvent(ar, event);
            if (!ar.ok()) {
                return;
            }
        }
        for (auto& log : self.logs) {
            auto entryCount = static_cast<std::uint32_t>(log.size());
            ar.count(entryCount, kMaxMissionEvents * kMaxEventActions);
            if constexpr (Ar::kLoading) {
                if (!ar.ok()) {
                    return;
                }
                log.resize(entryCount);
            }
            for (auto& entry : log) {
                ar.value(entry.tick);
                ar.value(entry.text);
            }
        }
    }

    template void EventState::visit<core::SaveArchive, const EventState>(core::SaveArchive&,
                                                                         const EventState&);
    template void EventState::visit<core::LoadArchive, EventState>(core::LoadArchive&, EventState&);
    template void EventState::visit<core::HashArchive, const EventState>(core::HashArchive&,
                                                                         const EventState&);
    template void EventState::visit<core::SchemaArchive, const EventState>(core::SchemaArchive&,
                                                                           const EventState&);

    // ADR-0031 slot 15b: in file order; `fired` is set before the actions run. Filters see only the world
    // events the tick produced before 15b, not the MissionMessage events earlier rules emit here.
    void World::updateEvents() {
        const std::size_t seen = m_events.size();
        for (MissionEvent& event : m_missionEvents.events) {
            if (event.fired || !conditionHolds(event.when, 0)) {
                continue;
            }
            EntityId<Unit> attacker;
            if (event.on.kind == EventFilterKind::Attacked) {
                const UnitAttacked* attack = findAttack(event.on, std::span(m_events).first(seen));
                if (attack == nullptr) {
                    continue;
                }
                attacker = attack->attacker;
            }
            event.fired = true;
            for (const EventAction& action : event.actions) {
                // Group orders bypass apply(hand, ...), which takes the source from the hand's controller:
                // Mission skips the fog gates, and the order takes effect in the next tick's group phase.
                // orderGroup* changes nothing for a dead group or a target it rejects (an attacker dead by
                // now among them), which skips the action.
                std::visit(
                    [this, attacker]<class Action>(const Action& alternative) {
                        if constexpr (std::is_same_v<Action, MessageAction>) {
                            m_missionEvents.logs[alternative.hand].push_back({m_tick, alternative.text});
                            m_events.emplace_back(MissionMessage{alternative.hand, alternative.text});
                        } else if constexpr (std::is_same_v<Action, GroupWalkAction>) {
                            // As KaM Remake's GroupOrderWalk: a tile the group cannot reach is no order, not
                            // a walk to the nearest reachable tile.
                            const OrderGroupWalk& order = alternative.order;
                            if (canGroupWalkTo(order.group, order.tile)) {
                                static_cast<void>(orderGroupWalk(order.group, order.tile, order.direction,
                                                                 OrderSource::Mission));
                            }
                        } else if constexpr (std::is_same_v<Action, GroupAttackHouseAction>) {
                            static_cast<void>(orderGroupAttackHouse(
                                alternative.group, houseAt(alternative.house), OrderSource::Mission));
                        } else if constexpr (std::is_same_v<Action, GroupHaltAction>) {
                            static_cast<void>(orderGroupHalt(alternative.group));
                        } else {
                            static_assert(std::is_same_v<Action, GroupAttackUnitAction>);
                            static_cast<void>(
                                orderGroupAttackUnit(alternative.group, attacker, OrderSource::Mission));
                        }
                    },
                    action);
            }
        }
    }

    bool World::setMissionEvents(std::vector<MissionEvent> events) {
        EventState state;
        state.events = std::move(events);
        if (!state.isValid(m_houseTypes.types.size(), m_unitDefinitions.types.types.size(), m_tick)) {
            return false;
        }
        m_missionEvents = std::move(state);
        return true;
    }

    std::span<const MessageLogEntry> World::messageLog(std::uint8_t hand) const noexcept {
        if (hand >= kMaxPlayers) {
            return {};
        }
        return m_missionEvents.logs[hand];
    }

}
