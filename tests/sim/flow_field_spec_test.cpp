#include <kr/data/house_types.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/movement_rules.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/flow_field.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// ADR-0013 pkt 6-7 (specification): the shape of the corridor and the arrival zone, the march field and
// the slot maps on open ground and round a diagonal-blocking object, the passability epoch, determinism.
// Complements flow_field_test.cpp, which pins the first-order numbers and the save round trip.

using kr::sim::Direction;
using kr::sim::EntityId;
using kr::sim::FlowField;
using kr::sim::FlowInputs;
using kr::sim::Group;
using kr::sim::kFlowUnreachable;
using kr::sim::MovementMode;
using kr::sim::OrderSource;
using kr::sim::Terrain;
using kr::sim::TilePos;
using kr::sim::UnitType;
using kr::sim::World;

namespace {

    constexpr std::int32_t kHalfWidth = 8; // ADR-0013 pkt 3
    constexpr std::int32_t kMargin = 2;

    kr::sim::PassabilityRules passabilityRules() {
        const auto kinds =
            kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
        REQUIRE(kinds.ok());
        std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        objects[1].diagonalBlocked = true; // walkable, but no diagonal step across its tile's corner
        return {kinds.table, objects};
    }

    // A field on an open size x size map; `corner` carries the diagonal-blocking object.
    struct Scene {
        kr::sim::PassabilityCache map;
        FlowField field;

        Scene(std::int32_t size, std::vector<TilePos> route, std::vector<TilePos> targets,
              std::optional<TilePos> corner = std::nullopt) {
            Terrain terrain(size, size);
            if (corner) {
                terrain.setTileObject(corner->x, corner->y, 1);
            }
            map.rebuild(terrain, passabilityRules());
            FlowInputs inputs;
            inputs.startMin = inputs.startMax = route.front();
            inputs.route = std::move(route);
            inputs.targets = targets;
            inputs.halfWidth = kHalfWidth;
            inputs.margin = kMargin;
            std::vector<std::optional<TilePos>> slots(targets.begin(), targets.end());
            field.update(map, std::move(inputs), slots);
        }
    };

    std::vector<TilePos> line(TilePos from, TilePos step, std::int32_t count) {
        std::vector<TilePos> tiles;
        for (std::int32_t i = 0; i < count; ++i) {
            tiles.push_back({from.x + i * step.x, from.y + i * step.y});
        }
        return tiles;
    }

    // The corridor is no more than its three parts, so a tile is in it or it is unreachable.
    void checkCorridor(const Scene& scene, TilePos tile, bool inside) {
        INFO("tile " << tile.x << "," << tile.y);
        CHECK(scene.field.inCorridor(tile) == inside);
        CHECK((scene.field.fieldValue(tile) != kFlowUnreachable) == inside);
    }

