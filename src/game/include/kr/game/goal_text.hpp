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

    // One line per goal of `hand`, led by Victory or Defeat once the hand is decided. A goal that waits for
    // buildings or units to be destroyed ends with how many are left; sim keeps no start count, so there is
    // no "N of M". Trees with All / Any show a "..." line.
    [[nodiscard]] std::vector<std::string> describeGoals(const sim::World& world, std::uint8_t hand,
                                                         const data::LocalizedTexts& texts);

}
