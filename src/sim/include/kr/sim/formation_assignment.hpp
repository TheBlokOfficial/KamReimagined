#pragma once

#include <kr/sim/direction.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

// Which member of a group walks to which formation slot (ADR-0009 point 6). Pure functions over tiles, so the
// group order, the formation change and the reorder after a death all share one rule and test it in
// isolation.
namespace kr::sim {

    // Largest number of non-leader members solved exactly (KaM Remake's HUNGARIAN_MAX). The caller passes the
    // value from the movement data; this is the original's number.
    inline constexpr std::int32_t kExactAssignmentLimit = 25;

    // KaM Remake's per-pair cost Round(Sqr(10 * GetLengthDiag)), GetLengthDiag = max(|dx|,|dy|) + 0.41 *
    // min(|dx|,|dy|), in integers: with d100 = 100 * max + 41 * min the cost is d100^2 / 100 rounded. d100^2
    // mod 100 is never 50, so rounding half up equals the original's banker's rounding.
    [[nodiscard]] std::int64_t assignmentCost(TilePos from, TilePos to) noexcept;

    // Square cost matrix, row-major: row = slot, column = member.
    struct AssignmentCosts {
        std::int32_t size = 0;
        std::vector<std::int64_t> cells;

        [[nodiscard]] std::int64_t at(std::int32_t row, std::int32_t column) const {
            return cells[static_cast<std::size_t>(row) * static_cast<std::size_t>(size) +
                         static_cast<std::size_t>(column)];
        }
    };

    // Minimum-sum assignment, result[row] = column. Among assignments of equal sum it picks one with the most
    // rows on their own column. Precondition: cells.size() == size^2, costs >= 0 and cost * (size + 1) fits
    // in int64.
    [[nodiscard]] std::vector<std::int32_t> solveAssignmentExact(const AssignmentCosts& costs);

    // KaM Remake's TSimpleSolver for large groups, kept bit for bit because its choices are visible: rows
    // claim their cheapest free column from the last row down, up to 4 passes of pair swaps follow, and the
    // identity wins if it costs no more. result[row] = column. Precondition: cells.size() == size^2.
    [[nodiscard]] std::vector<std::int32_t> solveAssignmentGreedy(const AssignmentCosts& costs);

    // Member standing on each slot after a reorder: result[slot] = index into `members`. Index 0 of both is
    // the leader, who holds the flag and is never moved off slot 0. Up to `exactLimit` other members are
    // solved exactly, larger groups greedily. Precondition: members.size() == slots.size().
    [[nodiscard]] std::vector<std::int32_t> assignMembersToSlots(std::span<const TilePos> members,
                                                                 std::span<const TilePos> slots,
                                                                 std::int32_t exactLimit);

}