    kr::sim::UnitDefinitions unitDefinitions() {
        const auto read = kr::data::readMovementRules(KR_UNITS_ASSETS_DIR "/movement.json");
        REQUIRE(read.ok());
        kr::sim::UnitDefinitions definitions;
        kr::data::UnitTypeDefinition soldier;
        soldier.key = "soldier";
        definitions.types.types.push_back(soldier);
        definitions.types.render.stillFrames = {10, 11, 12, 13, 14, 15, 16, 17};
        definitions.stats.resize(1);
        definitions.stepTicks = {{10, 14, 7, 9}};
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

    // Type 0: a wall of three tiles, x-2..x on row y of its position (x, y).
    kr::data::HouseTypeTable wallType() {
        kr::data::HouseTypeTable table;
        kr::data::HousePlan plan{};
        for (std::size_t column = 0; column < 3; ++column) {
            plan[3][column] = kr::data::HousePlanTile::House;
        }
        table.types.push_back(
            {.id = 0, .key = "wall", .scriptId = 0, .plan = plan, .mine = kr::data::MineKind::None});
        return table;
    }

    constexpr std::int32_t kMapSize = 24;

    World makeWorld() {
        return World(Terrain(kMapSize, kMapSize), 5, wallType(), unitDefinitions(), passabilityRules(),
                     MovementMode::Flow);
    }

    // Three soldiers on y 14 ordered to the row y 4, x 7..9; the group id is returned.
    EntityId<Group> orderedGroup(World& world) {
        const std::vector<World::MemberPlacement> placements{
            {UnitType{0}, {8, 14}, 100}, {UnitType{0}, {7, 14}, 100}, {UnitType{0}, {9, 14}, 100}};
        const EntityId<Group> id = world.insertGroup(0, Direction::N, 3, placements);
        REQUIRE_FALSE(id.empty());
        REQUIRE(world.orderGroupWalk(id, {8, 4}, Direction::N, OrderSource::Player));
        return id;
    }

    // Every value of every slot over the whole map, and the corridor.
    std::vector<std::uint32_t> sample(const World& world, EntityId<Group> id) {
        const FlowField* field = world.flowField(id);
        REQUIRE(field != nullptr);
        std::vector<std::uint32_t> values;
        for (std::int32_t y = 0; y < kMapSize; ++y) {
            for (std::int32_t x = 0; x < kMapSize; ++x) {
                for (std::size_t slot = 0; slot < 3; ++slot) {
                    values.push_back(field->value(slot, {x, y}));
                }
                values.push_back(field->fieldValue({x, y}));
                values.push_back(field->inCorridor({x, y}) ? 1 : 0);
            }
        }
        return values;
    }

}

TEST_CASE("Flow corridor: the route band is Chebyshev 8 wide, the arrival zone is the formation plus 2",
          "[sim][group][flow]") {
    // A route along y 32 to a formation spanning x 45..55, y 20..44 (its corners are its targets).
    const Scene scene(64, line({15, 32}, {1, 0}, 36), {{45, 20}, {55, 44}});
    checkCorridor(scene, {30, 32 + kHalfWidth}, true);
    checkCorridor(scene, {30, 32 + kHalfWidth + 1}, false);
    checkCorridor(scene, {30, 32 - kHalfWidth}, true);
    checkCorridor(scene, {30, 32 - kHalfWidth - 1}, false);
    checkCorridor(scene, {15 - kHalfWidth, 32}, true); // behind the start of the route
    checkCorridor(scene, {15 - kHalfWidth - 1, 32}, false);

    // The zone reaches past the band on every side of the formation (the band ends at y 24..40).
    for (const TilePos inside :
         {TilePos{45 - kMargin, 20}, {57, 20}, {50, 20 - kMargin}, {50, 44 + kMargin}}) {
        INFO("tile " << inside.x << "," << inside.y);
        CHECK(scene.field.inArrivalZone(inside));
        checkCorridor(scene, inside, true);
    }
    for (const TilePos outside :
         {TilePos{45 - kMargin - 1, 20}, {58, 20}, {50, 20 - kMargin - 1}, {50, 47}}) {
        INFO("tile " << outside.x << "," << outside.y);
        CHECK_FALSE(scene.field.inArrivalZone(outside));
        checkCorridor(scene, outside, false);
    }
    CHECK_FALSE(scene.field.inArrivalZone({30, 32})); // in the corridor, outside the zone
}

TEST_CASE("Flow corridor: a 100 tile diagonal route is in the corridor from end to end",
          "[sim][group][flow]") {
    const Scene scene(128, line({10, 10}, {1, 1}, 101), {{110, 110}});
    for (const std::int32_t i : {15, 23, 24, 60, 100}) {
        checkCorridor(scene, {i + kHalfWidth, i - kHalfWidth}, true);
        checkCorridor(scene, {i - kHalfWidth, i + kHalfWidth}, true);
        checkCorridor(scene, {i + kHalfWidth + 1, i - kHalfWidth - 1}, false);
        checkCorridor(scene, {i - kHalfWidth - 1, i + kHalfWidth + 1}, false);
    }
    // Open ground: every diagonal step costs 14, so the field strictly falls along the whole route.
    for (std::int32_t i = 10; i <= 110; ++i) {
        INFO("route tile " << i);
        CHECK(scene.field.fieldValue({i, i}) == 14 * static_cast<std::uint32_t>(110 - i));
    }
}

TEST_CASE("Flow field: no diagonal step cuts a corner the pathfinder forbids", "[sim][group][flow]") {
    // The target (10, 10) holds the object whose tile decides the step (9, 9) -> (10, 10) only.
    const Scene scene(24, line({4, 10}, {1, 0}, 7), {{10, 10}}, TilePos{10, 10});
    REQUIRE_FALSE(scene.map.canStepDiagonal({9, 9}, {10, 10}));
    REQUIRE(scene.map.canStepDiagonal({11, 11}, {10, 10}));
    CHECK(scene.field.fieldValue({9, 9}) == 20); // (9, 10), (10, 10)
    CHECK(scene.field.value(0, {9, 9}) == 20);   // the slot map follows the same rule
    CHECK(scene.field.fieldValue({8, 8}) == 34); // (9, 9), (9, 10), (10, 10)
    CHECK(scene.field.fieldValue({11, 11}) == 14);
    CHECK(scene.field.fieldValue({9, 11}) == 14);
    CHECK(scene.field.fieldValue({11, 9}) == 14);
}

TEST_CASE("Flow field: slot maps differ per slot inside the arrival zone and equal the field outside it",
          "[sim][group][flow]") {
    Scene scene(64, line({15, 32}, {1, 0}, 36), {{45, 20}, {55, 44}});
    const FlowField& field = scene.field;
    CHECK(field.value(0, {45, 20}) == 0);
    CHECK(field.value(1, {55, 44}) == 0);
    CHECK(field.value(1, {45, 20}) == 280); // 10 diagonal and 14 straight steps
    CHECK(field.value(0, {55, 44}) == 280);
    CHECK(field.value(0, {47, 22}) == 28);
    CHECK(field.value(1, {47, 22}) == 252);
    CHECK(field.fieldValue({47, 22}) == 28); // the field measures to the nearest target
    for (const TilePos tile : {TilePos{30, 32}, {15, 32}, {40, 30}}) {
        INFO("tile " << tile.x << "," << tile.y);
        REQUIRE_FALSE(field.inArrivalZone(tile));
        CHECK(field.value(0, tile) == field.fieldValue(tile));
        CHECK(field.value(1, tile) == field.fieldValue(tile));
    }

    // Swapping the targets between the slots swaps their maps.
    FlowInputs inputs;
    inputs.route = line({15, 32}, {1, 0}, 36);
    inputs.targets = {{45, 20}, {55, 44}};
    inputs.startMin = inputs.startMax = {15, 32};
    inputs.halfWidth = kHalfWidth;
    inputs.margin = kMargin;
    const std::vector<std::optional<TilePos>> swapped{TilePos{55, 44}, TilePos{45, 20}};
    scene.field.update(scene.map, inputs, swapped);
    CHECK(field.value(0, {55, 44}) == 0);
    CHECK(field.value(1, {45, 20}) == 0);
}

TEST_CASE("Flow field: only a passability change inside the corridor changes what is read",
          "[sim][group][flow]") {
    World world = makeWorld();
    const EntityId<Group> id = orderedGroup(world);
    const std::vector<std::uint32_t> before = sample(world, id);

    REQUIRE_FALSE(world.insertBuiltHouse(0, 0, 22, 20).empty()); // wall x 20..22, y 20: out of the corridor
    REQUIRE_FALSE(world.flowField(id)->inCorridor({22, 20}));
    CHECK(sample(world, id) == before);

    REQUIRE_FALSE(world.insertBuiltHouse(0, 0, 9, 9).empty()); // across the route
    CHECK(sample(world, id) != before);
}

TEST_CASE("Flow field: identical worlds read identical values", "[sim][group][flow]") {
    std::vector<std::uint32_t> samples[2];
    for (auto& values : samples) {
        World world = makeWorld();
        REQUIRE_FALSE(world.insertBuiltHouse(0, 0, 9, 9).empty());
        values = sample(world, orderedGroup(world));
    }
    CHECK(samples[0] == samples[1]);
}
