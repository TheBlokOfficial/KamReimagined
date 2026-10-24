#include <kr/core/archive.hpp>
#include <kr/core/binary_stream.hpp>
#include <kr/core/state_hasher.hpp>
#include <kr/data/json.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/movement_rules.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_save.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

using kr::core::ReadError;
using kr::sim::Direction;
using kr::sim::EntityId;
using kr::sim::Group;
using kr::sim::MemberOrderTask;
using kr::sim::MovementMode;
using kr::sim::OrderSource;
using kr::sim::Terrain;
using kr::sim::TilePos;
using kr::sim::UnitType;
using kr::sim::World;

namespace {

    using Bytes = std::vector<std::byte>;

    constexpr UnitType kSoldier{0};
    constexpr std::uint64_t kSeed = 5; // a fixed match seed

    kr::data::MovementRules shippedRules() {
        const auto read = kr::data::readMovementRules(KR_UNITS_ASSETS_DIR "/movement.json");
        INFO(read.error.toString());
        REQUIRE(read.ok());
        return read.rules;
    }

    kr::sim::UnitDefinitions unitDefinitions(const kr::data::MovementRules& movement) {
        kr::sim::UnitDefinitions definitions;
        kr::data::UnitTypeDefinition soldier;
        soldier.key = "soldier";
        definitions.types.types.push_back(soldier);
        definitions.types.render.stillFrames = {10, 11, 12, 13, 14, 15, 16, 17};
        definitions.stats.resize(1);
        definitions.stepTicks = {{10, 14, 7, 9}};
        definitions.pathCost = movement.pathCost;
        definitions.walk = movement.walk;
        definitions.group = movement.group;
        definitions.interaction = movement.interaction;
        definitions.outOfTheWay = movement.outOfTheWay;
        definitions.jam = movement.jam;
        definitions.alternative = movement.alternative;
        definitions.flow = movement.flow;
        return definitions;
    }

    kr::sim::PassabilityRules passabilityRules() {
        const auto kinds =
            kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
        REQUIRE(kinds.ok());
        const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        return {kinds.table, objects};
    }

    World makeWorld(MovementMode mode, const kr::data::MovementRules& movement = shippedRules()) {
        return World(Terrain(16, 16), kSeed, {}, unitDefinitions(movement), passabilityRules(), mode);
    }

    std::uint64_t stateHash(const World& world) {
        kr::core::StateHasher hasher;
        world.hashState(hasher);
        return hasher.value();
    }

    // What `T::visit` writes for `value`, as it appears inside a world save.
    template <class T> Bytes recordOf(const T& value) {
        kr::core::BinaryWriter writer;
        kr::core::SaveArchive archive(writer);
        T::visit(archive, value);
        return writer.takeBuffer();
    }

    // Replaces the one occurrence of `from` in `bytes` with `to`.
    void splice(Bytes& bytes, const Bytes& from, const Bytes& to) {
        const auto at = std::ranges::search(bytes, from).begin();
        REQUIRE(at != bytes.end());
        REQUIRE(std::ranges::search(at + 1, bytes.end(), from.begin(), from.end()).empty());
        const auto offset = at - bytes.begin();
        bytes.erase(at, at + static_cast<std::ptrdiff_t>(from.size()));
        bytes.insert(bytes.begin() + offset, to.begin(), to.end());
    }

    // movement.json with `key` removed from the `flow` section.
    std::string withoutFlowKey(std::string_view key) {
        auto text = kr::data::readTextFile(KR_UNITS_ASSETS_DIR "/movement.json");
        REQUIRE(text);
        const std::size_t section = text->find("\"flow\"");
        REQUIRE(section != std::string::npos);
        const std::size_t at = text->find("\"" + std::string(key) + "\"", section);
        const std::size_t close = text->find('}', section);
        REQUIRE(at < close);
        const std::size_t comma = text->find(',', at);
        if (comma < close) {
            text->erase(at, comma + 1 - at);
        } else {
            const std::size_t before = text->rfind(',', at);
            text->erase(before, close - before);
        }
        return *text;
    }

}

