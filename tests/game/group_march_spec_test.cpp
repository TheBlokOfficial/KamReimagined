#include "fog_setup.hpp"

#include <kr/data/house_types.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_dat.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/game/group_march.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <numbers>
#include <optional>
#include <utility>
#include <vector>

using namespace kr::game;
using kr::platform::Input;
using kr::platform::MouseButton;
using kr::platform::PointerPosition;
using kr::render::kPickUnitsPerTile;
using kr::render::PickPoint;
using kr::render::TerrainPick;
using kr::sim::Direction;
using kr::sim::TilePos;

namespace {

    // The vector of length `length` at `degrees` clockwise from north, y down.
    PointerPosition polar(double degrees, double length) {
        const double radians = degrees * std::numbers::pi / 180.0;
        return {static_cast<float>(std::sin(radians) * length),
                static_cast<float>(-std::cos(radians) * length)};
    }

    std::optional<Direction> directionAt(double degrees, double length) {
        const PointerPosition v = polar(degrees, length);
        return marchDirection(v.x, v.y);
    }

}

// gui-selection-orders.md Q2 step 4 and ui.md "Kierunek": sectors of 45 degrees centred on the compass points
// (angle + 22.5 degrees, N up, clockwise); a sector is the same at every distance past the dead zone.
TEST_CASE("marchDirection: each of the 8 sectors spans centre +- 22.5 degrees at any distance",
          "[game][ui][spec]") {
    for (const double length : {21.0, 34.0, 100.0}) {
        for (int i = 0; i < 8; ++i) {
            const auto centre = static_cast<Direction>(i);
            const auto next = static_cast<Direction>((i + 1) % 8);
            const auto previous = static_cast<Direction>((i + 7) % 8);
            CHECK(directionAt(45.0 * i, length) == centre);
            CHECK(directionAt(45.0 * i + 22.4, length) == centre);
            CHECK(directionAt(45.0 * i - 22.4, length) == centre);
            CHECK(directionAt(45.0 * i + 22.6, length) == next);
            CHECK(directionAt(45.0 * i - 22.6, length) == previous);
        }
    }
}

TEST_CASE("marchDirection: the dead zone ends strictly past 20 px, on the diagonal too", "[game][ui][spec]") {
    CHECK_FALSE(directionAt(45.0, 20.0).has_value());
    CHECK_FALSE(directionAt(200.0, 19.99).has_value());
    CHECK(directionAt(45.0, 20.1) == Direction::NE);
    CHECK(directionAt(200.0, 20.1) == Direction::S); // 200 degrees is within 22.5 of south (180)
}

TEST_CASE("marchClampedPointer puts a far pointer on the circle of 32 px along its own ray",
          "[game][ui][spec]") {
    const PointerPosition origin{300.0F, 400.0F};
    for (const double degrees : {0.0, 33.0, 90.0, 147.0, 225.0, 301.0}) {
        for (const double length : {34.5, 60.0, 500.0}) {
            const PointerPosition offset = polar(degrees, length);
            const auto clamped = marchClampedPointer(origin, {origin.x + offset.x, origin.y + offset.y});
            REQUIRE(clamped.has_value());
            const PointerPosition expected = polar(degrees, 32.0);
            CHECK_THAT(clamped->x - origin.x, Catch::Matchers::WithinAbs(expected.x, 0.01));
            CHECK_THAT(clamped->y - origin.y, Catch::Matchers::WithinAbs(expected.y, 0.01));
        }
    }
    const PointerPosition inside = polar(80.0, 33.9);
    CHECK_FALSE(marchClampedPointer(origin, {origin.x + inside.x, origin.y + inside.y}).has_value());
}

TEST_CASE("marchSprite: the eight directions are GUI.rxx 511..518, none is 519", "[game][ui][spec]") {
    constexpr std::array<std::int32_t, 8> expected{511, 512, 513, 514, 515, 516, 517, 518};
    for (int i = 0; i < 8; ++i) {
        CHECK(marchSprite(static_cast<Direction>(i)) == expected[static_cast<std::size_t>(i)]);
    }
    CHECK(marchSprite(std::nullopt) == 519);
}

