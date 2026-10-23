#include <kr/game/group_march.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <numbers>

using namespace kr::game;
using kr::sim::Direction;

namespace {

    // The vector of length `length` at `degrees` clockwise from north.
    struct Vec {
        float x;
        float y;
    };
    Vec polar(double degrees, double length) {
        const double radians = degrees * std::numbers::pi / 180.0;
        return {static_cast<float>(std::sin(radians) * length),
                static_cast<float>(-std::cos(radians) * length)};
    }
    std::optional<Direction> directionAt(double degrees, double length = 30.0) {
        const Vec v = polar(degrees, length);
        return marchDirection(v.x, v.y);
    }

}

// gui-selection-orders.md Q2 step 4: eight sectors of 45 degrees centred on the compass points.
TEST_CASE("marchDirection centres the sectors on the compass points, N up, clockwise", "[game][ui]") {
    CHECK(marchDirection(0.0F, -30.0F) == Direction::N);
    CHECK(marchDirection(30.0F, 0.0F) == Direction::E);
    CHECK(marchDirection(0.0F, 30.0F) == Direction::S);
    CHECK(marchDirection(-30.0F, 0.0F) == Direction::W);
    CHECK(directionAt(45.0) == Direction::NE);
    CHECK(directionAt(135.0) == Direction::SE);
    CHECK(directionAt(225.0) == Direction::SW);
    CHECK(directionAt(315.0) == Direction::NW);
}

TEST_CASE("marchDirection changes sector at the odd multiples of 22.5 degrees", "[game][ui]") {
    CHECK(directionAt(22.4) == Direction::N);
    CHECK(directionAt(22.6) == Direction::NE);
    CHECK(directionAt(67.4) == Direction::NE);
    CHECK(directionAt(67.6) == Direction::E);
    CHECK(directionAt(337.4) == Direction::NW);
    CHECK(directionAt(337.6) == Direction::N);
    CHECK(directionAt(-22.4) == Direction::N);
    CHECK(directionAt(-22.6) == Direction::NW);
}

TEST_CASE("marchDirection has no direction up to and including 20 pixels", "[game][ui]") {
    CHECK_FALSE(marchDirection(0.0F, 0.0F).has_value());
    CHECK_FALSE(marchDirection(20.0F, 0.0F).has_value());
    CHECK_FALSE(marchDirection(0.0F, -20.0F).has_value());
    CHECK_FALSE(marchDirection(12.0F, 16.0F).has_value()); // 12-16-20
    CHECK(marchDirection(21.0F, 0.0F) == Direction::E);
    CHECK(marchDirection(0.0F, 21.0F) == Direction::S);
    CHECK(marchDirection(12.0F, 17.0F) == Direction::SE); // 12-17 is past 20 px, 35 degrees off south
}

TEST_CASE("marchClampedPointer moves the pointer onto the circle of 32 beyond 34 pixels", "[game][ui]") {
    const kr::platform::PointerPosition origin{100.0F, 200.0F};
    CHECK_FALSE(marchClampedPointer(origin, origin).has_value());
    CHECK_FALSE(marchClampedPointer(origin, {134.0F, 200.0F}).has_value()); // 34 itself stays
    CHECK_FALSE(marchClampedPointer(origin, {100.0F, 166.0F}).has_value());
    const auto east = marchClampedPointer(origin, {135.0F, 200.0F});
    REQUIRE(east.has_value());
    CHECK(east->x == 132.0F);
    CHECK(east->y == 200.0F);
    const auto diagonal = marchClampedPointer(origin, {100.0F + 60.0F, 200.0F + 80.0F}); // 3-4-5, length 100
    REQUIRE(diagonal.has_value());
    CHECK(diagonal->x == 100.0F + 19.2F);
    CHECK(diagonal->y == 200.0F + 25.6F);
}

TEST_CASE("marchSprite maps a direction to GUI.rxx 511..518 and none to 519", "[game][ui]") {
    CHECK(marchSprite(Direction::N) == 511);
    CHECK(marchSprite(Direction::E) == 513);
    CHECK(marchSprite(Direction::NW) == 518);
    CHECK(marchSprite(std::nullopt) == 519);
}

TEST_CASE("marchTargetTile takes the picked tile, else the nearest tile of the map", "[game][ui]") {
    using kr::render::kPickUnitsPerTile;
    using kr::render::PickPoint;
    using kr::render::TerrainPick;
    CHECK(marchTargetTile(TerrainPick{5, 7, 6, 8}, PickPoint{0, 0}, 64, 48) == kr::sim::TilePos{5, 7});
    const auto none = std::optional<TerrainPick>{};
    // Inside: the tile whose quad holds the point.
    CHECK(marchTargetTile(none, {3 * kPickUnitsPerTile + 1, 9 * kPickUnitsPerTile + 5}, 64, 48) ==
          kr::sim::TilePos{3, 9});
    // Left of / above the map, and right of / below it: the border tile.
    CHECK(marchTargetTile(none, {-1, -kPickUnitsPerTile * 5}, 64, 48) == kr::sim::TilePos{0, 0});
    CHECK(marchTargetTile(none, {64 * kPickUnitsPerTile, 48 * kPickUnitsPerTile}, 64, 48) ==
          kr::sim::TilePos{63, 47});
    CHECK(marchTargetTile(none, {1000 * kPickUnitsPerTile, 10 * kPickUnitsPerTile}, 64, 48) ==
          kr::sim::TilePos{63, 10});
}
