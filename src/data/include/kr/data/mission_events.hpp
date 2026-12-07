#pragma once

#include <kr/data/json.hpp>
#include <kr/data/unit_dat.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace kr::data {

    // The per-mission events file the asset import generates from a campaign mission's script (ADR-0031,
    // docs/design/mission-events.md "File and import"): one-shot rules "when the condition holds, do the
    // actions". Version 1 holds the conditions of EventCondition and the actions below; later slices add
    // actions and top-level keys. Layout, one object per file:
    //   {"version": 1, "events": [{"when": {"time": {"op": ">=", "ticks": N}},
    //                              "do": [{"message": {"hand": H, "text": K}}]}]}
    // `text` is the index of `<$K>` in the mission's .libx, resolved at display time. Group actions:
    //   {"walk": {"group": [X, Y], "to": [X, Y], "facing": "S"}} (facing optional)
    //   {"attackHouse": {"group": [X, Y], "house": [X, Y]}}
    //   {"halt": {"group": [X, Y]}}
    //   {"attackUnit": {"group": [X, Y], "target": "attacker"}} (only in an event with `on`)
    // `when` is optional (missing means true); `on` waits for a world event of the tick and binds its unit:
    //   "on": {"attacked": {"hand": H, "by": B}}: a unit of H attacked by a unit of B, binding the attacker

    inline constexpr int kMissionEventsVersion = 1;
    inline constexpr std::size_t kMaxMissionEvents = 255;
    inline constexpr std::size_t kMaxEventActions = 16;
    inline constexpr std::size_t kMaxStartActions = 16;

    // Node limit of one `when`, as sim::kMaxGoalNodes.
    inline constexpr std::size_t kMaxEventConditionNodes = 255;

    enum class EventOp : std::uint8_t { Equal, AtLeast, AtMost };

    // The kinds list as sim::ConditionKind, in the same order.
    enum class EventConditionKind : std::uint8_t { Count, Outcome, Time, All, Any };

    // One node of a `when` tree stored flat in pre-order, as sim::ConditionNode: `size` is the node count of
    // its subtree, itself included (1 for a leaf). Which fields a kind uses:
    //   Time:    op, value = ticks
    //   Count:   hand, houses (house keys), units (unit keys), op, value = n; at least one key
    //   Outcome: hand, won
    //   All/Any: the children follow
    // The JSON:  {"time": {"op", "ticks"}}, {"count": {"hand", "houses": [keys], "units": [keys], "op",
    // "n"}},
    // {"outcome": {"hand", "is": "won"|"lost"}}, {"all": [..]}, {"any": [..]}. Unit keys are goal_sets.json's
    // "any_warrior" and "any_serf"; content resolves the keys.
    struct EventCondition {
        EventConditionKind kind = EventConditionKind::Time;
        EventOp op = EventOp::AtLeast;
        std::uint8_t hand = 0;
        bool won = false;
        std::uint32_t value = 0;
        std::vector<std::string> houses;
        std::vector<std::string> units;
        std::uint16_t size = 1;

        friend bool operator==(const EventCondition&, const EventCondition&) = default;
    };

    // A `when` of one Time node.
    [[nodiscard]] inline std::vector<EventCondition> makeTimeCondition(EventOp op, std::uint32_t ticks) {
        EventCondition node;
        node.kind = EventConditionKind::Time;
        node.op = op;
        node.value = ticks;
        return {std::move(node)};
    }

    struct MessageAction {
        std::uint8_t hand = 0;
        std::uint16_t text = 0;

        friend bool operator==(const MessageAction&, const MessageAction&) = default;
    };

    // A map tile, 0-based as sim::TilePos (the importer converts the script's 1-based coordinates).
    struct EventTile {
        std::uint16_t x = 0;
        std::uint16_t y = 0;

        friend bool operator==(const EventTile&, const EventTile&) = default;
    };

    // `group` is the tile of a member of the group at mission start; content resolves it once.
    struct WalkAction {
        EventTile group;
        EventTile to;
        std::optional<UnitDirection> facing; // none: the group keeps its direction

        friend bool operator==(const WalkAction&, const WalkAction&) = default;
    };

    // `house` is resolved when the event fires, to the house whose footprint covers it.
    struct AttackHouseAction {
        EventTile group;
        EventTile house;

        friend bool operator==(const AttackHouseAction&, const AttackHouseAction&) = default;
    };

    struct HaltAction {
        EventTile group;

        friend bool operator==(const HaltAction&, const HaltAction&) = default;
    };

    // Attacks the attacker the event's `on` bound; the JSON's "target" is always "attacker".
    struct AttackUnitAction {
        EventTile group;

        friend bool operator==(const AttackUnitAction&, const AttackUnitAction&) = default;
    };

    using EventAction =
        std::variant<MessageAction, WalkAction, AttackHouseAction, HaltAction, AttackUnitAction>;

    // `on: {attacked: {hand, by}}`; hand and by differ.
    struct EventAttacked {
        std::uint8_t hand = 0;
        std::uint8_t by = 0;

        friend bool operator==(const EventAttacked&, const EventAttacked&) = default;
    };

    struct MissionEvent {
        std::vector<EventCondition> when; // pre-order tree; empty when the file has no `when` (true)
        std::vector<EventAction> actions; // in script order, at least one
        std::optional<EventAttacked> on;  // last, so the {when, actions} initialisers stay valid

        friend bool operator==(const MissionEvent&, const MissionEvent&) = default;
    };

    // Each standalone unit and each group of `hands` starts at a condition drawn uniformly from
    // [minPercent, maxPercent] of the maximum; a group's draw applies to all its members. Hands are distinct.
    struct RandomConditionAction {
        std::vector<std::uint8_t> hands;
        std::uint8_t minPercent = 0;
        std::uint8_t maxPercent = 100;

        friend bool operator==(const RandomConditionAction&, const RandomConditionAction&) = default;
    };

    // What the mission does once at the start, before tick 1, in file order. The JSON:
    //   "start": [{"randomCondition": {"hands": [H, ..], "minPercent": N, "maxPercent": M}}]
    using StartAction = std::variant<RandomConditionAction>;

    struct MissionEvents {
        std::vector<MissionEvent> events; // in file order, which is also the order they run
        std::vector<StartAction> start = {};

        friend bool operator==(const MissionEvents&, const MissionEvents&) = default;
    };

    struct MissionEventsResult {
        std::optional<MissionEvents> events;
        std::string error; // empty on success: the file position and the reason

        [[nodiscard]] bool ok() const noexcept { return events.has_value(); }
    };

    // Strict: an unknown key, an unknown condition or action, a hand above 15, a rule with no action, an
    // `on` whose hand and by are equal, an `attackUnit` in a rule without `on` and counts above the limits
    // are errors.
    [[nodiscard]] MissionEventsResult parseMissionEvents(std::string_view text);
    [[nodiscard]] MissionEventsResult readMissionEvents(const std::filesystem::path& path);

    // The same rules from an already parsed JSON array (a scenario file's "events"); appends to `out`.
    [[nodiscard]] bool readMissionEventList(const JsonValue& list, std::vector<MissionEvent>& out,
                                            JsonError& error);

    // The same from an already parsed JSON array (a scenario file's "start"); appends to `out`.
    [[nodiscard]] bool readMissionStartList(const JsonValue& list, std::vector<StartAction>& out,
                                            JsonError& error);

    // The file's text; the inverse of parseMissionEvents.
    [[nodiscard]] std::string writeMissionEvents(const MissionEvents& events);

}
