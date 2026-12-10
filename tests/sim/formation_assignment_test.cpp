#include <kr/sim/formation_assignment.hpp>
#include <kr/sim/placement.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <numeric>
#include <utility>
#include <vector>

using kr::sim::assignMembersToSlots;
using kr::sim::Direction;
using kr::sim::groupOffset;
using kr::sim::TilePos;

namespace {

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

    // Scattered members, two pairs of them on one tile, and a leader on the order tile.
    const std::vector<TilePos> kThirtyMembers{
        {20, 20}, {22, 27}, {23, 24}, {22, 16}, {16, 18}, {25, 15}, {28, 26}, {14, 26},
        {12, 19}, {16, 15}, {20, 20}, {18, 28}, {21, 29}, {15, 26}, {27, 25}, {11, 12},
        {30, 26}, {23, 21}, {19, 26}, {27, 17}, {14, 26}, {28, 18}, {10, 15}, {18, 14},
        {19, 25}, {23, 30}, {19, 27}, {12, 13}, {14, 28}, {26, 32}, {23, 17}};

    // For each slot, the tile of the member the claim puts there.
    std::vector<TilePos> claimedTiles(const std::vector<TilePos>& members, const std::vector<TilePos>& slots,
                                      Direction facing) {
        const std::vector<std::int32_t> assigned =
            assignMembersToSlots(members, slots, slots.front(), facing, false);
        std::vector<TilePos> tiles;
        for (const std::int32_t member : assigned) {
            tiles.push_back(members[static_cast<std::size_t>(member)]);
        }
        return tiles;
    }

}

TEST_CASE("A translated group of full rows keeps every member on its own slot", "[sim][formation]") {
    // Full rows only: with a partial last row some steps (one tile back, facing E, 14 members in rows of 5)
    // make the approach square to the facing, and the lateral tie order then shifts each file by one slot.
    const std::vector<TilePos> steps{{1, 0},   {1, 1},  {0, 1},  {-1, 1}, {-1, 0},
                                     {-1, -1}, {0, -1}, {1, -1}, {3, -2}, {-5, 4}};
    for (const std::int32_t width : {1, 5, 9}) {
        for (const Direction facing : {Direction::E, Direction::NE}) {
            for (const std::int32_t count : {width, 2 * width, 3 * width}) {
                for (const TilePos step : steps) {
                    const std::vector<TilePos> members = formation({40, 40}, facing, count, width);
                    const std::vector<TilePos> slots =
                        formation({40 + step.x, 40 + step.y}, facing, count, width);
                    CAPTURE(width, facing, count, step.x, step.y);
                    CHECK(assignMembersToSlots(members, slots, slots.front(), facing, false) ==
                          identity(static_cast<std::size_t>(count)));
                }
            }
        }
    }
}

TEST_CASE("The leader keeps slot 0 even when another member is nearer to it", "[sim][formation]") {
    const std::vector<TilePos> members{{0, 0}, {10, 10}, {5, 5}};
    const std::vector<TilePos> slots{{10, 10}, {0, 0}, {5, 6}};
    CHECK(assignMembersToSlots(members, slots, {10, 10}, Direction::N, false) ==
          std::vector<std::int32_t>{0, 2, 1});
    CHECK(assignMembersToSlots(std::vector<TilePos>{{3, 3}}, std::vector<TilePos>{{9, 9}}, {9, 9},
                               Direction::N, false) == std::vector<std::int32_t>{0});
    CHECK(assignMembersToSlots({}, {}, {}, Direction::N, false).empty());
}

TEST_CASE("Without an approach the claim follows the facing", "[sim][formation]") {
    // The members surround the order tile, so the approach sums to zero: facing E, the member furthest east
    // claims first and takes the slot furthest east. Facing N both members are equally deep and the one
    // with the smaller lateral key x * vy - y * vx, the eastern one, takes the northern slot.
    const std::vector<TilePos> members{{10, 10}, {11, 10}, {9, 10}};
    const std::vector<TilePos> slots{{10, 10}, {10, 9}, {12, 10}};
    CHECK(assignMembersToSlots(members, slots, {10, 10}, Direction::E, false) ==
          std::vector<std::int32_t>{0, 2, 1});
    CHECK(assignMembersToSlots(members, slots, {10, 10}, Direction::N, false) ==
          std::vector<std::int32_t>{0, 1, 2});
}

TEST_CASE("Slot tiles do not depend on the order of the members", "[sim][formation]") {
    const std::vector<TilePos> slots = formation({20, 20}, Direction::S, 31, 6);
    const std::vector<TilePos> expected = claimedTiles(kThirtyMembers, slots, Direction::S);
    std::vector<TilePos> reversed = kThirtyMembers;
    std::reverse(reversed.begin() + 1, reversed.end());
    CHECK(claimedTiles(reversed, slots, Direction::S) == expected);
    std::vector<TilePos> rotated = kThirtyMembers;
    std::rotate(rotated.begin() + 1, rotated.begin() + 12, rotated.end());
    CHECK(claimedTiles(rotated, slots, Direction::S) == expected);
}

TEST_CASE("After a death the claim follows the facing and a survivor fills the front hole",
          "[sim][formation]") {
    // Ten members on their slots facing S, five per row; the front member at index 3 dies. The order tile
    // is not consulted after a death, so a far one must not change the result.
    const TilePos origin{30, 30};
    std::vector<TilePos> members = formation(origin, Direction::S, 10, 5);
    members.erase(members.begin() + 3);
    const std::vector<TilePos> slots = formation(origin, Direction::S, 9, 5);
    const std::vector<std::int32_t> assigned =
        assignMembersToSlots(members, slots, origin, Direction::S, true);
    CHECK(assignMembersToSlots(members, slots, {0, 0}, Direction::S, true) == assigned);

    std::vector<std::int32_t> sorted = assigned;
    std::ranges::sort(sorted);
    REQUIRE(sorted == identity(members.size()));
    CHECK(assigned.front() == 0);
    for (std::size_t slot = 0; slot < slots.size(); ++slot) {
        const TilePos from = members[static_cast<std::size_t>(assigned[slot])];
        CAPTURE(slot);
        CHECK(std::max(std::abs(from.x - slots[slot].x), std::abs(from.y - slots[slot].y)) <= 2);
    }
    // The hole at the front (slot 3) goes to a member of the back row.
    CHECK(members[static_cast<std::size_t>(assigned[3])].y == origin.y - 1);
}