// gui-selection-orders.md supplement A4/A5: Cell - 1 is the tile whose drawn quad holds the cursor, in all
// four quadrants (the vertex is not); outside the map the nearest border tile.
TEST_CASE("marchTargetTile: the tile under the point in every quadrant, never the nearest vertex",
          "[game][ui][spec]") {
    const std::optional<TerrainPick> none;
    const std::int64_t u = kPickUnitsPerTile;
    for (const PickPoint point :
         {PickPoint{4 * u + u / 5, 2 * u + u / 5}, PickPoint{4 * u + 4 * u / 5, 2 * u + u / 5},
          PickPoint{4 * u + u / 5, 2 * u + 4 * u / 5}, PickPoint{4 * u + 4 * u / 5, 2 * u + 4 * u / 5},
          PickPoint{4 * u, 2 * u}, PickPoint{5 * u - 1, 3 * u - 1}}) {
        CHECK(marchTargetTile(none, point, 10, 10) == TilePos{4, 2});
    }
    CHECK(marchTargetTile(none, {5 * u, 3 * u}, 10, 10) == TilePos{5, 3});
    // A pick wins, whatever its nearest vertex says.
    CHECK(marchTargetTile(TerrainPick{4, 2, 5, 3}, {0, 0}, 10, 10) == TilePos{4, 2});
}

TEST_CASE("marchTargetTile: a point past any edge or corner gives the nearest border tile",
          "[game][ui][spec]") {
    const std::optional<TerrainPick> none;
    const std::int64_t u = kPickUnitsPerTile;
    CHECK(marchTargetTile(none, {-1, 3 * u}, 10, 8) == TilePos{0, 3});
    CHECK(marchTargetTile(none, {3 * u, -1}, 10, 8) == TilePos{3, 0});
    CHECK(marchTargetTile(none, {10 * u, 3 * u}, 10, 8) == TilePos{9, 3});
    CHECK(marchTargetTile(none, {3 * u, 8 * u}, 10, 8) == TilePos{3, 7});
    CHECK(marchTargetTile(none, {-7 * u, -9 * u}, 10, 8) == TilePos{0, 0});
    CHECK(marchTargetTile(none, {-7 * u, 99 * u}, 10, 8) == TilePos{0, 7});
    CHECK(marchTargetTile(none, {99 * u, -9 * u}, 10, 8) == TilePos{9, 0});
    CHECK(marchTargetTile(none, {99 * u, 99 * u}, 10, 8) == TilePos{9, 7});
}

namespace {

    constexpr kr::sim::UnitType kMilitia{14}; // an id of assets_src/units/units.json
    constexpr kr::sim::UnitType kSerf{0};
    constexpr PointerPosition kOrigin{400.0F, 300.0F};
    constexpr TilePos kTarget{8, 8};

    kr::sim::World makeWorld() {
        const auto types = kr::data::readUnitTypes(std::filesystem::path(KR_UNITS_ASSETS_DIR) / "units.json");
        REQUIRE(types.ok());
        const auto kinds = kr::data::readTerrainKinds(KR_TERRAIN_KINDS_PATH);
        REQUIRE(kinds.ok());
        kr::data::UnitDatFile dat;
        dat.records.resize(kr::data::kUnitDatRecordCount);
        for (kr::data::UnitDatRecord& record : dat.records) {
            record.stats.hitPoints = 5;
        }
        const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        return kr::sim::World(kr::sim::Terrain(16, 16), 1, {},
                              kr::sim::makeUnitDefinitions(types.table, dat, {}),
                              kr::sim::PassabilityRules(kinds.table, objects));
    }

    // Walks onto never-explored ground are refused, so the march tests not about fog see the whole map.
    kr::sim::World makeExploredWorld() {
        return withMapExplored(makeWorld());
    }

    // A world with two groups of hand 0 and an enemy serf; frames of one input are driven by hand.
    struct Scene {
        kr::sim::World world = makeExploredWorld();
        GroupSelection selection;
        GroupSelection other;
        kr::sim::EntityId<kr::sim::Unit> enemy;
        Input input;
        GroupMarch march;

        Scene() {
            const auto place = [this](TilePos tile) {
                const std::vector<kr::sim::World::MemberPlacement> members{
                    {.type = kMilitia, .tile = tile, .condition = 100}};
                const auto group = world.insertGroup(0, Direction::N, 1, members);
                REQUIRE_FALSE(group.empty());
                return GroupSelection{group, world.groups().get(group)->members[0]};
            };
            selection = place({2, 2});
            other = place({4, 4});
            enemy = world.insertUnit(kSerf, 1, {6, 6}, Direction::S, 100);
            input.onPointerMoved(kOrigin);
        }

