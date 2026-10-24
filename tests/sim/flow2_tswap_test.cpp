#include <kr/core/state_hasher.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/movement_rules.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_save.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <utility>
#include <variant>
#include <vector>

// ADR-0013 pkt 15: in Flow2 groupmates step by TSWAP's rules, never pushing each other.

using namespace kr::sim;

namespace {

    UnitDefinitions unitDefinitions() {
        const auto read = kr::data::readMovementRules(KR_UNITS_ASSETS_DIR "/movement.json");
        REQUIRE(read.ok());
        UnitDefinitions definitions;
        kr::data::UnitTypeDefinition soldier;
        soldier.key = "soldier";
        definitions.types.types.push_back(soldier);
        definitions.types.render.stillFrames = {10, 11, 12, 13, 14, 15, 16, 17};
        definitions.stats.resize(1);
        definitions.stepTicks = {{10, 14, 7, 9}}; // Speed 24
        definitions.pathCost = read.rules.pathCost;
        definitions.walk = read.rules.walk;
        definitions.group = read.rules.group;
        definitions.interaction = read.rules.interaction;
        definitions.outOfTheWay = read.rules.outOfTheWay;
        definitions.jam = read.rules.jam;
        definitions.alternative = read.rules.alternative;
        definitions.flow = read.rules.flow;
        return definitions;
    }

    World makeWorld(Terrain terrain, MovementMode mode) {
        const auto kinds =
            kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
        REQUIRE(kinds.ok());
        const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        return World(std::move(terrain), 5, {}, unitDefinitions(), {kinds.table, objects}, mode);
    }

    // The dead end x = 16, y = 12..20, open below row 20 and closed above row 12.
    Terrain deadEnd() {
        Terrain terrain(32, 32);
        for (std::int32_t y = 11; y <= 20; ++y) {
            terrain.setVertexKind(15, y, TerrainKind::Abyss);
            terrain.setVertexKind(18, y, TerrainKind::Abyss);
        }
        for (std::int32_t x = 15; x <= 18; ++x) {
            terrain.setVertexKind(x, 11, TerrainKind::Abyss);
        }
        return terrain;
    }

    EntityId<Group> place(World& world, std::uint8_t perRow, const std::vector<TilePos>& tiles) {
        std::vector<World::MemberPlacement> placements;
        for (const TilePos tile : tiles) {
            placements.push_back({UnitType{0}, tile, 100});
        }
        const EntityId<Group> id = world.insertGroup(0, Direction::N, perRow, placements);
        REQUIRE_FALSE(id.empty());
        return id;
    }

    const Unit& unitOf(const World& world, EntityId<Unit> id) {
        return *world.units().get(id);
    }

    std::uint64_t stateHash(const World& world) {
        kr::core::StateHasher hasher;
        world.hashState(hasher);
        return hasher.value();
    }

    // A member coming round the wall to the deepest target of the dead end meets the other three standing
    // on theirs: returns the most of them starting a step in one tick. With `save`, a save and load midway
    // must go on with the same hash.
    int passTheRow(MovementMode mode, bool save) {
        World world = makeWorld(deadEnd(), mode);
        const EntityId<Group> id = place(world, 1, {{16, 13}, {16, 15}, {16, 16}, {16, 17}, {13, 13}});
        const std::vector<EntityId<Unit>> units = world.groups().get(id)->members; // as placed
        REQUIRE(world.orderGroupWalk(id, {16, 12}, Direction::N, OrderSource::Player));
        REQUIRE(std::get<MemberOrderTask>(unitOf(world, units[4]).task).orderTile == TilePos{16, 13});
        int most = 0;
        for (int tick = 1; tick <= 600 && world.groups().get(id)->order != GroupOrder::None; ++tick) {
            world.tick();
            int starting = 0;
            for (std::size_t r = 1; r <= 3; ++r) {
                const Unit& unit = unitOf(world, units[r]);
                starting += unit.isStepping() && unit.step == 1 ? 1 : 0;
                if (mode == MovementMode::Flow2 && tick > 30) {
                    INFO("tick " << tick << ", member " << r); // never more than a tile from its target
                    REQUIRE(std::abs(unit.next.y - (13 + static_cast<std::int32_t>(r))) <= 1);
                }
            }
            most = tick > 30 ? std::max(most, starting) : most;
            if (save && tick == 150) {
                World loaded = makeWorld(Terrain(32, 32), mode);
                REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(world), loaded) == kr::core::ReadError::None);
                for (int more = 0; more < 200; ++more) {
                    world.tick();
                    loaded.tick();
                    REQUIRE(stateHash(loaded) == stateHash(world));
                }
            }
        }
        REQUIRE(world.groups().get(id)->order == GroupOrder::None);
        CHECK(unitOf(world, units[0]).tile == TilePos{16, 12});
        return most;
    }

}

TEST_CASE("Flow2: a member passing a row standing on its targets moves one of them at a time",
          "[sim][group][flow]") {
    CHECK(passTheRow(MovementMode::Flow2, false) == 1);
    CHECK(passTheRow(MovementMode::Flow, false) > 1); // Flow pushes the row along at once
}

// The leader on its target blocks a groupmate walking on: it must not swap back and forth with the one
// that gave way.
TEST_CASE("Flow2: the leader blocked by a groupmate on its target gets through without swinging",
          "[sim][group][flow]") {
    World world = makeWorld(Terrain(32, 32), MovementMode::Flow2);
    const EntityId<Group> id = place(world, 1, {{16, 19}, {16, 17}});
    const Group& group = *world.groups().get(id);
    REQUIRE(world.orderGroupWalk(id, {16, 16}, Direction::N, OrderSource::Player));
    std::array<TilePos, 2> last{TilePos{16, 19}, TilePos{16, 17}};
    std::array<int, 2> steps{};
    for (int tick = 0; tick < 300 && group.order != GroupOrder::None; ++tick) {
        world.tick();
        for (std::size_t k = 0; k < 2; ++k) {
            const TilePos next = unitOf(world, group.members[k]).next;
            steps[k] += next != last[k] ? 1 : 0;
            last[k] = next;
        }
    }
    REQUIRE(group.order == GroupOrder::None);
    CHECK(unitOf(world, group.members[0]).tile == TilePos{16, 16});
    CHECK(steps[0] == 3);
    CHECK(steps[1] <= 2);
}

TEST_CASE("Flow2: a save and load amid target swaps replays with the same hash", "[sim][save][flow]") {
    static_cast<void>(passTheRow(MovementMode::Flow2, true));
}
