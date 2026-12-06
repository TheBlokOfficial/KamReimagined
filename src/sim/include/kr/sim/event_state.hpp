#pragma once

#include <kr/sim/command.hpp>
#include <kr/sim/direction.hpp>
#include <kr/sim/entity_id.hpp>
#include <kr/sim/goal.hpp>
#include <kr/sim/house.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <variant>
#include <vector>

// Mission events (ADR-0031): one-shot rules "when the condition holds, do the actions", judged by World at
// slot 15b after the goals, and the per-hand message log they write. sim knows no script or events file;
// content builds the rules.

namespace kr::sim {

    // Far above the events of any mission; bound what a corrupt save can allocate.
    inline constexpr std::uint32_t kMaxMissionEvents = 255;
    inline constexpr std::uint32_t kMaxEventActions = 16;

    // Which of the tick's world events an event waits for besides `when`; None waits for none (hand and by
    // stay 0). Attacked waits for a non-reciprocal UnitAttacked of this tick with victimHand == hand and
    // attackerHand == by, and binds the attacker of the first such event in event-list order.
    enum class EventFilterKind : std::uint8_t { None, Attacked };
    struct EventFilter {
        EventFilterKind kind = EventFilterKind::None;
        std::uint8_t hand = 0;
        std::uint8_t by = 0;

        friend bool operator==(const EventFilter&, const EventFilter&) = default;
    };

    // Appends `text` (an index into the mission's .libx) to `hand`'s message log and emits MissionMessage,
    // whatever the hand's outcome.
    struct MessageAction {
        static constexpr std::string_view kSchemaName = "message";
        std::uint8_t hand = 0;
        std::uint16_t text = 0;

        friend bool operator==(const MessageAction&, const MessageAction&) = default;
    };

    // Orders the group to walk as a scenario order would, from Mission (no fog gate); its owner issues it.
    // A dead group or a tile the group cannot walk to (World::canGroupWalkTo) skips the action.
    struct GroupWalkAction {
        static constexpr std::string_view kSchemaName = "walk";
        OrderGroupWalk order;

        friend bool operator==(const GroupWalkAction&, const GroupWalkAction&) = default;
    };

    // Orders the group to attack the house whose footprint covers `house` when the event fires, from
    // Mission; no such house, a dead group or a house that is no enemy of the group's owner skips it.
    struct GroupAttackHouseAction {
        static constexpr std::string_view kSchemaName = "attackHouse";
        EntityId<Group> group;
        TilePos house;

        friend bool operator==(const GroupAttackHouseAction&, const GroupAttackHouseAction&) = default;
    };

    // Halts the group as a scenario order would; a dead group skips it.
    struct GroupHaltAction {
        static constexpr std::string_view kSchemaName = "halt";
        EntityId<Group> group;

        friend bool operator==(const GroupHaltAction&, const GroupHaltAction&) = default;
    };

    // Orders the group to attack the attacker bound by the event's Attacked filter, from Mission; a dead
    // group, an attacker dead or gone by then, or one that is no enemy of the group's owner skips it.
    struct GroupAttackUnitAction {
        static constexpr std::string_view kSchemaName = "attackUnit";
        EntityId<Group> group;

        friend bool operator==(const GroupAttackUnitAction&, const GroupAttackUnitAction&) = default;
    };

    // Alternatives are only ever appended: the save stores the index.
    using EventAction = std::variant<MessageAction, GroupWalkAction, GroupAttackHouseAction, GroupHaltAction,
                                     GroupAttackUnitAction>;

    struct MissionEvent {
        std::vector<ConditionNode> when; // a condition tree as a goal's, pre-order
        EventFilter on;
        std::vector<EventAction> actions; // run in order when the event fires
        bool fired = false; // set in the tick it fires, before its actions; it never fires again

        friend bool operator==(const MissionEvent&, const MissionEvent&) = default;
    };

    struct MessageLogEntry {
        std::uint32_t tick = 0;
        std::uint16_t text = 0;

        friend bool operator==(const MessageLogEntry&, const MessageLogEntry&) = default;
    };

    // World's mission event state, saved and hashed in full as one block.
    struct EventState {
        std::vector<MissionEvent> events;                           // in file order, which is the run order
        std::array<std::vector<MessageLogEntry>, kMaxPlayers> logs; // per hand, in delivery order

        // At most kMaxMissionEvents events, each valid by isValidEvent, and each hand's log no longer than
        // the message actions of fired events addressed to it, with ticks ascending and none past `tick`.
        [[nodiscard]] bool isValid(std::size_t houseTypeCount, std::size_t unitTypeCount,
                                   std::uint32_t tick) const noexcept;

        // Counts are bounded on load; isValid is left to the caller, which knows the type tables.
        template <class Ar, class Self> static void visit(Ar& ar, Self& self);
    };

    // A `when` isValidCondition takes, a filter that is None with hand = by = 0 or Attacked with two
    // different hands below kMaxPlayers, one to kMaxEventActions actions, every message to a hand below
    // kMaxPlayers and attackUnit only under an Attacked filter.
    [[nodiscard]] bool isValidEvent(const MissionEvent& event, std::size_t houseTypeCount,
                                    std::size_t unitTypeCount) noexcept;

}
