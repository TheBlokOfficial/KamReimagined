#include <kr/game/projectile_sprites.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cstdint>

using Catch::Approx;
using kr::core::Fixed;
using kr::data::UnitDirection;
using kr::game::placeProjectile;
using kr::game::projectileFrame;
using kr::sim::ProjectileSnapshot;

namespace {

    std::int32_t tiles(std::int32_t num, std::int32_t den = 1) {
        return Fixed::fromRatio(num, den).raw();
    }

    // One projectile in slot 0, flying from screen (10, 10) by (dx, dy), arc 2, fired from tile (9.5, 10.5)
    // at (13.5, 10.5); `travelled` of the track is flown.
    ProjectileSnapshot shot(std::int32_t dx, std::int32_t dy, std::int32_t progress, std::int32_t travelled) {
        ProjectileSnapshot snapshot;
        snapshot.generation = {1};
        snapshot.type = {kr::data::ProjectileKind::Arrow};
        snapshot.startX = {tiles(10)};
        snapshot.startY = {tiles(10)};
        snapshot.endX = {tiles(10 + dx)};
        snapshot.endY = {tiles(10 + dy)};
        snapshot.arc = {tiles(2)};
        snapshot.progress = {progress};
        snapshot.fromX = {tiles(19, 2)};
        snapshot.fromY = {tiles(21, 2)};
        snapshot.targetX = {tiles(27, 2)};
        snapshot.targetY = {tiles(21, 2)};
        snapshot.travelled = {travelled};
        return snapshot;
    }

}

// combat-projectiles.md §11 (render) and §5 (track).
TEST_CASE("a projectile snapshot becomes a track point, a direction, a frame and a sort key",
          "[game][projectile]") {
    constexpr std::uint16_t kMaxRange100 = 400;

    SECTION("mid-flight, half of the weapon's range flown") {
        const auto place = placeProjectile(shot(4, 0, tiles(1, 2), tiles(2)), 0, kMaxRange100);
        REQUIRE(place);
        CHECK(place->x == Approx(12.0F));
        CHECK(place->y == Approx(10.0F - 2.0F - 0.4F)); // arc 2 at the top, the fixed 0.4
        CHECK(place->direction == UnitDirection::E);
        CHECK(place->phase == Approx(0.5F));
        CHECK(place->sortY == Approx(10.5F)); // the flight term is 0 in mid-flight
        CHECK(projectileFrame(place->phase, 5) == 2);
    }

    SECTION("landing: last frame, sort key half a tile above the target") {
        const auto place = placeProjectile(shot(4, 0, tiles(1), tiles(4)), 0, kMaxRange100);
        REQUIRE(place);
        CHECK(place->x == Approx(14.0F));
        CHECK(place->y == Approx(10.0F - 0.4F).margin(1e-3));
        CHECK(place->sortY == Approx(10.0F));
        CHECK(projectileFrame(place->phase, 5) == 4);
    }

    SECTION("a short shot only shows the start of the animation") {
        const auto place = placeProjectile(shot(4, 0, tiles(1), tiles(4)), 0, 1100);
        REQUIRE(place);
        CHECK(projectileFrame(place->phase, 5) == 1); // Trunc(4 / 11 * 4)
    }

    SECTION("eight sectors clockwise from the top, none for a zero vector") {
        CHECK(placeProjectile(shot(0, -3, 0, 0), 0, kMaxRange100)->direction == UnitDirection::N);
        CHECK(placeProjectile(shot(3, 3, 0, 0), 0, kMaxRange100)->direction == UnitDirection::SE);
        CHECK(placeProjectile(shot(-2, 0, 0, 0), 0, kMaxRange100)->direction == UnitDirection::W);
        CHECK(placeProjectile(shot(-2, -2, 0, 0), 0, kMaxRange100)->direction == UnitDirection::NW);
        CHECK_FALSE(placeProjectile(shot(0, 0, 0, 0), 0, kMaxRange100));
    }
}
