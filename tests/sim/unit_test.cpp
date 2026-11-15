#include "archive_helpers.hpp"
#include "unit_condition.hpp"

#include <kr/core/fixed.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_dat.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <utility>
#include <variant>
#include <vector>

using kr::core::ReadError;
using kr::sim::Direction;
using kr::sim::EntityId;
using kr::sim::Group;
using kr::sim::Passability;
using kr::sim::PassabilityCache;
using kr::sim::SetVertexHeight;
using kr::sim::Terrain;
using kr::sim::TilePos;
using kr::sim::Unit;
using kr::sim::UnitDefinitions;
using kr::sim::UnitOccupancy;
using kr::sim::UnitType;
using kr::sim::World;
using kr::sim::test::hashOfState;
using kr::sim::test::loadState;
using kr::sim::test::saveState;

namespace {

    constexpr UnitType kSerf{0};
    constexpr UnitType kMilitia{1};
    using Members = std::vector<World::MemberPlacement>;

    kr::data::UnitTypeDefinition unitType(std::uint8_t id, kr::data::UnitKind kind, std::uint8_t datRecord) {
        kr::data::UnitTypeDefinition type;
        type.id = id;
        type.key = "type_" + std::to_string(id);
        type.kind = kind;
        type.datRecord = datRecord;
        return type;
    }

    // Two types with distinct still frames and hit points.
    UnitDefinitions unitDefinitions() {
        UnitDefinitions definitions;
        definitions.types.types.push_back(unitType(0, kr::data::UnitKind::Citizen, 0));
        definitions.types.types.push_back(unitType(1, kr::data::UnitKind::Warrior, 1));
        definitions.types.types.back().groupType = kr::data::UnitGroupType::Melee;
        definitions.types.render.stillFrames = {10, 11, 12, 13, 14, 15, 16, 17};
        definitions.stats = {kr::data::UnitStats{.hitPoints = 4}, kr::data::UnitStats{.hitPoints = 7}};
        return definitions;
    }

    kr::sim::PassabilityRules passabilityRules() {
        const auto kinds =
            kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
        REQUIRE(kinds.ok());
        const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        return {kinds.table, objects};
    }

    // Storehouse plan: position (x, y) covers x-2..x, y-2..y.
    kr::data::HouseTypeTable houseTypes() {
        kr::data::HouseTypeTable table;
        kr::data::HousePlan plan{};
        for (std::size_t row = 1; row < 4; ++row) {
            for (std::size_t column = 0; column < 3; ++column) {
                plan[row][column] = kr::data::HousePlanTile::House;
            }
        }
        plan[3][1] = kr::data::HousePlanTile::Entrance;
        table.types.push_back(
            {.id = 0, .key = "store", .scriptId = 11, .plan = plan, .mine = kr::data::MineKind::None});
        return table;
    }

    constexpr std::uint64_t kSeed = 1; // a fixed match seed

    World makeWorld(UnitDefinitions definitions = unitDefinitions()) {
        return World(Terrain(10, 10), kSeed, houseTypes(), std::move(definitions), passabilityRules());
    }

    // A grouped and a lone unit, a tick in between.
    World sampleWorld() {
        World world = makeWorld();
        const Members members{{kMilitia, {2, 2}, 100}, {kMilitia, {3, 2}, 101}, {kMilitia, {2, 3}, 102}};
        REQUIRE_FALSE(world.insertGroup(7, Direction::SE, 9, members).empty());
        world.tick();
        REQUIRE_FALSE(world.insertUnit(kSerf, 1, {5, 5}, Direction::W, 200).empty());
        REQUIRE_FALSE(world.insertUnit(kSerf, kr::sim::kNatureOwner, {8, 1}, Direction::N, 300).empty());
        return world;
    }

    bool occupancyIsRebuild(const World& world) {
        UnitOccupancy rebuilt(world.terrain().width(), world.terrain().height());
        return rebuilt.rebuild(world.units()) && rebuilt == world.occupancy();
    }

