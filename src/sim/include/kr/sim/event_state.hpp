#pragma once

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

    // Which of the tick's world events an event waits for besides `when`; None waits for none. The fields
    // are saved from the start so the filter kinds of later slices (attacked{hand, by}) keep the layout.
    enum class EventFilterKind : std::uint8_t { None };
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

    // Alternatives are only ever appended: the save stores the index.
    using EventAction = std::variant<MessageAction>;

    struct MissionEvent {
        std::vector<ConditionNode> when; // a condition tree as a goal's, pre-order
        EventFilter on;
        std::vector<EventAction> actions; // run in order when the event fires
        bool fired = false;               // set in the tick it fires, before its actions; it never fires again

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

    // A `when` isValidCondition takes, no filter yet, one to kMaxEventActions actions and every message to a
    // hand below kMaxPlayers.
    [[nodiscard]] bool isValidEvent(const MissionEvent& event, std::size_t houseTypeCount,
                                    std::size_t unitTypeCount) noexcept;

}
