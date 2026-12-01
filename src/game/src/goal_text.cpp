#include <kr/game/game_speed.hpp>
#include <kr/game/goal_text.hpp>
#include <kr/game/group_panel.hpp>
#include <kr/game/hand_name.hpp>

#include <bit>
#include <cstddef>
#include <span>

namespace kr::game {

    namespace {

        // Remake's Format with numbered slots: "%<i>:s" becomes args[i].
        std::string fillSlots(std::string pattern, const std::vector<std::string>& args) {
            for (std::size_t i = 0; i < args.size(); ++i) {
                const std::string slot = "%" + std::to_string(i) + ":s";
                for (std::size_t at = pattern.find(slot); at != std::string::npos; at = pattern.find(slot)) {
                    pattern.replace(at, slot.size(), args[i]);
                }
            }
            return pattern;
        }

        // The house names, or Troops for a set of several unit types, or the unit's name; and how many of
        // them the hand has now (finished houses plus living units, as the goal itself counts).
        std::string subjectOf(const sim::World& world, const sim::ConditionNode& node,
                              const data::LocalizedTexts& texts) {
            std::string houses;
            const auto& houseTypes = world.houseTypes().types;
            for (std::uint64_t bits = node.houses; bits != 0; bits &= bits - 1U) {
                const auto type = static_cast<std::size_t>(std::countr_zero(bits));
                houses +=
                    (houses.empty() ? "" : ", ") +
                    (type < houseTypes.size() ? texts.text(houseTypes[type].scriptId) : std::string("?"));
            }
            std::string subject = houses.empty() ? std::string() : texts.text(kGoalMainBuildingsText, houses);
            if (node.units != 0) {
                const auto& unitTypes = world.unitDefinitions().types.types;
                const auto first = static_cast<std::size_t>(std::countr_zero(node.units));
                const std::string units = std::popcount(node.units) > 1 || first >= unitTypes.size()
                                              ? texts.text(kGoalTroopsText)
                                              : texts.text(kUnitNameFirstText + unitTypes[first].datRecord);
                subject += (subject.empty() ? "" : ", ") + units;
            }
            return subject;
        }

        std::uint32_t countOf(const sim::HandStats& stats, const sim::ConditionNode& node) {
            std::uint32_t total = 0;
            for (std::uint64_t bits = node.houses; bits != 0; bits &= bits - 1U) {
                const auto type = static_cast<std::size_t>(std::countr_zero(bits));
                total += type < stats.houses.size() ? stats.houses[type].quantity : 0;
            }
            for (std::uint64_t bits = node.units; bits != 0; bits &= bits - 1U) {
                const auto type = static_cast<std::size_t>(std::countr_zero(bits));
                total += type < stats.units.size() ? stats.units[type].quantity : 0;
            }
            return total;
        }

    }

    std::vector<std::string> describeGoals(const sim::World& world, std::uint8_t hand,
                                           const data::LocalizedTexts& texts) {
        std::vector<std::string> lines;
        if (const sim::HandOutcome outcome = world.handOutcome(hand); outcome != sim::HandOutcome::Playing) {
            lines.push_back(
                texts.text(outcome == sim::HandOutcome::Won ? kGoalVictoryText : kGoalDefeatText));
        }
        for (const sim::Goal& goal : world.goals(hand)) {
            if (goal.nodes.empty() || goal.nodes.size() > 1) {
                lines.emplace_back("...");
                continue;
            }
            const sim::ConditionNode& node = goal.nodes.front();
            const std::string owner = handOwnerName(hand, hand, texts);
            const std::string kind =
                texts.text(goal.kind == sim::GoalKind::Victory ? kGoalWinText : kGoalSurviveText);
            if (node.kind == sim::ConditionKind::Count) {
                const bool destroy = node.op == sim::CompareOp::Equal && node.value == 0;
                std::string line = fillSlots(texts.text(kGoalSentenceText),
                                             {owner, kind, handOwnerName(node.hand, hand, texts),
                                              subjectOf(world, node, texts),
                                              texts.text(destroy ? kGoalDestroyedText : kGoalSavedText)});
                if (destroy) {
                    line += " (" + std::to_string(countOf(world.handStats(node.hand), node)) + " left)";
                }
                lines.push_back(std::move(line));
            } else if (node.kind == sim::ConditionKind::Time) {
                lines.push_back(kind + ": " + texts.text(kGoalTimeText) + " " + formatGameTime(node.value));
            } else {
                lines.push_back(
                    kind + ": " + handOwnerName(node.hand, hand, texts) + " " +
                    texts.text(node.outcome == sim::HandOutcome::Won ? kGoalVictoryText : kGoalDefeatText));
            }
        }
        return lines;
    }

}
