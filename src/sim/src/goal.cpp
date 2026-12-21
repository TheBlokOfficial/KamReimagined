#include <kr/sim/goal.hpp>
#include <kr/sim/house.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

namespace kr::sim {

    namespace {

        std::uint64_t typeBits(std::size_t count) noexcept {
            return count >= kMaxGoalTypes ? ~std::uint64_t{0} : (std::uint64_t{1} << count) - 1U;
        }

        bool compare(CompareOp op, std::uint32_t left, std::uint32_t right) noexcept {
            switch (op) {
            case CompareOp::Equal:
                return left == right;
            case CompareOp::AtLeast:
                return left >= right;
            case CompareOp::AtMost:
                return left <= right;
            }
            return false;
        }

        // Whether a Count or Outcome node of the tree is on one of the hands set in `hands`.
        bool namesHand(std::span<const ConditionNode> nodes, std::uint32_t hands) noexcept {
            return std::ranges::any_of(nodes, [hands](const ConditionNode& node) {
                return (node.kind == ConditionKind::Count || node.kind == ConditionKind::Outcome) &&
                       ((hands >> node.hand) & 1U) != 0;
            });
        }

    }

    bool isValidCondition(std::span<const ConditionNode> nodes, std::size_t houseTypeCount,
                          std::size_t unitTypeCount) noexcept {
        const std::size_t count = nodes.size();
        if (count == 0 || count > kMaxGoalNodes || nodes[0].size != count) {
            return false;
        }
        const std::uint64_t houseMask = typeBits(houseTypeCount);
        const std::uint64_t unitMask = typeBits(unitTypeCount);
        for (std::size_t i = 0; i < count; ++i) {
            const ConditionNode& node = nodes[i];
            if (node.kind > ConditionKind::Any || node.op > CompareOp::AtMost || node.hand >= kMaxPlayers ||
                (node.outcome != HandOutcome::Won && node.outcome != HandOutcome::Lost) ||
                (node.houses & ~houseMask) != 0 || (node.units & ~unitMask) != 0 || node.size == 0 ||
                i + node.size > count) {
                return false;
            }
            if (node.kind != ConditionKind::All && node.kind != ConditionKind::Any) {
                if (node.size != 1) {
                    return false;
                }
                continue;
            }
            // The children must tile the subtree exactly, so no subtree reaches past its parent's.
            const std::size_t end = i + node.size;
            for (std::size_t child = i + 1; child < end;) {
                const std::size_t step = nodes[child].size;
                if (step == 0 || child + step > end) {
                    return false;
                }
                child += step;
            }
        }
        return true;
    }

    bool isValidGoal(const Goal& goal, std::size_t houseTypeCount, std::size_t unitTypeCount) noexcept {
        return goal.kind <= GoalKind::Survive && isValidCondition(goal.nodes, houseTypeCount, unitTypeCount);
    }

    bool World::setGoals(std::uint8_t hand, std::vector<Goal> goals) {
        if (hand >= kMaxPlayers || goals.size() > kMaxGoalsPerHand) {
            return false;
        }
        for (const Goal& goal : goals) {
            if (!isValidGoal(goal, m_houseTypes.types.size(), m_unitDefinitions.types.types.size())) {
                return false;
            }
        }
        m_goals[hand] = std::move(goals);
        return true;
    }

    std::span<const Goal> World::goals(std::uint8_t hand) const noexcept {
        if (hand >= kMaxPlayers) {
            return {};
        }
        return m_goals[hand];
    }

    HandOutcome World::handOutcome(std::uint8_t hand) const noexcept {
        return hand < kMaxPlayers ? m_outcomes[hand] : HandOutcome::Playing;
    }

    bool World::conditionHolds(std::span<const ConditionNode> nodes, std::size_t index) const noexcept {
        const ConditionNode& node = nodes[index];
        switch (node.kind) {
        case ConditionKind::Count: {
            const HandStats& stats = m_handStats[node.hand];
            std::uint32_t total = 0;
            for (std::uint64_t bits = node.houses; bits != 0; bits &= bits - 1U) {
                total += stats.houses[static_cast<std::size_t>(std::countr_zero(bits))].quantity;
            }
            for (std::uint64_t bits = node.units; bits != 0; bits &= bits - 1U) {
                total += stats.units[static_cast<std::size_t>(std::countr_zero(bits))].quantity;
            }
            return compare(node.op, total, node.value);
        }
        case ConditionKind::Outcome:
            return m_outcomes[node.hand] == node.outcome;
        case ConditionKind::Time:
            return compare(node.op, m_tick, node.value);
        case ConditionKind::All:
        case ConditionKind::Any: {
            const bool any = node.kind == ConditionKind::Any;
            for (std::size_t child = index + 1; child < index + node.size; child += nodes[child].size) {
                if (conditionHolds(nodes, child) == any) {
                    return any;
                }
            }
            return !any;
        }
        }
        return false;
    }