TEST_CASE("Flow: groupRules takes orderDoneEvery from `flow` and leaves the alternative off",
          "[sim][group][flow]") {
    kr::data::MovementRules movement = shippedRules();
    movement.flow.orderDoneEvery = 5; // differs from `group` and `alternative`
    const kr::sim::EffectiveGroupRules flow = makeWorld(MovementMode::Flow, movement).groupRules();
    CHECK(flow.group.orderDoneEvery == 5);
    CHECK(flow.group.turnStay == movement.group.turnStay);
    CHECK(flow.flow.stallTicks == movement.flow.stallTicks);
    CHECK(flow.alternative.orderDoneEvery == 0);
    CHECK_FALSE(flow.alternative.swapStanding);
    CHECK_FALSE(flow.alternative.shieldLeader);
    CHECK_FALSE(flow.alternative.rowDepart);
    CHECK_FALSE(flow.alternative.lanes);
    CHECK_FALSE(flow.alternative.inexactTargets);
    CHECK_FALSE(flow.alternative.leaderFinish);

    for (const MovementMode mode : {MovementMode::Standard, MovementMode::Alternative}) {
        const kr::sim::EffectiveGroupRules other = makeWorld(mode, movement).groupRules();
        CHECK(other.group.orderDoneEvery != 5);
        CHECK(other.flow.orderDoneEvery == 0);
        CHECK(other.flow.stallTicks == 0);
    }
}

TEST_CASE("Flow: the mode and the flow state replay after a save and a load", "[sim][save][flow]") {
    World world = makeWorld(MovementMode::Flow);
    const std::vector<World::MemberPlacement> members{
        {kSoldier, {7, 12}, 100}, {kSoldier, {8, 12}, 101}, {kSoldier, {9, 12}, 102}};
    const EntityId<Group> id = world.insertGroup(0, Direction::N, 3, members);
    REQUIRE_FALSE(id.empty());
    REQUIRE(world.orderGroupWalk(id, {8, 4}, Direction::N, OrderSource::Player));
    world.tick();

    // The order fills the route; the rest stays neutral until the flow phases fill it, set here through
    // the save.
    const Group& group = *world.groups().get(id);
    CHECK_FALSE(group.flowRoute.empty());
    const auto* task = std::get_if<MemberOrderTask>(&world.units().get(group.members[1])->task);
    REQUIRE(task != nullptr);
    CHECK(task->detourRoute.empty());
    Group flowGroup = group;
    flowGroup.flowRoute = {{8, 11}, {8, 10}, {8, 9}};
    flowGroup.flowBestPotential = 0x1'0000'0007ULL;
    flowGroup.flowBestTick = 1;
    MemberOrderTask flowTask = *task;
    flowTask.progressTick = 1;
    flowTask.lastEnteredTile = {8, 11};
    flowTask.lastEnteredTick = 1;
    flowTask.detourBlock = {9, 10};
    flowTask.detourRoute = {{9, 11}, {10, 10}};
    flowTask.detourEndTick = 31;
    const Bytes original = kr::sim::saveWorld(world);
    Bytes bytes = original;
    splice(bytes, recordOf(group), recordOf(flowGroup));
    splice(bytes, recordOf(*task), recordOf(flowTask));

    World loaded = makeWorld(MovementMode::Standard);
    REQUIRE(kr::sim::loadWorld(bytes, loaded) == ReadError::None);
    CHECK(loaded.movementMode() == MovementMode::Flow);
    const Group& loadedGroup = *loaded.groups().get(id);
    CHECK(loadedGroup == flowGroup);
    CHECK(std::get<MemberOrderTask>(loaded.units().get(loadedGroup.members[1])->task) == flowTask);
    CHECK(kr::sim::saveWorld(loaded) == bytes);
    CHECK(stateHash(loaded) != stateHash(world));

    World again = makeWorld(MovementMode::Standard);
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(loaded), again) == ReadError::None);
    CHECK(stateHash(again) == stateHash(loaded));
    for (int tick = 0; tick < 40; ++tick) {
        loaded.tick();
        again.tick();
    }
    CHECK(stateHash(again) == stateHash(loaded));

    // A flow tile off the map is rejected and leaves the target unchanged, whichever field holds it.
    MemberOrderTask offRoute = flowTask;
    offRoute.detourRoute.push_back({16, 10});
    MemberOrderTask offEntered = flowTask;
    offEntered.lastEnteredTile = {16, 10};
    MemberOrderTask offBlock = flowTask;
    offBlock.detourBlock = {10, 16};
    for (const MemberOrderTask& bad : {offRoute, offEntered, offBlock}) {
        Bytes offMap = original;
        splice(offMap, recordOf(*task), recordOf(bad));
        World target = makeWorld(MovementMode::Standard);
        const std::uint64_t before = stateHash(target);
        CHECK(kr::sim::loadWorld(offMap, target) == ReadError::InvalidValue);
        CHECK(stateHash(target) == before);
    }

    // The start rectangle's corners are on the map too: the corridor adds one to the far corner.
    Group offStartMax = flowGroup;
    offStartMax.flowStartMax = {std::numeric_limits<std::int32_t>::max(), 10};
    Group offStartMin = flowGroup;
    offStartMin.flowStartMin = {-1, 10};
    for (const Group& bad : {offStartMax, offStartMin}) {
        Bytes offMap = original;
        splice(offMap, recordOf(group), recordOf(bad));
        World target = makeWorld(MovementMode::Standard);
        const std::uint64_t before = stateHash(target);
        CHECK(kr::sim::loadWorld(offMap, target) == ReadError::InvalidValue);
        CHECK(stateHash(target) == before);
    }
}

