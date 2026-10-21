#include <kr/sim/formation_assignment.hpp>

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdlib>
#include <limits>

namespace kr::sim {

    namespace {

        constexpr std::int64_t kInfinity = std::numeric_limits<std::int64_t>::max();

        std::size_t index(std::int32_t value) {
            return static_cast<std::size_t>(value);
        }

        // One TSimpleSolver.DoSwaps pass: each row, from the last, takes the column with the cheapest swapped
        // pair among the swaps that strictly beat the current pair. Columns run downwards and an equal swap
        // cost replaces the pick, so the lowest such column wins a tie. Returns whether anything changed.
        bool greedySwapPass(const AssignmentCosts& costs, std::vector<std::int32_t>& solution,
                            std::vector<std::int32_t>& claimedBy) {
            bool swapped = false;
            for (std::int32_t row = costs.size - 1; row >= 0; --row) {
                std::int64_t best = kInfinity;
                std::int32_t target = -1;
                for (std::int32_t column = costs.size - 1; column >= 0; --column) {
                    const std::int32_t other = claimedBy[index(column)];
                    if (other == row) {
                        continue;
                    }
                    const std::int64_t costSwap =
                        costs.at(row, column) + costs.at(other, solution[index(row)]);
                    if (costSwap > best) {
                        continue;
                    }
                    const std::int64_t costCurrent =
                        costs.at(row, solution[index(row)]) + costs.at(other, column);
                    if (costSwap < costCurrent) {
                        target = column;
                        best = costSwap;
                    }
                }
                if (target != -1) {
                    const std::int32_t other = claimedBy[index(target)];
                    const std::int32_t ownColumn = solution[index(row)];
                    solution[index(other)] = ownColumn;
                    claimedBy[index(ownColumn)] = other;
                    solution[index(row)] = target;
                    claimedBy[index(target)] = row;
                    swapped = true;
                }
            }
            return swapped;
        }

    }

    std::int64_t assignmentCost(TilePos from, TilePos to) noexcept {
        const std::int64_t dx = std::abs(static_cast<std::int64_t>(from.x) - to.x);
        const std::int64_t dy = std::abs(static_cast<std::int64_t>(from.y) - to.y);
        const std::int64_t d100 = 100 * std::max(dx, dy) + 41 * std::min(dx, dy);
        return (d100 * d100 + 50) / 100;
    }

    // Hungarian algorithm with row and column potentials, O(n^3): it gives the exact minimum, is short, and
    // runs on integers only, so it stays deterministic. The identity preference rides on the costs: each
    // cost becomes cost * (n + 1) + [row != column]; the extra terms sum to at most n, so they only split
    // assignments of equal original sum.
    std::vector<std::int32_t> solveAssignmentExact(const AssignmentCosts& costs) {
        const std::int32_t n = costs.size;
        assert(costs.cells.size() == index(n) * index(n));
        const auto scaled = [&](std::int32_t row, std::int32_t column) {
            return costs.at(row, column) * (n + 1) + (row == column ? 0 : 1);
        };

        // 1-based rows and columns; column 0 is the virtual start of each augmenting path.
        std::vector<std::int64_t> rowPotential(index(n) + 1, 0);
        std::vector<std::int64_t> columnPotential(index(n) + 1, 0);
        std::vector<std::int32_t> rowOfColumn(index(n) + 1, 0);
        std::vector<std::int32_t> previous(index(n) + 1, 0);
        for (std::int32_t row = 1; row <= n; ++row) {
            rowOfColumn[0] = row;
            std::int32_t column = 0;
            std::vector<std::int64_t> slack(index(n) + 1, kInfinity);
            std::vector<bool> used(index(n) + 1, false);
            do {
                used[index(column)] = true;
                const std::int32_t pathRow = rowOfColumn[index(column)];
                std::int64_t delta = kInfinity;
                std::int32_t nextColumn = 0;
                for (std::int32_t j = 1; j <= n; ++j) {
                    if (used[index(j)]) {
                        continue;
                    }
                    const std::int64_t reduced =
                        scaled(pathRow - 1, j - 1) - rowPotential[index(pathRow)] - columnPotential[index(j)];
                    if (reduced < slack[index(j)]) {
                        slack[index(j)] = reduced;
                        previous[index(j)] = column;
                    }
                    if (slack[index(j)] < delta) {
                        delta = slack[index(j)];
                        nextColumn = j;
                    }
                }
                for (std::int32_t j = 0; j <= n; ++j) {
                    if (used[index(j)]) {
                        rowPotential[index(rowOfColumn[index(j)])] += delta;
                        columnPotential[index(j)] -= delta;
                    } else {
                        slack[index(j)] -= delta;
                    }
                }
                column = nextColumn;
            } while (rowOfColumn[index(column)] != 0);
            do {
                const std::int32_t back = previous[index(column)];
                rowOfColumn[index(column)] = rowOfColumn[index(back)];
                column = back;
            } while (column != 0);
        }

        std::vector<std::int32_t> solution(index(n), 0);
        for (std::int32_t column = 1; column <= n; ++column) {
            solution[index(rowOfColumn[index(column)] - 1)] = column - 1;
        }
        return solution;
    }

