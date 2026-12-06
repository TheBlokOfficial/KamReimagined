#include <kr/sim/formation_assignment.hpp>
#include <kr/sim/placement.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <numeric>
#include <vector>

using kr::sim::assignMembersToSlots;
using kr::sim::assignmentCost;
using kr::sim::AssignmentCosts;
using kr::sim::Direction;
using kr::sim::groupOffset;
using kr::sim::solveAssignmentExact;
using kr::sim::solveAssignmentGreedy;
using kr::sim::TilePos;

namespace {

    // The original's exact-solver limit and swap passes (HUNGARIAN_MAX, SWAP_COUNT_DEFAULT,
    // unit-group-orders.md Q1); the game reads both from movement.json.
    constexpr std::int32_t kExactLimit = 25;
    constexpr std::int32_t kSwapPasses = 4;

    std::int64_t totalCost(const AssignmentCosts& costs, const std::vector<std::int32_t>& solution) {
        std::int64_t sum = 0;
        for (std::int32_t row = 0; row < costs.size; ++row) {
            sum += costs.at(row, solution[static_cast<std::size_t>(row)]);
        }
        return sum;
    }

    std::int32_t onOwnIndex(const std::vector<std::int32_t>& solution) {
        std::int32_t count = 0;
        for (std::size_t row = 0; row < solution.size(); ++row) {
            count += solution[row] == static_cast<std::int32_t>(row) ? 1 : 0;
        }
        return count;
    }

    std::vector<std::int32_t> identity(std::size_t size) {
        std::vector<std::int32_t> result(size);
        std::iota(result.begin(), result.end(), 0);
        return result;
    }

    std::vector<TilePos> formation(TilePos origin, Direction dir, std::int32_t count, std::int32_t perRow) {
        std::vector<TilePos> tiles;
        for (std::int32_t i = 0; i < count; ++i) {
            const TilePos offset = groupOffset(dir, i, perRow);
            tiles.push_back({origin.x + offset.x, origin.y + offset.y});
        }
        return tiles;
    }

    // T12 fixed input: the leader at (20, 20), slots in 5 rows of 6 behind him, members scattered.
    std::vector<TilePos> thirtySlots() {
        std::vector<TilePos> slots{{20, 20}};
        for (std::int32_t k = 0; k < 30; ++k) {
            slots.push_back({17 + k % 6, 21 + k / 6});
        }
        return slots;
    }

    const std::vector<TilePos> kThirtyMembers{
        {20, 20}, {22, 27}, {23, 24}, {22, 16}, {16, 18}, {25, 15}, {28, 26}, {14, 26},
        {12, 19}, {16, 15}, {20, 20}, {18, 28}, {21, 29}, {15, 26}, {27, 25}, {11, 12},
        {30, 26}, {23, 21}, {19, 26}, {27, 17}, {14, 26}, {28, 18}, {10, 15}, {18, 14},
        {19, 25}, {23, 30}, {19, 27}, {12, 13}, {14, 28}, {26, 32}, {23, 17}};

    AssignmentCosts slotMemberCosts(const std::vector<TilePos>& members, const std::vector<TilePos>& slots) {
        AssignmentCosts costs{static_cast<std::int32_t>(members.size()) - 1, {}};
        for (std::size_t slot = 1; slot < slots.size(); ++slot) {
            for (std::size_t member = 1; member < members.size(); ++member) {
                costs.cells.push_back(assignmentCost(slots[slot], members[member]));
            }
        }
        return costs;
    }

}

TEST_CASE("T12: assignment cost equals Round(Sqr(10 * octile))", "[sim][formation]") {
    // Expected values worked out from KaM Remake's formula in decimal: (1,1) -> 14.1^2 = 198.81 -> 199.
    struct Case {
        TilePos delta;
        std::int64_t cost;
    };
    const std::array cases{Case{{0, 0}, 0},           Case{{1, 0}, 100},    Case{{1, 1}, 199},
                           Case{{2, 1}, 581},         Case{{3, 2}, 1459},   Case{{5, 0}, 2500},
                           Case{{4, 4}, 3181},        Case{{10, 7}, 16564}, Case{{0, 13}, 16900},
                           Case{{255, 255}, 12927620}};
    for (const Case& c : cases) {
        const TilePos from{40, 50};
        const std::array signs{TilePos{1, 1}, TilePos{-1, 1}, TilePos{1, -1}, TilePos{-1, -1}};
        for (const TilePos sign : signs) {
            const TilePos to{from.x + sign.x * c.delta.x, from.y + sign.y * c.delta.y};
            CHECK(assignmentCost(from, to) == c.cost);
            CHECK(assignmentCost(to, from) == c.cost);
            const TilePos swapped{from.x + sign.x * c.delta.y, from.y + sign.y * c.delta.x};
            CHECK(assignmentCost(from, swapped) == c.cost);
        }
    }
}

TEST_CASE("T12: a group moved by one tile keeps every member on its index", "[sim][formation]") {
    // 10 members go through the exact solver, 31 through the greedy one.
    for (const std::int32_t count : {2, 10, 26, 27, 31}) {
        for (const TilePos step : {TilePos{1, 0}, TilePos{0, 1}, TilePos{-1, 0}, TilePos{1, -1}}) {
            const std::vector<TilePos> members = formation({30, 30}, Direction::S, count, 5);
            const std::vector<TilePos> slots = formation({30 + step.x, 30 + step.y}, Direction::S, count, 5);
            CHECK(assignMembersToSlots(members, slots, kExactLimit, kSwapPasses) ==
                  identity(static_cast<std::size_t>(count)));
        }
    }
}