    // Byte offset of the only occurrence of `pattern` in `bytes`.
    std::size_t uniqueOffset(const std::vector<std::byte>& bytes, const std::vector<std::byte>& pattern) {
        const auto found = std::ranges::search(bytes, pattern);
        REQUIRE(found.begin() != bytes.end());
        REQUIRE(std::ranges::search(found.end(), bytes.end(), pattern.begin(), pattern.end()).empty());
        return static_cast<std::size_t>(found.begin() - bytes.begin());
    }

    std::vector<std::byte> u8s(std::initializer_list<int> values) {
        std::vector<std::byte> result;
        for (const int value : values) {
            result.push_back(static_cast<std::byte>(value));
        }
        return result;
    }

}

TEST_CASE("insertUnit places a standing unit with its type's still frame and hit points",
          "[sim][world][unit]") {
    World world = makeWorld();
    const EntityId<Unit> id = world.insertUnit(kMilitia, 3, {4, 6}, Direction::S, 1500);
    REQUIRE_FALSE(id.empty());
    const Unit* unit = world.units().get(id);
    REQUIRE(unit != nullptr);
    CHECK(unit->type == kMilitia);
    CHECK(unit->owner == 3);
    CHECK(unit->tile == TilePos{4, 6});
    CHECK(unit->direction == Direction::S);
    CHECK(unit->animStep == 14);
    CHECK(unit->condition == 1500);
    CHECK(unit->hitPoints == 7);
    CHECK(unit->fishCount == 0);
    CHECK(unit->group.empty());
    CHECK(std::holds_alternative<kr::sim::StayAction>(unit->action));
    CHECK(std::holds_alternative<kr::sim::NoTask>(unit->task));
    CHECK(world.unitAt({4, 6}) == id);
    CHECK(world.unitAt({5, 6}).empty());
    CHECK(world.unitAt({-1, 0}).empty());
    CHECK(occupancyIsRebuild(world));

    const EntityId<Unit> animal = world.insertUnit(kSerf, kr::sim::kNatureOwner, {0, 0}, Direction::NE, 0);
    REQUIRE_FALSE(animal.empty());
    CHECK(world.units().get(animal)->animStep == 11);
    CHECK(world.units().get(animal)->hitPoints == 4);
}

TEST_CASE("insertUnit refuses an occupied or outside tile, an unknown type or owner, changing nothing",
          "[sim][world][unit]") {
    World world = makeWorld();
    REQUIRE_FALSE(world.insertUnit(kSerf, 0, {4, 4}, Direction::N, 0).empty());
    const auto before = saveState(world);
    const auto hashBefore = hashOfState(world);

    CHECK(world.insertUnit(kMilitia, 1, {4, 4}, Direction::S, 0).empty());
    CHECK(world.insertUnit(kSerf, 0, {10, 4}, Direction::N, 0).empty());
    CHECK(world.insertUnit(kSerf, 0, {4, -1}, Direction::N, 0).empty());
    CHECK(world.insertUnit(UnitType{2}, 0, {1, 1}, Direction::N, 0).empty());
    CHECK(world.insertUnit(kSerf, kr::sim::kMaxPlayers, {1, 1}, Direction::N, 0).empty());
    CHECK(World(Terrain(4, 4), kSeed).insertUnit(kSerf, 0, {1, 1}, Direction::N, 0).empty()); // no unit types

    CHECK(saveState(world) == before);
    CHECK(hashOfState(world) == hashBefore);
    CHECK(world.units().size() == 1);
    CHECK(occupancyIsRebuild(world));
}