TEST_CASE("Flow: every key of `flow` in movement.json is required", "[data][movement][flow]") {
    for (const std::string_view key :
         {"orderDoneEvery", "corridorHalfWidth", "formationMargin", "noReturnTicks", "strangerWaitTicks",
          "detourCommitTicks", "detourNodeLimit", "stallTicks"}) {
        INFO("key " << key);
        const auto result = kr::data::parseMovementRules(withoutFlowKey(key));
        REQUIRE_FALSE(result.ok());
        CHECK(result.error.message == "missing key '" + std::string(key) + "'");
    }
}

TEST_CASE("Flow2: runs the flow rules and path, and replays after a save and a load", "[sim][save][flow]") {
    kr::data::MovementRules movement = shippedRules();
    movement.flow.orderDoneEvery = 5;
    CHECK(makeWorld(MovementMode::Flow2, movement).groupRules().group.orderDoneEvery == 5);

    World world = makeWorld(MovementMode::Flow2);
    const std::vector<World::MemberPlacement> members{
        {kSoldier, {8, 10}, 100}, {kSoldier, {8, 11}, 101}, {kSoldier, {8, 12}, 102}};
    const EntityId<Group> id = world.insertGroup(0, Direction::N, 1, members);
    REQUIRE_FALSE(id.empty());
    const EntityId<kr::sim::Unit> front = world.groups().get(id)->members[1];
    REQUIRE(world.orderGroupWalk(id, {8, 4}, Direction::N, OrderSource::Player));
    world.tick();
    const Group& group = *world.groups().get(id);
    CHECK_FALSE(group.flowRoute.empty());
    // A column, two slots in depth: the squared cost sends the front member to the farther slot, so it
    // does not stop in the way of the one behind.
    CHECK(group.members[1] == front);

    World loaded = makeWorld(MovementMode::Standard);
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(world), loaded) == ReadError::None);
    CHECK(loaded.movementMode() == MovementMode::Flow2);
    CHECK(stateHash(loaded) == stateHash(world));
    for (int tick = 0; tick < 40; ++tick) {
        loaded.tick();
        world.tick();
    }
    CHECK(stateHash(loaded) == stateHash(world));
}
