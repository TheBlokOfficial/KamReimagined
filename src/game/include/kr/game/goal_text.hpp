#pragma once

#include <kr/data/localized_texts.hpp>
#include <kr/sim/world.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace kr::game {

    // Remake texts of the goals page (deviations #57): the page heading, the sentence with five slots
    // (%0:s .. %4:s) and its words, the house list, the units and time words, and the decided-hand lines.
    inline constexpr std::uint32_t kGoalsText = 447;
    inline constexpr std::uint32_t kGoalSentenceText = 1519;
    inline constexpr std::uint32_t kGoalWinText = 1520;
    inline constexpr std::uint32_t kGoalSurviveText = 1521;
    inline constexpr std::uint32_t kGoalDestroyedText = 1522;
    inline constexpr std::uint32_t kGoalSavedText = 1523;
    inline constexpr std::uint32_t kGoalMainBuildingsText = 1524;
    inline constexpr std::uint32_t kGoalTroopsText = 437;
    inline constexpr std::uint32_t kGoalTimeText = 439;
    inline constexpr std::uint32_t kGoalVictoryText = 330;
    inline constexpr std::uint32_t kGoalDefeatText = 333;

    // Victory goals come first on the page, then Survive goals (the Defeat group).
    enum class GoalGroup : std::uint8_t { Victory, Defeat };

    // One row of the goals page (side-pages-layout.md 1). A `heading` row is a sub-heading ("One of:") with
    // no progress; the others are a goal leaf, or leaves of several hands merged into one. `depth` indents
    // the rows under an Any heading. `progress` is the short right-hand column ("3 left", "2/5", "done").
    struct GoalRow {
        std::string text;
        std::string progress;
        std::uint8_t depth = 0;
        GoalGroup group = GoalGroup::Victory;
        bool met = false;
        bool heading = false;
    };

    // "Victory!" or "Defeat" once `hand` is decided, else empty: the page's title row shows it.
    [[nodiscard]] std::string describeGoalsBanner(const sim::World& world, std::uint8_t hand,
                                                  const data::LocalizedTexts& texts);

    // The rows of `hand`'s goals, each group ordered own hand, allies, enemies. An All root becomes separate
    // rows, an Any gets a sub-heading and indented rows, deeper trees one "..." row; leaves that differ only
    // in hand merge into one row. A goal that waits for buildings or units to be destroyed shows how many are
    // left; sim keeps no start count, so there is no "N of M".
    [[nodiscard]] std::vector<GoalRow> describeGoals(const sim::World& world, std::uint8_t hand,
                                                     const data::LocalizedTexts& texts);

}
