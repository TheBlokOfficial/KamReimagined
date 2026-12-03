#include "archive_helpers.hpp"
#include "fog_setup.hpp"
#include "unit_condition.hpp"

#include <kr/data/map_elements.hpp>
#include <kr/data/map_object_rules.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/ware_types.hpp>
#include <kr/sim/tree_growth.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_save.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <variant>

// The builder's road task (economy-g2-construction.md F1, F2, F6, F8, F9). Scenario files cannot express
// plans or builders until G2-14, so the worlds are built by hand.

using kr::sim::BuildPhase;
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

    constexpr std::uint64_t kSeed = 7; // a fixed match seed
    constexpr std::uint8_t kStone = 0;
    constexpr std::uint8_t kCrop = 58;     // marked WineOrCorn below
    constexpr std::uint8_t kWestKill = 54; // KillByRoad West below
    constexpr std::uint8_t kBush = 8;      // neither: a road never removes it
    constexpr TilePos kRoad{10, 10};

    World makeWorld(kr::sim::Terrain terrain = kr::sim::Terrain(24, 24)) {
        const auto kinds =
            kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
        REQUIRE(kinds.ok());
        std::array<kr::data::MapElement, kr::data::kMapElementCount> elements{};
        elements[kCrop].wineOrCorn = true;
        std::array<kr::data::MapObjectRules, 256> objectRules{};
        objectRules[kWestKill].killByRoad = kr::data::KillByRoad::West;
        kr::data::FieldStages stages;
        stages.corn.resize(1);
        kr::data::WareTable wares;
        wares.types = {{.id = kStone, .key = "stone"}};

        kr::sim::UnitDefinitions units; // unit type 0 is the builder (A1)
        kr::data::UnitTypeDefinition type;
        type.key = "builder";
        units.types.types.push_back(type);
        units.stats.resize(1);
        units.stepTicks = {{10, 14, 7, 9}};
        units.pathCost = {.straight = 10, .diagonal = 14, .unit = 15, .locked = 200, .offRoad = 25};
        units.walk.closestTileDepth = 256;
        units.types.rules.decayPeriod = 10; // units.json: 1 point per 10 ticks
        return withMapExplored(World(std::move(terrain), kSeed, {}, std::move(units), {kinds.table, elements},
                                     kr::sim::TreeRules({}, {}, {}, elements, objectRules), {}, stages,
                                     wares));
    }

    // A builder walking to a road plan on kRoad, and the world around them.
    struct RoadRun {
        World world;
        EntityId<Unit> builder;

        explicit RoadRun(kr::sim::Terrain terrain = kr::sim::Terrain(24, 24), bool cropField = false)
            : world(makeWorld(std::move(terrain))) {
            if (cropField) {
                REQUIRE(world.insertMissionField(kRoad, kr::sim::FieldKind::Corn, 0));
            }
            builder =
                world.insertUnit(kr::sim::UnitType{0}, 0, {5, 10}, kr::sim::Direction::S, kFedCondition);
            REQUIRE_FALSE(world.addFieldPlan(0, kRoad, PlanKind::Road).empty());
        }

        [[nodiscard]] const BuildTask* task() const {
            return std::get_if<BuildTask>(&world.units().get(builder)->task);
        }
        [[nodiscard]] TileLock lock() const { return world.terrain().lockAt(kRoad.x, kRoad.y); }
        [[nodiscard]] TileOverlay overlay() const { return world.terrain().overlayAt(kRoad.x, kRoad.y); }
        [[nodiscard]] std::uint8_t object(TilePos tile) const {
            return world.terrain().objectAt(tile.x, tile.y);
        }

        // Ticks until `done` holds, at most `limit` ticks; the ticks taken.
        template <class Done> int runUntil(Done done, int limit = 1000) {
            int ticks = 0;
            while (!done() && ticks < limit) {
                world.tick();
                ++ticks;
            }
            return ticks;
        }

        // Ticks until the builder stands on kRoad and phase 1 has locked it.
        void arrive() {
            runUntil([&] { return lock() == TileLock::RoadWork; });
            REQUIRE(lock() == TileLock::RoadWork);
        }

        // Arrives and ticks into phase 4's wait, the stone still demanded.
        void reachWait() {
            arrive();
            runUntil([&] { return overlay() == TileOverlay::Dig2; });
            REQUIRE(overlay() == TileOverlay::Dig2);
            runUntil([] { return false; }, 40);
        }
    };

}

TEST_CASE("A road builder closes the plan at arrival, digs and waits for the stone (F1, F6, F9)",
          "[sim][build][road]") {
    RoadRun run;
    run.arrive();
    CHECK(run.world.plansAt(kRoad).empty());
    REQUIRE(run.task() != nullptr);
    CHECK(run.task()->phase == BuildPhase::FieldWork);
    CHECK(run.task()->wareDemand);
    CHECK_FALSE(run.world.handOverBuildWare(run.builder, kStone)); // phase 1: refused (F9)

    // Each phase's effect at its start, then an 11-tick stay.
    CHECK(run.runUntil([&] { return run.overlay() == TileOverlay::Dig1; }) == 11);
    CHECK_FALSE(run.world.handOverBuildWare(run.builder, kStone)); // phase 2: refused
    CHECK(run.runUntil([&] { return run.overlay() == TileOverlay::Dig2; }) == 11);

    run.runUntil([] { return false; }, 300);
    CHECK(run.overlay() == TileOverlay::Dig2);
    CHECK(run.lock() == TileLock::RoadWork);
    REQUIRE(run.task() != nullptr);
    CHECK(run.task()->wareDemand);
}