    // Defeat first, then victory only with at least one victory goal, all holding. Every hand is judged
    // against the outcomes before this step and the results applied after, so an Outcome node does not
    // depend on hand order. A goal on an absent hand holds, so a player whose only opponents are absent wins
    // at once, as in the original, rather than being stuck in a match nobody can end.
    void World::updateGoals() {
        std::array<HandOutcome, kMaxPlayers> decided = m_outcomes;
        for (std::size_t hand = 0; hand < kMaxPlayers; ++hand) {
            if (m_outcomes[hand] != HandOutcome::Playing || m_goals[hand].empty()) {
                continue;
            }
            const std::uint32_t absentOthers = m_absentHands & ~(1U << hand);
            bool victoryGoal = false;
            bool allVictories = true;
            for (const Goal& goal : m_goals[hand]) {
                const bool holds = namesHand(goal.nodes, absentOthers) || conditionHolds(goal.nodes, 0);
                if (goal.kind == GoalKind::Survive && !holds) {
                    decided[hand] = HandOutcome::Lost;
                    break;
                }
                if (goal.kind == GoalKind::Victory) {
                    victoryGoal = true;
                    allVictories = allVictories && holds;
                }
            }
            if (decided[hand] == HandOutcome::Playing && victoryGoal && allVictories) {
                decided[hand] = HandOutcome::Won;
            }
        }
        for (std::size_t hand = 0; hand < kMaxPlayers; ++hand) {
            if (decided[hand] == m_outcomes[hand]) {
                continue;
            }
            m_outcomes[hand] = decided[hand];
            const auto owner = static_cast<std::uint8_t>(hand);
            if (decided[hand] == HandOutcome::Won) {
                m_events.emplace_back(HandWon{owner});
            } else {
                m_events.emplace_back(HandLost{owner});
            }
        }
    }

    void World::apply(const HandLeft& command, TerrainDirty& /*dirty*/) {
        if (command.target < kMaxPlayers) {
            m_events.emplace_back(HandDropped{.hand = command.target});
        }
    }

    // Applied with the tick's commands, before updateGoals, so the other hands' goals on the hand hold in
    // this same tick. Only a human hand can lack its player; an AI hand always has its controller.
    void World::apply(const HandAbsent& command, TerrainDirty& /*dirty*/) {
        if (command.target < kMaxPlayers && m_handControllers[command.target] == HandController::Human) {
            m_absentHands |= 1U << command.target;
        }
    }

    bool World::handAbsent(std::uint8_t hand) const noexcept {
        return hand < kMaxPlayers && ((m_absentHands >> hand) & 1U) != 0;
    }

    // Applied with the tick's commands, before updateGoals, so the other hands' Outcome nodes on the hand
    // hold in this same tick; updateGoals then skips it, as it skips every decided hand. That skip also
    // means updateGoals never sees the change, so the event is emitted here.
    void World::apply(std::uint8_t hand, const Surrender& /*command*/) {
        if (hand < kMaxPlayers && m_outcomes[hand] == HandOutcome::Playing) {
            m_outcomes[hand] = HandOutcome::Lost;
            m_events.emplace_back(HandLost{hand});
        }
    }

    // g6-map.md R1, R2: Remake samples on tick 1 and every period-th tick. Citizens leave out the barracks'
    // residents (recruits), whose count swings with peacetime; houses are the finished ones.
    void World::sampleCharts() {
        if (m_chartPeriod == 0 || (m_tick % m_chartPeriod != 0 && m_tick != 1) ||
            m_chartSampleCount >= kMaxChartSamples) {
            return;
        }
        const auto& unitTypes = m_unitDefinitions.types.types;
        for (std::size_t hand = 0; hand < kMaxPlayers; ++hand) {
            const HandStats& stats = m_handStats[hand];
            HandChart& chart = m_charts[hand];
            // The hands charted are those with anything at the first sample, as the goals' placed hands.
            const bool charted =
                m_chartSampleCount == 0 ? hasHousesOrUnits(stats) : chart.size() == m_chartSampleCount;
            if (!charted) {
                continue;
            }
            std::uint32_t army = 0;
            std::uint32_t citizens = 0;
            for (std::size_t type = 0; type < stats.units.size() && type < unitTypes.size(); ++type) {
                const std::uint32_t quantity = stats.units[type].quantity;
                if (unitTypes[type].kind == data::UnitKind::Warrior) {
                    army += quantity;
                } else if (unitTypes[type].kind == data::UnitKind::Citizen &&
                           std::ranges::none_of(m_houseEconomy, [type](const data::HouseEconomy& economy) {
                               return economy.resident == static_cast<std::uint8_t>(type);
                           })) {
                    citizens += quantity;
                }
            }
            std::uint32_t houses = 0;
            for (const HouseStats& house : stats.houses) {
                houses += house.quantity;
            }
            chart.army.push_back(army);
            chart.citizens.push_back(citizens);
            chart.houses.push_back(houses);
            chart.wares.insert(chart.wares.end(), stats.waresProduced.begin(), stats.waresProduced.end());
        }
        ++m_chartSampleCount;
    }

}