TEST_CASE("The leader keeps slot 0 even when another member is nearer to it", "[sim][formation]") {
    const std::vector<TilePos> members{{0, 0}, {10, 10}, {5, 5}};
    const std::vector<TilePos> slots{{10, 10}, {0, 0}, {5, 6}};
    const std::vector<std::int32_t> expected{0, 2, 1};
    CHECK(assignMembersToSlots(members, slots, kExactLimit, kSwapPasses) == expected);
    CHECK(assignMembersToSlots(std::vector<TilePos>{{3, 3}}, std::vector<TilePos>{{9, 9}}, kExactLimit,
                               kSwapPasses) == std::vector<std::int32_t>{0});
    CHECK(assignMembersToSlots({}, {}, kExactLimit, kSwapPasses).empty());
}

TEST_CASE("The exact solver finds the minimum sum and prefers own indices on a tie", "[sim][formation]") {
    std::uint32_t seed = 12345;
    const auto next = [&seed] {
        seed = seed * 1103515245u + 12345u;
        return static_cast<std::int64_t>((seed >> 16) % 6);
    };
    for (std::int32_t n = 1; n <= 6; ++n) {
        for (std::int32_t round = 0; round < 40; ++round) {
            AssignmentCosts costs{n, {}};
            for (std::int32_t i = 0; i < n * n; ++i) {
                costs.cells.push_back(next());
            }
            // Brute force: the minimum sum, then the most rows on their own column among the minima.
            std::vector<std::int32_t> perm = identity(static_cast<std::size_t>(n));
            std::int64_t bestSum = totalCost(costs, perm);
            std::int32_t bestOwn = onOwnIndex(perm);
            while (std::next_permutation(perm.begin(), perm.end())) {
                const std::int64_t sum = totalCost(costs, perm);
                if (sum < bestSum || (sum == bestSum && onOwnIndex(perm) > bestOwn)) {
                    bestSum = sum;
                    bestOwn = onOwnIndex(perm);
                }
            }
            const std::vector<std::int32_t> solution = solveAssignmentExact(costs);
            std::vector<std::int32_t> sorted = solution;
            std::ranges::sort(sorted);
            REQUIRE(sorted == identity(static_cast<std::size_t>(n)));
            CHECK(totalCost(costs, solution) == bestSum);
            CHECK(onOwnIndex(solution) == bestOwn);
        }
    }
    CHECK(solveAssignmentExact(AssignmentCosts{4, std::vector<std::int64_t>(16, 7)}) == identity(4));
}

TEST_CASE("The greedy solver follows KaM Remake's TSimpleSolver step by step", "[sim][formation]") {
    SECTION("an equally cheap free column goes to the highest index") {
        const AssignmentCosts costs{3, {1, 9, 9, 9, 9, 1, 5, 5, 9}};
        CHECK(solveAssignmentGreedy(costs, kSwapPasses) == std::vector<std::int32_t>{0, 2, 1});
    }
    SECTION("a pair swap repairs a greedy claim") {
        // Row 2 claims column 0, row 1 column 1, row 0 is left with 100; one swap of rows 1 and 0 gives 4.
        const AssignmentCosts costs{3, {50, 1, 100, 50, 2, 3, 0, 50, 60}};
        CHECK(solveAssignmentGreedy(costs, kSwapPasses) == std::vector<std::int32_t>{1, 2, 0});
        // Without swap passes the greedy claims stand: 102 still beats the identity's 112.
        CHECK(solveAssignmentGreedy(costs, 0) == std::vector<std::int32_t>{2, 1, 0});
    }
    SECTION("the identity wins when it costs no more") {
        // The greedy claims cost 38; the identity costs 38 here and 39 once row 0 loses its discount.
        const AssignmentCosts tie{3, {16, 18, 18, 18, 19, 18, 2, 18, 3}};
        CHECK(solveAssignmentGreedy(tie, kSwapPasses) == std::vector<std::int32_t>{0, 1, 2});
        const AssignmentCosts dearer{3, {17, 18, 18, 18, 19, 18, 2, 18, 3}};
        CHECK(solveAssignmentGreedy(dearer, kSwapPasses) == std::vector<std::int32_t>{1, 2, 0});
    }
}

TEST_CASE("T12: greedy assignment of 30 members on a fixed input", "[sim][formation]") {
    // Golden from a line-by-line transliteration of TSimpleSolver and the huIndividual cost
    // (KM_Hungarian.pas) run on the same input; it uses all 4 swap passes.
    const std::vector<std::int32_t> expected{0, 22, 15, 27, 3,  5,  21, 8,  23, 9,  10, 30, 19, 7,  4, 24,
                                             2, 17, 6,  20, 13, 26, 18, 14, 16, 28, 11, 12, 1,  25, 29};
    const std::vector<TilePos> slots = thirtySlots();
    CHECK(assignMembersToSlots(kThirtyMembers, slots, kExactLimit, kSwapPasses) == expected);

    const AssignmentCosts costs = slotMemberCosts(kThirtyMembers, slots);
    const std::vector<std::int32_t> greedy = solveAssignmentGreedy(costs, kSwapPasses);
    CHECK(totalCost(costs, greedy) == 120824);
    CHECK(totalCost(costs, identity(30)) == 216035);

    // Raising the limit to 30 switches the same group to the exact solver, which does strictly better.
    const std::vector<std::int32_t> exact = assignMembersToSlots(kThirtyMembers, slots, 30, kSwapPasses);
    std::vector<std::int32_t> exactRows;
    for (std::size_t slot = 1; slot < exact.size(); ++slot) {
        exactRows.push_back(exact[slot] - 1);
    }
    CHECK(exact.front() == 0);
    CHECK(totalCost(costs, exactRows) < totalCost(costs, greedy));
}