TEST_CASE("A road phase's overlay change is in its tick's dirty rectangle, for the renderer",
          "[sim][build][road]") {
    using kr::sim::TerrainDirty;
    using kr::sim::TerrainDirtyMask;
    // The tile's top-left vertex: the rectangle covers the tiles [x0 - 1, x1) x [y0 - 1, y1).
    const TerrainDirty roadTile{.rect = {kRoad.x, kRoad.y, kRoad.x + 1, kRoad.y + 1},
                                .mask = TerrainDirtyMask::Overlay};
    RoadRun run;
    run.arrive();
    run.runUntil([&] { return run.overlay() == TileOverlay::Dig1; });
    CHECK(run.world.lastTerrainDirty() == roadTile);
    run.world.tick();
    CHECK(run.world.lastTerrainDirty().empty());
    run.runUntil([&] { return run.overlay() == TileOverlay::Dig2; });
    CHECK(run.world.lastTerrainDirty() == roadTile);
}

TEST_CASE("The stone handed over in the wait finishes the road; a crop and its field go, other objects by "
          "their road rule (F1, F2, P15)",
          "[sim][build][road]") {
    SECTION("a crop on a corn field") {
        kr::sim::Terrain terrain(24, 24);
        terrain.setTileObject(kRoad.x, kRoad.y, kCrop);
        RoadRun run(std::move(terrain), true);
        REQUIRE(run.world.fieldAt(kRoad).has_value());
        run.reachWait();
        CHECK_FALSE(run.world.handOverBuildWare(run.builder, kStone + 1)); // not the stone
        REQUIRE(run.world.handOverBuildWare(run.builder, kStone));
        CHECK_FALSE(run.world.handOverBuildWare(run.builder, kStone)); // the demand is closed
        CHECK(run.runUntil([&] { return run.overlay() == TileOverlay::Dig4; }) == 23);
        CHECK(run.object(kRoad) == kr::sim::Terrain::kNoObject);
        CHECK_FALSE(run.world.fieldAt(kRoad).has_value());
    }
    SECTION("a bush stays, an object west-killed by the new road goes") {
        kr::sim::Terrain terrain(24, 24);
        terrain.setTileObject(kRoad.x, kRoad.y, kBush);
        terrain.setTileObject(kRoad.x + 1, kRoad.y, kWestKill);
        terrain.setTileOverlay(kRoad.x + 1, kRoad.y, TileOverlay::Road);
        terrain.setTileObject(kRoad.x + 1, kRoad.y + 1, kWestKill); // no road on it: stays
        RoadRun run(std::move(terrain));
        run.reachWait();
        REQUIRE(run.world.handOverBuildWare(run.builder, kStone));
        // Phase 5 runs at the next tick's update; the road comes 33 ticks after phase 5 starts (5, 6 and 7
        // stay 11 ticks each) and the task ends 5 ticks later (phase 8).
        CHECK(run.runUntil([&] { return run.overlay() == TileOverlay::Road; }) == 34);
        CHECK(run.lock() == TileLock::None);
        CHECK(run.object(kRoad) == kBush);
        CHECK(run.object({kRoad.x + 1, kRoad.y}) == kr::sim::Terrain::kNoObject);
        CHECK(run.object({kRoad.x + 1, kRoad.y + 1}) == kWestKill);
        REQUIRE(run.task() != nullptr);
        CHECK(run.runUntil([&] { return run.task() == nullptr; }) == 5);
        CHECK(run.world.plansAt(kRoad).empty());
    }
}

TEST_CASE("A road builder dying after arrival releases the lock and leaves the dug tile (F8)",
          "[sim][build][road]") {
    RoadRun run;
    run.reachWait();
    run.world.kill(run.builder, kr::sim::kNoHand);
    run.world.tick();
    CHECK(run.lock() == TileLock::None);
    CHECK(run.overlay() == TileOverlay::Dig2);
    CHECK(run.world.plansAt(kRoad).empty());
}

TEST_CASE("A road task in the wait survives a save and load (F1)", "[sim][build][road][save]") {
    RoadRun run;
    run.reachWait();
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(run.world), loaded) == kr::core::ReadError::None);
    CHECK(hashOfState(loaded) == hashOfState(run.world));
    REQUIRE(run.world.handOverBuildWare(run.builder, kStone));
    REQUIRE(loaded.handOverBuildWare(run.builder, kStone));
    for (int i = 0; i < 60; ++i) {
        run.world.tick();
        loaded.tick();
    }
    CHECK(loaded.terrain().overlayAt(kRoad.x, kRoad.y) == TileOverlay::Road);
    CHECK(hashOfState(loaded) == hashOfState(run.world));
}