TEST_CASE("insertGroup links the members in order; the first carries the flag", "[sim][world][unit][group]") {
    World world = makeWorld();
    const Members members{{kMilitia, {5, 5}, 10}, {kMilitia, {4, 5}, 11}, {kSerf, {6, 5}, 12}};
    const EntityId<Group> id = world.insertGroup(2, Direction::E, 3, members);
    REQUIRE_FALSE(id.empty());
    const Group* group = world.groups().get(id);
    REQUIRE(group != nullptr);
    CHECK(group->owner == 2);
    CHECK(group->direction == Direction::E);
    CHECK(group->unitsPerRow == 3);
    REQUIRE(group->members.size() == 3);
    CHECK(group->members[0] == world.unitAt({5, 5}));
    CHECK(group->members[1] == world.unitAt({4, 5}));
    CHECK(group->members[2] == world.unitAt({6, 5}));
    for (std::size_t i = 0; i < members.size(); ++i) {
        const Unit* unit = world.units().get(group->members[i]);
        REQUIRE(unit != nullptr);
        CHECK(unit->group == id);
        CHECK(unit->owner == 2);
        CHECK(unit->direction == Direction::E);
        CHECK(unit->animStep == 12);
        CHECK(unit->condition == members[i].condition);
    }
    CHECK(occupancyIsRebuild(world));
}

TEST_CASE("insertGroup is all or nothing", "[sim][world][unit][group]") {
    World world = makeWorld();
    REQUIRE_FALSE(world.insertUnit(kSerf, 0, {4, 4}, Direction::N, 0).empty());
    const auto before = saveState(world);

    // One member on an occupied tile, two on one tile, one outside, an unknown type.
    CHECK(
        world.insertGroup(1, Direction::N, 2, Members{{kMilitia, {3, 4}, 0}, {kMilitia, {4, 4}, 0}}).empty());
    CHECK(
        world.insertGroup(1, Direction::N, 2, Members{{kMilitia, {1, 1}, 0}, {kMilitia, {1, 1}, 0}}).empty());
    CHECK(world.insertGroup(1, Direction::N, 2, Members{{kMilitia, {1, 1}, 0}, {kMilitia, {1, 10}, 0}})
              .empty());
    CHECK(world.insertGroup(1, Direction::N, 2, Members{{kMilitia, {1, 1}, 0}, {UnitType{9}, {2, 1}, 0}})
              .empty());
    // Bad group parameters.
    CHECK(world.insertGroup(1, Direction::N, 0, Members{{kMilitia, {1, 1}, 0}}).empty());
    CHECK(world.insertGroup(1, Direction::N, 2, Members{}).empty());
    CHECK(world.insertGroup(kr::sim::kNatureOwner, Direction::N, 2, Members{{kMilitia, {1, 1}, 0}}).empty());

    CHECK(saveState(world) == before);
    CHECK(world.units().size() == 1);
    CHECK(world.groups().size() == 0);
    CHECK(occupancyIsRebuild(world));
}

TEST_CASE("A group placed before the first tick shows flag frame 1 after it", "[sim][world][group]") {
    World world = makeWorld();
    const EntityId<Group> id =
        world.insertGroup(0, Direction::S, 1, Members{{kMilitia, {3, 3}, kFedCondition}});
    REQUIRE_FALSE(id.empty());
    world.tick();
    CHECK(world.groups().get(id)->flagFrame(world.tickCount()) == 1);
    world.tick();
    CHECK(world.groups().get(id)->flagFrame(world.tickCount()) == 2);

    // A group placed later starts from its own tick.
    const EntityId<Group> later =
        world.insertGroup(0, Direction::S, 1, Members{{kMilitia, {6, 6}, kFedCondition}});
    world.tick();
    CHECK(world.groups().get(later)->flagFrame(world.tickCount()) == 1);
}

TEST_CASE("World save, load and hash keep units and groups", "[sim][world][unit][archive]") {
    const World original = sampleWorld();
    const auto bytes = saveState(original);
    CHECK(hashOfState(original) != hashOfState(makeWorld()));

    World loaded = makeWorld();
    REQUIRE(loadState(bytes, loaded) == ReadError::None);
    CHECK(saveState(loaded) == bytes);
    CHECK(hashOfState(loaded) == hashOfState(original));
    CHECK(loaded.units().size() == 5);
    CHECK(loaded.groups().size() == 1);
    CHECK(loaded.unitAt({5, 5}) == original.unitAt({5, 5}));
    CHECK(*loaded.units().get(loaded.unitAt({3, 2})) == *original.units().get(original.unitAt({3, 2})));
    CHECK(occupancyIsRebuild(loaded));
    CHECK(loaded.occupancy() == original.occupancy());

    // Units are in the hash.
    World same = sampleWorld();
    World other = sampleWorld();
    REQUIRE(hashOfState(same) == hashOfState(other));
    REQUIRE_FALSE(other.insertUnit(kSerf, 1, {0, 9}, Direction::N, 1).empty());
    CHECK(hashOfState(other) != hashOfState(same));
}