        MarchPress press(kr::sim::EntityId<kr::sim::Unit> unit = {}, TilePos target = kTarget) const {
            return {target, TerrainPick{target.x, target.y, target.x, target.y}, unit};
        }

        // One frame: the pointer moves to `pointer`, `events` change the buttons, then the march updates.
        template <class Events>
        std::optional<kr::sim::OrderGroupWalk> frame(PointerPosition pointer, Events events,
                                                     std::optional<GroupSelection> selected,
                                                     std::optional<MarchPress> pressed = std::nullopt) {
            input.beginFrame();
            input.onPointerMoved(pointer);
            events(input);
            return march.update(input, world, 0, selected, pressed);
        }
        static void nothing(Input&) {}
        static void rightDown(Input& in) { in.onMouseButton(MouseButton::Right, true); }
        static void rightUp(Input& in) { in.onMouseButton(MouseButton::Right, false); }

        void startMarch() {
            CHECK_FALSE(frame(kOrigin, rightDown, selection, press()).has_value());
            REQUIRE(march.active());
        }
        void checkReleased() const {
            CHECK_FALSE(march.active());
            CHECK_FALSE(march.image().has_value());
            CHECK_FALSE(march.pick().has_value());
        }
    };

}

// ADR-0010 pkt 10: PPM released gives OrderGroupWalk{group, frozen target, direction or none}; the image is
// GUI.rxx 519 at the press point until a direction is chosen.
TEST_CASE("GroupMarch: a release without movement orders the walk with no direction", "[game][ui][spec]") {
    Scene scene;
    scene.startMarch();
    REQUIRE(scene.march.image().has_value());
    CHECK(scene.march.image()->sprite == 519);
    CHECK(scene.march.image()->at.x == kOrigin.x);
    CHECK(scene.march.image()->at.y == kOrigin.y);
    CHECK(scene.march.pick() == scene.press().pick);
    const auto order = scene.frame(kOrigin, Scene::rightUp, scene.selection);
    REQUIRE(order.has_value());
    CHECK(order->group == scene.selection.group);
    CHECK(order->tile == kTarget);
    CHECK_FALSE(order->direction.has_value());
    scene.checkReleased();
}

TEST_CASE("GroupMarch: dragging picks the direction of the release and shows its sprite",
          "[game][ui][spec]") {
    Scene scene;
    scene.startMarch();
    // 25 px east: past the dead zone. The target stays that of the press whatever happens on the way.
    CHECK_FALSE(scene.frame({kOrigin.x + 25, kOrigin.y}, Scene::nothing, scene.selection).has_value());
    CHECK(scene.march.image()->sprite == 513);
    CHECK_FALSE(
        scene.frame({kOrigin.x + 5, kOrigin.y - 90}, Scene::nothing, scene.selection, scene.press({}, {3, 3}))
            .has_value());
    CHECK(scene.march.image()->sprite == 511); // far away: N, and the second press did not restart the march
    CHECK_FALSE(scene.frame({kOrigin.x - 30, kOrigin.y + 30}, Scene::nothing, scene.selection).has_value());
    CHECK(scene.march.image()->sprite == 516); // SW
    const auto order = scene.frame({kOrigin.x - 30, kOrigin.y + 30}, Scene::rightUp, scene.selection);
    REQUIRE(order.has_value());
    CHECK(order->tile == kTarget);
    CHECK(order->direction == Direction::SW);
    scene.checkReleased();
}

TEST_CASE("GroupMarch: a tap shorter than a frame still gives the order, on release", "[game][ui][spec]") {
    Scene scene;
    scene.input.beginFrame();
    Scene::rightDown(scene.input);
    Scene::rightUp(scene.input);
    const auto order = scene.march.update(scene.input, scene.world, 0, scene.selection, scene.press());
    REQUIRE(order.has_value());
    CHECK(order->tile == kTarget);
    scene.checkReleased();
}

