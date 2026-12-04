#pragma once

#include <kr/data/json.hpp>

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
    // actions". Version 1 holds the `time` condition and the `message` action; later slices add conditions,
    // actions and top-level keys. Layout, one object per file:
    //   {"version": 1, "events": [{"when": {"time": {"op": ">=", "ticks": N}},
    //                              "do": [{"message": {"hand": H, "text": K}}]}]}
    // `text` is the index of `<$K>` in the mission's .libx, resolved at display time.

    inline constexpr int kMissionEventsVersion = 1;
    inline constexpr std::size_t kMaxMissionEvents = 255;
    inline constexpr std::size_t kMaxEventActions = 16;

    enum class TimeOp : std::uint8_t { Equal, AtLeast, AtMost };

    struct TimeCondition {
        TimeOp op = TimeOp::AtLeast;
        std::uint32_t ticks = 0;

        friend bool operator==(const TimeCondition&, const TimeCondition&) = default;
    };

    struct MessageAction {
        std::uint8_t hand = 0;
        std::uint16_t text = 0;

        friend bool operator==(const MessageAction&, const MessageAction&) = default;
    };

    using EventAction = std::variant<MessageAction>;

    struct MissionEvent {
        TimeCondition when;
        std::vector<EventAction> actions; // in script order, at least one

        friend bool operator==(const MissionEvent&, const MissionEvent&) = default;
    };

    struct MissionEvents {
        std::vector<MissionEvent> events; // in file order, which is also the order they run

        friend bool operator==(const MissionEvents&, const MissionEvents&) = default;
    };

    struct MissionEventsResult {
        std::optional<MissionEvents> events;
        std::string error; // empty on success: the file position and the reason

        [[nodiscard]] bool ok() const noexcept { return events.has_value(); }
    };

    // Strict: an unknown key, an unknown condition or action, a hand above 15, a rule with no action and
    // counts above the limits are errors.
    [[nodiscard]] MissionEventsResult parseMissionEvents(std::string_view text);
    [[nodiscard]] MissionEventsResult readMissionEvents(const std::filesystem::path& path);

    // The same rules from an already parsed JSON array (a scenario file's "events"); appends to `out`.
    [[nodiscard]] bool readMissionEventList(const JsonValue& list, std::vector<MissionEvent>& out,
                                            JsonError& error);

    // The file's text; the inverse of parseMissionEvents.
    [[nodiscard]] std::string writeMissionEvents(const MissionEvents& events);

}