TEST_CASE("World load rejects broken unit references and keeps the world", "[sim][world][unit][archive]") {
    const World original = sampleWorld();
    const auto bytes = saveState(original);
    World target = makeWorld();
    const auto before = saveState(target);

    SECTION("unknown unit type") {
        UnitDefinitions serfOnly = unitDefinitions();
        serfOnly.types.types.pop_back();
        serfOnly.stats.pop_back();
        World narrow = makeWorld(std::move(serfOnly));
        const auto narrowBefore = saveState(narrow);
        CHECK(loadState(bytes, narrow) == ReadError::InvalidValue);
        CHECK(saveState(narrow) == narrowBefore);
    }
    SECTION("two units on one tile") {
        auto broken = bytes;
        // The serf at (5, 5): type, owner, x, y.
        const std::size_t at = uniqueOffset(broken, u8s({0, 1, 5, 0, 0, 0, 5, 0, 0, 0}));
        broken[at + 2] = std::byte{8}; // onto the animal at (8, 1), next tile too
        broken[at + 6] = std::byte{1};
        broken[at + 30] = std::byte{8};
        broken[at + 34] = std::byte{1};
        CHECK(loadState(broken, target) == ReadError::InvalidValue);
    }
    SECTION("unit outside the map") {
        auto broken = bytes;
        const std::size_t at = uniqueOffset(broken, u8s({0, 1, 5, 0, 0, 0, 5, 0, 0, 0}));
        broken[at + 2] = std::byte{10};
        broken[at + 30] = std::byte{10};
        CHECK(loadState(broken, target) == ReadError::InvalidValue);
    }
    SECTION("group member that does not point back") {
        auto broken = bytes;
        // The group: owner 7, SE, 9 per row, bornTick 0, 3 members, then member 0 = slot 0, generation 1.
        const std::size_t at =
            uniqueOffset(broken, u8s({7, 3, 9, 0, 0, 0, 0, 3, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0}));
        broken[at + 11] = std::byte{3}; // slot 3: the lone serf
        CHECK(loadState(broken, target) == ReadError::InvalidValue);
    }
    SECTION("member listed twice") {
        auto broken = bytes;
        const std::size_t at =
            uniqueOffset(broken, u8s({7, 3, 9, 0, 0, 0, 0, 3, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0}));
        broken[at + 19] = std::byte{0}; // member 1 = slot 0 again
        CHECK(loadState(broken, target) == ReadError::InvalidValue);
    }
    // Unit record: type, owner, x (4), y (4), direction, animStep (4), condition (4), hit points (2), fish
    // count, then group slot (4) at +22 and group generation (4) at +26, next x (4) at +30 and y (4) at +34.
    SECTION("unit naming a group that does not list it") {
        auto broken = bytes;
        const std::size_t at = uniqueOffset(broken, u8s({0, 1, 5, 0, 0, 0, 5, 0, 0, 0}));
        REQUIRE(broken[at + 26] == std::byte{0});
        broken[at + 26] = std::byte{1}; // the lone serf now names group {slot 0, generation 1}
        CHECK(loadState(broken, target) == ReadError::InvalidValue);
    }
    SECTION("member naming a stale generation of its group") {
        auto broken = bytes;
        // The member at (3, 2): militia, owner 7.
        const std::size_t at = uniqueOffset(broken, u8s({1, 7, 3, 0, 0, 0, 2, 0, 0, 0}));
        REQUIRE(broken[at + 26] == std::byte{1});
        broken[at + 26] = std::byte{2};
        CHECK(loadState(broken, target) == ReadError::InvalidValue);
    }
    CHECK(saveState(target) == before);
}