    std::vector<std::int32_t> solveAssignmentGreedy(const AssignmentCosts& costs, std::int32_t swapPasses) {
        const std::int32_t n = costs.size;
        assert(costs.cells.size() == index(n) * index(n));
        std::vector<std::int32_t> solution(index(n), 0);
        std::vector<std::int32_t> claimedBy(index(n), -1);

        // Strict < over descending columns: of equally cheap free columns the highest one wins.
        for (std::int32_t row = n - 1; row >= 0; --row) {
            std::int64_t best = kInfinity;
            for (std::int32_t column = n - 1; column >= 0; --column) {
                if (claimedBy[index(column)] == -1 && costs.at(row, column) < best) {
                    solution[index(row)] = column;
                    best = costs.at(row, column);
                }
            }
            claimedBy[index(solution[index(row)])] = row;
        }

        for (std::int32_t pass = 0; pass < swapPasses; ++pass) {
            if (!greedySwapPass(costs, solution, claimedBy)) {
                break;
            }
        }

        // The original keeps everyone on their own index when that is no worse: a group moved by one tile
        // then rearranges neatly.
        std::int64_t costCurrent = 0;
        std::int64_t costIdentity = 0;
        for (std::int32_t row = 0; row < n; ++row) {
            costCurrent += costs.at(row, solution[index(row)]);
            costIdentity += costs.at(row, row);
        }
        if (costIdentity <= costCurrent) {
            for (std::int32_t row = 0; row < n; ++row) {
                solution[index(row)] = row;
            }
        }
        return solution;
    }

    std::vector<std::int32_t> assignMembersToSlots(std::span<const TilePos> members,
                                                   std::span<const TilePos> slots, std::int32_t exactLimit,
                                                   std::int32_t swapPasses) {
        assert(members.size() == slots.size());
        const auto count = static_cast<std::int32_t>(members.size());
        std::vector<std::int32_t> result(members.size(), 0);
        if (count <= 1) {
            return result;
        }

        // The leader is left out of the matrix: row and column k stand for slot and member k + 1.
        AssignmentCosts costs{count - 1, {}};
        costs.cells.reserve(index(costs.size) * index(costs.size));
        for (std::int32_t slot = 1; slot < count; ++slot) {
            for (std::int32_t member = 1; member < count; ++member) {
                costs.cells.push_back(assignmentCost(slots[index(slot)], members[index(member)]));
            }
        }

        const std::vector<std::int32_t> solution =
            costs.size <= exactLimit ? solveAssignmentExact(costs) : solveAssignmentGreedy(costs, swapPasses);
        for (std::int32_t row = 0; row < costs.size; ++row) {
            result[index(row) + 1] = solution[index(row)] + 1;
        }
        return result;
    }

}
