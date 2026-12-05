#pragma once

#include <kr/data/house_types.hpp>
#include <kr/data/json.hpp>
#include <kr/data/unit_types.hpp>

#include <cstdint>
#include <filesystem>
#include <string_view>
#include <vector>

namespace kr::data {

    // The things the Remake mission goal conditions 3, 4, 6, 7 and 8 look for (ADR-0025, "Remake conditions
    // as instances"): a condition holds while at least one house of `houses` is complete or at least one unit
    // of `units` is alive. Layout, one object per file, houses by key of houses.json:
    //   {"version": 1, "sets": [{"condition": 3, "houses": ["store", "school"], "units": ["any_warrior"]}]}
    // `units` takes "any_warrior" (every unit type of kind warrior) and "any_serf" (the serf type); both
    // members are optional, together they must name at least one thing.

    inline constexpr int kGoalSetsVersion = 1;

    struct GoalSet {
        std::uint8_t condition = 0;          // Remake goal condition number: 3, 4, 6, 7 or 8
        std::vector<std::uint8_t> houses;    // house type ids, ascending
        std::vector<std::uint8_t> unitTypes; // unit type ids, ascending: the expanded "any" entries

        friend bool operator==(const GoalSet&, const GoalSet&) = default;
    };

    struct GoalSets {
        std::vector<GoalSet> sets; // ascending by condition, each at most once

        // The set of this condition number; null when the file has none.
        [[nodiscard]] const GoalSet* find(std::uint8_t condition) const noexcept;
    };

    struct GoalSetsResult {
        GoalSets table; // meaningful only when ok()
        JsonError error;

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    // The Remake goal conditions that have a set; 1, 2 and 5 are not about things that exist (ADR-0025).
    [[nodiscard]] constexpr bool isSupportedGoalCondition(std::int64_t condition) noexcept {
        return condition == 3 || condition == 4 || condition == 6 || condition == 7 || condition == 8;
    }

    // Appends the unit type ids a `units` entry stands for ("any_warrior": every warrior type, "any_serf":
    // the serf type); false, nothing added, for another name or a table without the serf. Also the unit keys
    // of the mission events' count condition.
    [[nodiscard]] bool expandUnitEntry(std::string_view name, const UnitTypeTable& units,
                                       std::vector<std::uint8_t>& out);

    // Strict: an unknown key, a repeated or unsupported condition, an unknown house key or "any" name, a
    // house listed twice or an empty set is an error.
    [[nodiscard]] GoalSetsResult parseGoalSets(std::string_view text, const HouseTypeTable& houses,
                                               const UnitTypeTable& units);
    [[nodiscard]] GoalSetsResult readGoalSets(const std::filesystem::path& path, const HouseTypeTable& houses,
                                              const UnitTypeTable& units);

}