TEST_CASE("The passability cache follows houses and terrain edits", "[sim][world][passability]") {
    World world = makeWorld();
    const auto matchesRebuild = [&world] {
        PassabilityCache rebuilt;
        rebuilt.rebuild(world.terrain(), passabilityRules());
        for (std::int32_t y = 0; y < 10; ++y) {
            for (std::int32_t x = 0; x < 10; ++x) {
                if (rebuilt.flagsAt(x, y) != world.passability().flagsAt(x, y) ||
                    rebuilt.walkConnectAt(x, y, Passability::Walk) !=
                        world.passability().walkConnectAt(x, y, Passability::Walk)) {
                    return false;
                }
            }
        }
        return true;
    };
    CHECK(world.passability().passable(4, 4, Passability::Walk));

    REQUIRE_FALSE(world.insertBuiltHouse(0, 0, 5, 5).empty());
    CHECK_FALSE(world.passability().passable(4, 4, Passability::Walk));
    CHECK(world.passability().passable(6, 6, Passability::Walk));
    CHECK(matchesRebuild());

    world.enqueue(SetVertexHeight{.x = 8, .y = 8, .height = 255});
    world.tick();
    CHECK_FALSE(world.passability().passable(7, 7, Passability::Walk));
    CHECK(matchesRebuild());
}

TEST_CASE("Inserted units enter the snapshot flagged kNoInterpolate", "[sim][world][unit][snapshot]") {
    World world = makeWorld();
    const EntityId<Unit> id = world.insertUnit(kMilitia, 4, {2, 7}, Direction::NW, kFedCondition);
    REQUIRE_FALSE(id.empty());

    const kr::sim::UnitSnapshot& current = world.unitSnapshot().current;
    REQUIRE(current.size() > id.slot);
    CHECK(current.generation[id.slot] == id.generation);
    CHECK(current.flags[id.slot] == kr::sim::kNoInterpolate);
    CHECK(current.posX[id.slot] == kr::core::Fixed::fromInt(2).raw());
    CHECK(current.posY[id.slot] == kr::core::Fixed::fromInt(7).raw());
    CHECK(current.direction[id.slot] == Direction::NW);
    CHECK(current.animId[id.slot] == kr::data::UnitAction::Walk);
    CHECK(current.animStep[id.slot] == 17);
    CHECK(current.owner[id.slot] == 4);

    world.tick();
    const kr::sim::UnitSnapshotView view = world.unitSnapshot();
    CHECK(view.previous.generation[id.slot] == id.generation);
    CHECK(view.previous.flags[id.slot] == kr::sim::kNoInterpolate);
    CHECK(view.current.generation[id.slot] == id.generation);
    CHECK(view.current.flags[id.slot] == 0);

    // A loaded world starts without interpolation.
    World loaded = makeWorld();
    REQUIRE(loadState(saveState(world), loaded) == ReadError::None);
    CHECK(loaded.unitSnapshot().current.generation[id.slot] == id.generation);
    CHECK(loaded.unitSnapshot().current.flags[id.slot] == kr::sim::kNoInterpolate);
    CHECK(loaded.unitSnapshot().previous.size() == loaded.unitSnapshot().current.size());
    CHECK(loaded.unitSnapshot().previous.generation[id.slot] == 0);
}

