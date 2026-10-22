#include <kr/game/unit_pick.hpp>
#include <kr/render/sprite_renderer.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

using kr::data::SpriteBounds;
using kr::game::SpritePoint;
using kr::game::UnitHitRect;
using kr::game::unitHitRect;
using kr::render::SpriteGeometry;
using kr::render::SpriteInstance;
using kr::sim::EntityId;
using kr::sim::Unit;

namespace {

    // A sprite drawn at (100, 200) anchored 15 px right of its left edge and 30 px below its top; the body
    // spans rows `top`..`bottom` (inclusive) of the sprite.
    std::optional<UnitHitRect> rectOfBody(std::int16_t top, std::int16_t bottom) {
        const SpriteInstance sprite{100, 200, 0, 0};
        const SpriteGeometry geometry{40, 60, -15, -30, SpriteBounds{5, top, 20, bottom}};
        return unitHitRect(sprite, geometry);
    }

}

// supplement B2/B3 of gui-selection-orders.md: one tile wide around the feet (x - pivotX = 115), 1.0 to 1.5
// tiles tall (40..60 px) ending at the body's lower edge, short bodies padded half up and half down.
TEST_CASE("a unit's hit rectangle is its tile column and its body, 40 to 60 px tall", "[game][selection]") {
    // 36 rows: padded by 4, two of them below the body's last row 45.
    CHECK(rectOfBody(10, 45) == UnitHitRect{95, 208, 135, 248});
    // 35 rows: padding 5 goes 2 down, 3 up.
    CHECK(rectOfBody(10, 44) == UnitHitRect{95, 207, 135, 247});
    // 40 and 60 rows keep their body exactly.
    CHECK(rectOfBody(10, 49) == UnitHitRect{95, 210, 135, 250});
    CHECK(rectOfBody(10, 69) == UnitHitRect{95, 210, 135, 270});
    // 80 rows: only the lower 60.
    CHECK(rectOfBody(0, 79) == UnitHitRect{95, 220, 135, 280});

    const SpriteInstance sprite{100, 200, 0, 0};
    CHECK_FALSE(unitHitRect(sprite, SpriteGeometry{40, 60, -15, -30, std::nullopt}).has_value());
}

TEST_CASE("the hit rectangle is half open", "[game][selection]") {
    const UnitHitRect rect{95, 208, 135, 248};
    CHECK(rect.contains({95, 208}));
    CHECK(rect.contains({134, 247}));
    CHECK_FALSE(rect.contains({135, 220}));
    CHECK_FALSE(rect.contains({100, 248}));
    CHECK_FALSE(rect.contains({94, 220}));
    CHECK_FALSE(rect.contains({100, 207}));
}

TEST_CASE("a pick point lies in the sprite pixel that is 1/40 of a tile", "[game][selection]") {
    // 85 pick units per texel, 32 texels per tile: 68 per sprite pixel.
    CHECK(kr::game::spritePointOf({0, 0}).x == 0);
    CHECK(kr::game::spritePointOf({67, 68}).x == 0);
    CHECK(kr::game::spritePointOf({67, 68}).y == 1);
    CHECK(kr::game::spritePointOf({2720, 5 * 68 + 67}).x == 40);
    CHECK(kr::game::spritePointOf({-1, -68}).x == -1);
    CHECK(kr::game::spritePointOf({-1, -68}).y == -1);
    CHECK(kr::game::spritePointOf({-69, 0}).x == -2);
}

namespace {

    constexpr std::uint32_t kArchiveBase = 50;
    constexpr EntityId<Unit> kBack{1, 1};
    constexpr EntityId<Unit> kFront{2, 1};

    // Every sprite is slot 0 of the archive: pivot (-15, -30), a body of 40 rows, so a unit drawn at (x, y)
    // is hit in [x + 15 - 20, x + 15 + 20) x [y + 10, y + 50).
    const std::array<SpriteGeometry, 1> kGeometry{
        SpriteGeometry{40, 60, -15, -30, SpriteBounds{0, 10, 39, 49}}};

    struct Scene {
        kr::game::WorldDrawList list;
        std::vector<std::int32_t> frameSprites;
        std::vector<std::uint32_t> order; // back to front

        void add(std::int32_t x, std::int32_t y, EntityId<Unit> unit) {
            list.sprites.push_back({x, y, kArchiveBase, 0});
            list.spriteUnits.push_back(unit);
        }

        EntityId<Unit> pick(SpritePoint point, bool skipFront = false) const {
            return kr::game::pickUnit(
                list, frameSprites, order, kGeometry, kArchiveBase, point,
                [skipFront](EntityId<Unit> id) { return !(skipFront && id == kFront); });
        }
    };

    // Frames: 0 a house (no sprite), 1 the back unit, 2 a flag over both, 3 the front unit, 4 a house again.
    Scene overlappingUnits() {
        Scene scene;
        scene.add(100, 200, kBack);
        scene.add(100, 190, {});     // a flag
        scene.add(110, 205, kFront); // overlaps the back unit's rectangle
        scene.frameSprites = {-1, 0, 1, 2, -1};
        scene.order = {0, 1, 2, 3, 4};
        return scene;
    }

}

TEST_CASE("the unit nearest to the viewer wins, flags and houses never take a hit", "[game][selection]") {
    const Scene scene = overlappingUnits();
    // Back unit [95,135) x [210,250); front unit [105,145) x [215,255).
    CHECK(scene.pick({100, 230}) == kBack);  // only the back unit
    CHECK(scene.pick({120, 230}) == kFront); // both, the later one in draw order is nearer
    CHECK(scene.pick({140, 250}) == kFront);
    CHECK(scene.pick({120, 212}) == kBack); // above the front unit
    CHECK(scene.pick({120, 100}).empty());  // the flag at y 190 covers it, but flags are skipped
    CHECK(scene.pick({0, 0}).empty());
}

TEST_CASE("the walk follows the sorted order, not the order of addition", "[game][selection]") {
    Scene scene = overlappingUnits();
    scene.order = {0, 3, 2, 1, 4}; // the back unit's sprite sorted last: now it is the nearest
    CHECK(scene.pick({120, 230}) == kBack);
}

TEST_CASE("units the caller skips let the one behind them be hit", "[game][selection]") {
    const Scene scene = overlappingUnits();
    CHECK(scene.pick({120, 230}, true) == kBack);
    CHECK(scene.pick({140, 250}, true).empty());
}