TEST_CASE("GroupMarch: every cancel ends the choice without an order", "[game][ui][spec]") {
    Scene scene;
    const auto cancelledBy = [&scene](auto events, std::optional<GroupSelection> selected) {
        scene.startMarch();
        CHECK_FALSE(scene.frame({kOrigin.x + 30, kOrigin.y}, events, selected).has_value());
        scene.checkReleased();
        // The button released later does not order anything either.
        CHECK_FALSE(scene.frame(kOrigin, Scene::rightUp, selected).has_value());
    };
    SECTION("the window loses focus (and GLFW releases the button)") {
        cancelledBy(
            [](Input& in) {
                in.onFocusChanged(false);
                Scene::rightUp(in);
            },
            scene.selection);
    }
    SECTION("the left button goes down") {
        cancelledBy([](Input& in) { in.onMouseButton(MouseButton::Left, true); }, scene.selection);
    }
    SECTION("the middle button goes down") {
        cancelledBy([](Input& in) { in.onMouseButton(MouseButton::Middle, true); }, scene.selection);
    }
    SECTION("the selection is gone") {
        cancelledBy(Scene::nothing, std::nullopt);
    }
    SECTION("another group is selected") {
        cancelledBy(Scene::nothing, scene.other);
    }
}

TEST_CASE("GroupMarch: it does not start where no walk can follow", "[game][ui][spec]") {
    Scene scene;
    const auto noStart = [&scene](std::optional<GroupSelection> selected, const MarchPress& press,
                                  bool rightPressed = true) {
        CHECK_FALSE(scene.frame(kOrigin, rightPressed ? Scene::rightDown : Scene::nothing, selected, press)
                        .has_value());
        CHECK_FALSE(scene.march.active());
        CHECK_FALSE(scene.frame(kOrigin, Scene::rightUp, selected).has_value());
    };
    SECTION("an enemy unit under the pointer (the attack of the combat ADR)") {
        noStart(scene.selection, scene.press(scene.enemy));
    }
    SECTION("no selected group") {
        noStart(std::nullopt, scene.press());
    }
    SECTION("a group of another hand") {
        const auto group =
            scene.world.insertGroup(1, Direction::N, 1,
                                    std::vector<kr::sim::World::MemberPlacement>{
                                        {.type = kMilitia, .tile = {10, 10}, .condition = 100}});
        noStart(GroupSelection{group, scene.world.groups().get(group)->members[0]}, scene.press());
    }
    SECTION("the right button did not go down") {
        noStart(scene.selection, scene.press(), false);
    }
    SECTION("a target off the map") {
        noStart(scene.selection, scene.press({}, {20, 3}));
        noStart(scene.selection, scene.press({}, {-1, 3}));
    }
}

// Remake's forbidden-tile refusal (reject sound, no direction choice), which our deviation extends to
// never-explored ground. The disc of radius 9 around vertex (3, 3) explores up to x = 12 on row 2.
TEST_CASE("GroupMarch: a press on never-explored ground is refused and starts nothing", "[game][ui][spec]") {
    Scene scene;
    scene.world = makeWorld();
    const std::vector<kr::sim::World::MemberPlacement> members{
        {.type = kMilitia, .tile = {2, 2}, .condition = 100}};
    const auto group = scene.world.insertGroup(0, Direction::N, 1, members);
    REQUIRE_FALSE(group.empty());
    const GroupSelection selected{group, scene.world.groups().get(group)->members[0]};
    scene.world.startFog(kr::sim::FogMode::Classic);
    scene.world.exploreFog(0, {3, 3}, 9);
    REQUIRE(scene.world.fog().isExplored(0, {12, 2}));
    REQUIRE_FALSE(scene.world.fog().isExplored(0, {13, 2}));

    CHECK(GroupMarch::refusesWalk(scene.world, 0, selected, scene.press({}, {13, 2})));
    CHECK_FALSE(GroupMarch::refusesWalk(scene.world, 0, selected, scene.press({}, {12, 2})));
    CHECK_FALSE(GroupMarch::refusesWalk(scene.world, 0, std::nullopt, scene.press({}, {13, 2})));
    CHECK_FALSE(GroupMarch::walkOrder(scene.world, 0, selected, {13, 2}).has_value());
    CHECK(GroupMarch::walkOrder(scene.world, 0, selected, {12, 2}).has_value());

    CHECK_FALSE(scene.frame(kOrigin, Scene::rightDown, selected, scene.press({}, {13, 2})).has_value());
    CHECK_FALSE(scene.march.active());
    CHECK_FALSE(scene.frame(kOrigin, Scene::rightUp, selected).has_value());
}
