#include "archive_helpers.hpp"

#include <kr/data/map_elements.hpp>
#include <kr/data/map_object_rules.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_save.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <variant>

// The builder's corn field task (economy-g2-construction.md F3, F6, F8; research
// economy-construction-road-field.md §1 corn). Scenario files cannot express plans or builders until G2-14,
// so the worlds are built by hand.

using kr::sim::BuildTask;
using kr::sim::EntityId;
using kr::sim::PlanKind;
using kr::sim::TileLock;
using kr::sim::TileOverlay;
using kr::sim::TilePos;
using kr::sim::Unit;
using kr::sim::World;
using kr::sim::test::hashOfState;

namespace {

    constexpr std::uint8_t kCrop = 58; // marked WineOrCorn below
    constexpr TilePos kField{10, 10};

    World makeWorld() {
        const auto kinds =
            kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
        REQUIRE(kinds.ok());
        std::array<kr::data::MapElement, kr::data::kMapElementCount> elements{};
        elements[kCrop].wineOrCorn = true;
        kr::data::FieldStages stages;
        stages.corn = {{.tile = 62, .keepObject = true}};
        kr::sim::UnitDefinitions units; // unit type 0 is the builder (A1)
        kr::data::UnitTypeDefinition type;
        type.key = "builder";
        units.types.types.push_back(type);
        units.stats.resize(1);
        units.stepTicks = {{10, 14, 7, 9}};
        units.pathCost = {.straight = 10, .diagonal = 14, .unit = 15, .locked = 200, .offRoad = 25};
        units.walk.closestTileDepth = 256;
        kr::sim::Terrain terrain(24, 24);
        terrain.setTileObject(kField.x, kField.y, kCrop);
        return World(std::move(terrain), 7, {}, std::move(units), {kinds.table, elements},
                     kr::sim::TreeRules({}, {}, {}, elements, {}), {}, stages, {});
    }

    // A builder who walked to a corn plan on kField and has just run phase 1.
    struct CornRun {
        World world = makeWorld();
        EntityId<Unit> builder;

        CornRun() {
            builder = world.insertUnit(kr::sim::UnitType{0}, 0, {5, 10}, kr::sim::Direction::S, 0);
            REQUIRE_FALSE(world.addFieldPlan(0, kField, PlanKind::Corn).empty());
            runUntil([&] { return lock() == TileLock::FieldWork; });
            REQUIRE(lock() == TileLock::FieldWork);
        }

        [[nodiscard]] const BuildTask* task() const {
            return std::get_if<BuildTask>(&world.units().get(builder)->task);
        }
        [[nodiscard]] TileLock lock() const { return world.terrain().lockAt(kField.x, kField.y); }
        [[nodiscard]] TileOverlay overlay() const { return world.terrain().overlayAt(kField.x, kField.y); }

        template <class Done> int runUntil(Done done, int limit = 1000) {
            int ticks = 0;
            while (!done() && ticks < limit) {
                world.tick();
                ++ticks;
            }
            return ticks;
        }
    };

}

TEST_CASE("A corn builder closes the plan, hits the tile ten times and leaves a stage 0 field (F3, F6)",
          "[sim][build][field]") {
    CornRun run;
    CHECK(run.world.plansAt(kField).empty());
    REQUIRE(run.task() != nullptr);
    CHECK_FALSE(run.task()->wareDemand);
    // Hit 1 started at arrival; hits 6 and 8 start 5 and 7 hits of 11 ticks later.
    CHECK(run.runUntil([&] { return run.overlay() == TileOverlay::Dig1; }) == 5 * 11);
    CHECK(run.world.terrain().objectAt(kField.x, kField.y) == kr::sim::Terrain::kNoObject);
    CHECK(run.runUntil([&] { return run.overlay() == TileOverlay::Dig2; }) == 2 * 11);
    // Phase 3 starts after the 10th hit, the task ends after its 5-tick stay: 115 ticks after arrival.
    CHECK(run.runUntil([&] { return run.lock() == TileLock::None; }) == 3 * 11);
    CHECK(run.overlay() == TileOverlay::None);
    const auto field = run.world.fieldAt(kField);
    REQUIRE(field.has_value());
    CHECK(field->kind == kr::sim::FieldKind::Corn);
    CHECK(field->stage == 0);
    CHECK(run.runUntil([&] { return run.task() == nullptr; }) == 5);
}

TEST_CASE("A corn builder dying after arrival releases the lock and leaves the dug tile (F8)",
          "[sim][build][field]") {
    CornRun run;
    run.runUntil([&] { return run.overlay() == TileOverlay::Dig2; });
    run.world.kill(run.builder, kr::sim::kNoHand);
    run.world.tick();
    CHECK(run.lock() == TileLock::None);
    CHECK(run.overlay() == TileOverlay::Dig2);
    CHECK(run.world.plansAt(kField).empty());
    CHECK_FALSE(run.world.fieldAt(kField).has_value());
}

TEST_CASE("A corn task in the hits survives a save and load (F3)", "[sim][build][field][save]") {
    CornRun run;
    run.runUntil([] { return false; }, 40);
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(run.world), loaded) == kr::core::ReadError::None);
    CHECK(hashOfState(loaded) == hashOfState(run.world));
    const auto done = [](const World& world) { return world.fieldAt(kField).has_value(); };
    int ticks = 0;
    for (; ticks < 200 && !done(run.world); ++ticks) {
        run.world.tick();
        loaded.tick();
        CHECK(done(loaded) == done(run.world));
    }
    CHECK(ticks == 115 - 40 - 5);
    CHECK(hashOfState(loaded) == hashOfState(run.world));
}
