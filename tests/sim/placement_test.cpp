#include <kr/sim/placement.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <numbers>
#include <optional>
#include <set>
#include <utility>
#include <vector>

using kr::sim::Direction;
using kr::sim::findPlace;
using kr::sim::groupOffset;
using kr::sim::kDirectionCount;
using kr::sim::kSpiralSize;
using kr::sim::positionFromIndex;
using kr::sim::positionInGroup;
using kr::sim::TilePos;

namespace {

    // KaM Remake's GetPositionInGroup2 in doubles: tests are not simulation state. std::nearbyint in the
    // default rounding mode rounds half to even, like Delphi's Round.
    TilePos referenceOffset(std::int32_t dir, std::int32_t index, std::int32_t perRow) {
        if (index == 0) {
            return {};
        }
        std::int32_t slot = index;
        if (slot <= perRow / 2) {
            --slot;
        }
        const double px = slot % perRow - perRow / 2;
        const double py = slot / perRow;
        const double k = dir % 2 == 1 ? 1.41 : 1.0;
        const double a = dir * 45.0 * std::numbers::pi / 180.0;
        const double rx = px * k * std::cos(a) - py * k * std::sin(a);
        const double ry = px * k * std::sin(a) + py * k * std::cos(a);
        // A tie would make the result depend on float error; the integer rotation assumes there are none.
        REQUIRE(std::abs(std::abs(rx - std::trunc(rx)) - 0.5) > 1e-6);
        REQUIRE(std::abs(std::abs(ry - std::trunc(ry)) - 0.5) > 1e-6);
        return {static_cast<std::int32_t>(std::nearbyint(rx)), static_cast<std::int32_t>(std::nearbyint(ry))};
    }

    void checkAgainstReference(std::int32_t perRow, std::int32_t members) {
        for (std::int32_t dir = 0; dir < kDirectionCount; ++dir) {
            for (std::int32_t index = 0; index < members; ++index) {
                const TilePos actual = groupOffset(static_cast<Direction>(dir), index, perRow);
                const TilePos expected = referenceOffset(dir, index, perRow);
                if (actual != expected) {
                    INFO("dir " << dir << ", perRow " << perRow << ", index " << index);
                    CHECK(actual.x == expected.x);
                    CHECK(actual.y == expected.y);
                }
            }
        }
    }

}

TEST_CASE("Spiral matches KaM Remake GetPositionFromIndex (T4)", "[sim][placement]") {
    const TilePos origin{10, 20};
    const std::array<std::pair<std::int32_t, TilePos>, 14> expected{{
        {0, {0, 0}},
        {1, {0, -1}},
        {2, {1, -1}},
        {3, {1, 0}},
        {4, {1, 1}},
        {5, {0, 1}},
        {6, {-1, 1}},
        {7, {-1, 0}},
        {8, {-1, -1}},
        {9, {0, -2}},
        {24, {-1, -2}},
        {25, {0, -3}},
        {49, {0, -4}},
        {50, {1, -4}},
    }};
    for (const auto& [index, offset] : expected) {
        INFO("index " << index);
        CHECK(positionFromIndex(origin, index) == TilePos{origin.x + offset.x, origin.y + offset.y});
    }

    // Every candidate is distinct and rings fill outwards: indices 1..8 radius 1, 9..24 radius 2, 25..48
    // radius 3.
    std::set<std::pair<std::int32_t, std::int32_t>> seen;
    for (std::int32_t index = 0; index < kSpiralSize; ++index) {
        const TilePos tile = positionFromIndex({0, 0}, index);
        seen.emplace(tile.x, tile.y);
        const std::int32_t radius = std::max(std::abs(tile.x), std::abs(tile.y));
        const std::int32_t expectedRadius = index == 0    ? 0
                                            : index <= 8  ? 1
                                            : index <= 24 ? 2
                                            : index <= 48 ? 3
                                                          : 4;
        CHECK(radius == expectedRadius);
    }
    CHECK(seen.size() == static_cast<std::size_t>(kSpiralSize));
}

TEST_CASE("Group formation facing north fills rows around the leader (T5)", "[sim][placement]") {
    const std::array<std::int32_t, 10> xs{0, -2, -1, 1, 2, -2, -1, 0, 1, 2};
    const std::array<std::int32_t, 10> ys{0, 0, 0, 0, 0, 1, 1, 1, 1, 1};
    for (std::int32_t index = 0; index < 10; ++index) {
        INFO("index " << index);
        CHECK(groupOffset(Direction::N, index, 5) == TilePos{xs[index], ys[index]});
    }
}

TEST_CASE("Group formation facing north-east, three per row, by hand (T5)", "[sim][placement]") {
    const std::array<TilePos, 6> expected{{{0, 0}, {-1, -1}, {1, 1}, {-2, 0}, {-1, 1}, {0, 2}}};
    for (std::int32_t index = 0; index < 6; ++index) {
        INFO("index " << index);
        CHECK(groupOffset(Direction::NE, index, 3) == expected[index]);
    }
}

TEST_CASE("Group formation matches the trigonometric reference in all directions (T5)", "[sim][placement]") {
    for (std::int32_t perRow = 1; perRow <= 20; ++perRow) {
        checkAgainstReference(perRow, 200);
    }
    // One per row makes |m| = index, past 168 where diagonal rounding first loses a tile.
    checkAgainstReference(1, 5000);
    CHECK(groupOffset(Direction::NE, 167, 1) == TilePos{-167, 167});
    CHECK(groupOffset(Direction::NE, 168, 1) == TilePos{-167, 167});
}

