#include <kr/core/binary_stream.hpp>
#include <kr/core/state_hasher.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/data/work_plans.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_save.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <variant>
#include <vector>

// economy-g1-production.md W1-W8: homeless citizens find vacant houses, walk to them and go in.

using kr::core::ReadError;
using kr::sim::Direction;
using kr::sim::EntityId;
using kr::sim::House;
using kr::sim::Terrain;
using kr::sim::TilePos;
using kr::sim::Unit;
using kr::sim::UnitThought;
using kr::sim::World;

namespace {

    constexpr kr::sim::UnitType kCitizen{0};
    constexpr std::uint64_t kSeed = 7; // a fixed match seed

    // A 3x3 house, position (x, y) covering x-2..x, y-2..y, its entrance at x-1; type 0 employs kCitizen.
    kr::data::HouseTypeTable houseTypes() {
        kr::data::HouseTypeTable table;
        kr::data::HousePlan plan{};
        for (std::size_t row = 1; row < 4; ++row) {
            for (std::size_t column = 0; column < 3; ++column) {
                plan[row][column] = kr::data::HousePlanTile::House;
            }
        }
        plan[3][1] = kr::data::HousePlanTile::Entrance;
        table.types.push_back({.id = 0, .key = "hut", .scriptId = 0, .plan = plan});
        return table;
    }

    kr::sim::UnitDefinitions unitDefinitions() {
        kr::sim::UnitDefinitions definitions;
        kr::data::UnitTypeDefinition type;
        type.id = 0;
        type.key = "citizen";
        definitions.types.types.push_back(type);
        definitions.types.render.stillFrames = {10, 11, 12, 13, 14, 15, 16, 17};
        definitions.stats.resize(1);
        definitions.stepTicks = {{10, 14, 7, 9}};
        definitions.pathCost = {.straight = 10, .diagonal = 14, .unit = 15, .locked = 200, .offRoad = 25};
        definitions.walk.closestTileDepth = 256;
        return definitions;
    }

    kr::sim::PassabilityRules passabilityRules() {
        const auto kinds =
            kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
        REQUIRE(kinds.ok());
        const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        return {kinds.table, objects};
    }

    World makeWorld() {
        kr::data::HouseEconomy economy;
        economy.worker = 0;
        return World(Terrain(24, 24), kSeed, houseTypes(), unitDefinitions(), passabilityRules(), {},
                     {economy});
    }

    // Two vacant houses and three citizens south of them.
    World populatedWorld() {
        World world = makeWorld();
        REQUIRE_FALSE(world.insertBuiltHouse(0, 0, 6, 6).empty());
        REQUIRE_FALSE(world.insertBuiltHouse(0, 0, 18, 6).empty());
        for (const TilePos tile : {TilePos{5, 18}, TilePos{17, 18}, TilePos{11, 21}}) {
            REQUIRE_FALSE(world.insertUnit(kCitizen, 0, tile, Direction::S, 0).empty());
        }
        return world;
    }

    std::uint64_t stateHash(const World& world) {
        kr::core::StateHasher hasher;
        world.hashState(hasher);
        return hasher.value();
    }

    void run(World& world, int ticks) {
        for (int i = 0; i < ticks; ++i) {
            world.tick();
        }
    }

}

TEST_CASE("Two houses take two of three citizens; the third stays homeless (economy-g1 W1-W7)",
          "[sim][economy]") {
    World world = populatedWorld();
    run(world, 400);

    int inside = 0;
    int homeless = 0;
    world.units().forEachAlive([&](EntityId<Unit> id, const Unit& unit) {
        if (unit.insideHouse) {
            ++inside;
            const House* home = world.houses().get(unit.home);
            REQUIRE(home != nullptr);
            CHECK(home->worker == id);
            CHECK(unit.thought == UnitThought::None);
        } else {
            ++homeless;
            CHECK(unit.home.empty());
            CHECK(unit.thought == UnitThought::Quest);
        }
    });
    CHECK(inside == 2);
    CHECK(homeless == 1);
}

TEST_CASE("A save during the walk home continues as the uninterrupted run (economy-g1 W1-W7)",
          "[sim][economy][save]") {
    World original = populatedWorld();
    run(original, 60);
    // Mid-walk: someone is on the way with the home thought.
    bool walking = false;
    original.units().forEachAlive([&](EntityId<Unit>, const Unit& unit) {
        walking = walking || (std::holds_alternative<kr::sim::WalkAction>(unit.action) &&
                              unit.thought == UnitThought::Home);
    });
    REQUIRE(walking);

    const auto bytes = kr::sim::saveWorld(original);
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(bytes, loaded) == ReadError::None);
    CHECK(stateHash(loaded) == stateHash(original));
    run(original, 300);
    run(loaded, 300);
    CHECK(stateHash(loaded) == stateHash(original));
}
