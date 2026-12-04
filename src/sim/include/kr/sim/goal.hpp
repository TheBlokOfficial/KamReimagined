#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

// Mission goals (ADR-0025): conditions in the small condition language of mission-goals-end.md, kept per hand
// by World and judged every tick into the hand's outcome. sim knows no Remake condition numbers; content
// builds the trees.

namespace kr::sim {

    enum class HandOutcome : std::uint8_t { Playing, Won, Lost };

    // A victory goal must hold for the hand to win; a survive goal that fails loses.
    enum class GoalKind : std::uint8_t { Victory, Survive };

    enum class ConditionKind : std::uint8_t { Count, Outcome, Time, All, Any };
    enum class CompareOp : std::uint8_t { Equal, AtLeast, AtMost };

    // One node of a condition tree. Count: the completed houses of `hand` whose type has a bit in `houses`
    // plus its alive units whose type has a bit in `units`, compared by `op` with `value`. Outcome: whether
    // `hand`'s outcome is `outcome` (Won or Lost). Time: the tick count compared by `op` with `value`. All /
    // Any: whether all / any of its children hold (All of none holds, Any of none does not).
    struct ConditionNode {
        ConditionKind kind = ConditionKind::Count;
        CompareOp op = CompareOp::Equal;
        std::uint8_t hand = 0;
        HandOutcome outcome = HandOutcome::Lost;
        std::uint32_t value = 0;
        std::uint64_t houses = 0; // bit per house type id
        std::uint64_t units = 0;  // bit per unit type id
        // Nodes of the subtree this node roots, itself included: its children follow it in pre-order, each
        // child's subtree right after the previous one's.
        std::uint16_t size = 1;

        friend bool operator==(const ConditionNode&, const ConditionNode&) = default;
    };

    struct Goal {
        GoalKind kind = GoalKind::Victory;
        std::vector<ConditionNode> nodes; // pre-order; nodes[0] is the root

        friend bool operator==(const Goal&, const Goal&) = default;
    };

    // The masks name types by bit, so a goal can name only the first 64 house and unit types.
    inline constexpr std::size_t kMaxGoalTypes = 64;
    // Far above the goals and nodes of any mission; bound what a corrupt save can allocate.
    inline constexpr std::uint32_t kMaxGoalsPerHand = 255;
    inline constexpr std::uint32_t kMaxGoalNodes = 255;

    // Whether `nodes` is a well-formed tree World can judge: at least one and at most kMaxGoalNodes nodes,
    // known kinds and operators, a hand below kMaxPlayers, an Outcome of Won or Lost, type bits below the
    // given type counts only, leaves of size 1 and every subtree exactly covered by its children.
    [[nodiscard]] bool isValidCondition(std::span<const ConditionNode> nodes, std::size_t houseTypeCount,
                                        std::size_t unitTypeCount) noexcept;
    // A known kind and a tree isValidCondition takes.
    [[nodiscard]] bool isValidGoal(const Goal& goal, std::size_t houseTypeCount,
                                   std::size_t unitTypeCount) noexcept;

}