TEST_CASE("Group positions report off-map members and clamp to placeable tiles", "[sim][placement]") {
    constexpr std::int32_t kWidth = 10;
    constexpr std::int32_t kHeight = 8;

    const auto leader = positionInGroup({0, 0}, Direction::N, 0, 5, kWidth, kHeight);
    CHECK(leader.fits);
    CHECK(leader.tile == TilePos{0, 0});

    const auto left = positionInGroup({0, 0}, Direction::N, 1, 5, kWidth, kHeight);
    CHECK_FALSE(left.fits);
    CHECK(left.tile == TilePos{0, 0});

    // Every tile is placeable, the last column and row (width - 1, height - 1) included, as in KaM Remake.
    const auto lastFitting = positionInGroup({8, 7}, Direction::N, 3, 5, kWidth, kHeight);
    CHECK(lastFitting.fits);
    CHECK(lastFitting.tile == TilePos{9, 7});
    const auto pastEdge = positionInGroup({8, 7}, Direction::N, 4, 5, kWidth, kHeight);
    CHECK_FALSE(pastEdge.fits);
    CHECK(pastEdge.tile == TilePos{9, 7});
    const auto pastLastRow = positionInGroup({8, 7}, Direction::N, 5, 5, kWidth, kHeight);
    CHECK_FALSE(pastLastRow.fits);
    CHECK(pastLastRow.tile == TilePos{6, 7});
}

TEST_CASE("findPlace returns the first free spiral tile or none", "[sim][placement]") {
    constexpr std::int32_t kWidth = 20;
    constexpr std::int32_t kHeight = 20;

    SECTION("free origin is taken as is") {
        CHECK(findPlace({5, 5}, kWidth, kHeight, [](TilePos) { return true; }) == TilePos{5, 5});
    }

    SECTION("occupied origin moves to the next free candidate") {
        const std::vector<TilePos> occupied{{5, 5}, {5, 4}};
        const auto isFree = [&](TilePos tile) { return std::ranges::find(occupied, tile) == occupied.end(); };
        CHECK(findPlace({5, 5}, kWidth, kHeight, isFree) == TilePos{6, 4});
    }

    SECTION("no free tile in 51 candidates gives none") {
        std::int32_t calls = 0;
        const auto never = [&](TilePos) {
            ++calls;
            return false;
        };
        CHECK_FALSE(findPlace({10, 10}, kWidth, kHeight, never).has_value());
        CHECK(calls == kSpiralSize);
    }

    SECTION("off-map candidates are skipped without asking the predicate") {
        std::vector<TilePos> asked;
        const auto isFree = [&](TilePos tile) {
            asked.push_back(tile);
            return tile != TilePos{0, 0};
        };
        // Indices 1 (0,-1) and 2 (1,-1) are off the map; index 3 (1,0) is the next one asked.
        CHECK(findPlace({0, 0}, kWidth, kHeight, isFree) == TilePos{1, 0});
        CHECK(asked == std::vector<TilePos>{{0, 0}, {1, 0}});

        asked.clear();
        CHECK_FALSE(findPlace({kWidth - 1, 5}, kWidth, kHeight, [&](TilePos tile) {
                        asked.push_back(tile);
                        return false;
                    }).has_value());
        CHECK(asked.front() == TilePos{kWidth - 1, 5}); // the last column is a tile like any other
        CHECK(std::ranges::none_of(asked, [](TilePos tile) { return tile.x > kWidth - 1; }));
    }

    SECTION("orders search 256 candidates, as GetClosestTile") {
        std::int32_t calls = 0;
        const auto onlyFar = [&](TilePos tile) {
            ++calls;
            return tile == positionFromIndex({40, 40}, 255);
        };
        CHECK(findPlace({40, 40}, 80, 80, onlyFar) == std::nullopt);
        calls = 0;
        CHECK(findPlace({40, 40}, 80, 80, onlyFar, 256) == TilePos{42, 48});
        CHECK(calls == 256);
    }
}

TEST_CASE("Spiral continues ring by ring past 51 candidates (ADR-0009 pkt 6)", "[sim][placement]") {
    // The ring walk KaM Remake's GetPositionFromIndex describes, built tile by tile.
    std::vector<TilePos> rings{{0, 0}};
    for (std::int32_t r = 1; r <= 9; ++r) {
        for (std::int32_t x = 0; x <= r; ++x) {
            rings.push_back({x, -r});
        }
        for (std::int32_t y = -r + 1; y <= r; ++y) {
            rings.push_back({r, y});
        }
        for (std::int32_t x = r - 1; x >= -r; --x) {
            rings.push_back({x, r});
        }
        for (std::int32_t y = r - 1; y >= -r; --y) {
            rings.push_back({-r, y});
        }
        for (std::int32_t x = -r + 1; x <= -1; ++x) {
            rings.push_back({x, -r});
        }
    }
    REQUIRE(rings.size() == 361);
    for (std::int32_t index = 0; index < 361; ++index) {
        INFO("index " << index);
        CHECK(positionFromIndex({0, 0}, index) == rings[static_cast<std::size_t>(index)]);
    }
    // The last tile of the outermost ring sits left of its top middle tile.
    CHECK(positionFromIndex({5, 5}, kr::sim::kMaxSpiralIndex) == TilePos{4, 5 - kr::sim::kMaxSpiralRadius});
}