TEST_CASE("The previous snapshot always covers every slot of the current one",
          "[sim][world][unit][snapshot]") {
    World world = makeWorld();
    world.tick();
    const EntityId<Unit> id = world.insertUnit(kSerf, 0, {1, 1}, Direction::N, kFedCondition);
    REQUIRE(id.slot == 0);
    const kr::sim::UnitSnapshotView view = world.unitSnapshot();
    REQUIRE(view.current.size() == 1);
    REQUIRE(view.previous.size() == view.current.size());
    CHECK(view.previous.generation[0] == 0);
    CHECK(view.previous.flags[0] == kr::sim::kNoInterpolate);

    // Same after a group grows the pool by several slots within a tick's gap.
    REQUIRE_FALSE(
        world
            .insertGroup(0, Direction::N, 2,
                         Members{{kMilitia, {3, 3}, kFedCondition}, {kMilitia, {4, 3}, kFedCondition}})
            .empty());
    CHECK(world.unitSnapshot().previous.size() == world.unitSnapshot().current.size());
    world.tick();
    CHECK(world.unitSnapshot().previous.size() == world.unitSnapshot().current.size());
}

TEST_CASE("makeUnitDefinitions takes each type's stats from its unit.dat record", "[sim][unit]") {
    kr::data::UnitDatFile dat;
    dat.records.resize(3);
    dat.records[1].stats.hitPoints = 9;
    dat.records[2].stats.hitPoints = 5;
    kr::data::UnitTypeTable table;
    table.types.push_back(unitType(0, kr::data::UnitKind::Citizen, 2));
    table.types.push_back(unitType(1, kr::data::UnitKind::Citizen, 1));
    table.types.push_back(unitType(2, kr::data::UnitKind::Citizen, 30));
    const UnitDefinitions definitions = kr::sim::makeUnitDefinitions(table, dat, {});
    REQUIRE(definitions.stats.size() == 3);
    CHECK(definitions.stats[0].hitPoints == 5);
    CHECK(definitions.stats[1].hitPoints == 9);
    CHECK(definitions.stats[2].hitPoints == 0);
    CHECK(definitions.knows(UnitType{2}));
    CHECK_FALSE(definitions.knows(UnitType{3}));
}

TEST_CASE("Stay action fields are saved and hashed with the unit", "[sim][unit][archive]") {
    Unit unit;
    unit.tile = {3, 4};
    unit.action = kr::sim::StayAction{
        .ticksLeft = 0x1234, .locked = true, .anim = kr::data::UnitAction::Die, .animate = true};
    const auto bytes = saveState(unit);
    // Last in the record: action index 0, ticksLeft (u16), locked, anim (u8), animate, task index 0, then
    // hpRegenFrom (u32), lastShotTick (u32), home (two u32), insideHouse, thought, insideOf (two u32) and
    // conditionPhase, joinsGroupOnExit, equippedIn (two u32), foodRequested, deliveryHold.
    REQUIRE(bytes.size() >= 45);
    CHECK(std::vector<std::byte>(bytes.end() - 45, bytes.end()) ==
          u8s({0, 0x34, 0x12, 1, 3, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
               0, 0,    0,    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}));

    Unit loaded;
    REQUIRE(loadState(bytes, loaded) == ReadError::None);
    CHECK(loaded == unit);

    Unit unlocked = unit;
    std::get<kr::sim::StayAction>(unlocked.action).locked = false;
    CHECK(hashOfState(unlocked) != hashOfState(unit));
    Unit shorter = unit;
    std::get<kr::sim::StayAction>(shorter.action).ticksLeft = 0x1233;
    CHECK(hashOfState(shorter) != hashOfState(unit));
    Unit still = unit;
    std::get<kr::sim::StayAction>(still.action).animate = false;
    CHECK(hashOfState(still) != hashOfState(unit));
    // B6: an equipped warrior's pending group survives a save.
    Unit joining = unit;
    joining.joinsGroupOnExit = true;
    CHECK(hashOfState(joining) != hashOfState(unit));
    Unit joiningLoaded;
    REQUIRE(loadState(saveState(joining), joiningLoaded) == ReadError::None);
    CHECK(joiningLoaded.joinsGroupOnExit);

    // A placed unit stays without a time limit, can be pushed and holds its walk frame.
    CHECK(kr::sim::StayAction{} ==
          kr::sim::StayAction{
              .ticksLeft = 0, .locked = false, .anim = kr::data::UnitAction::Walk, .animate = false});
}
