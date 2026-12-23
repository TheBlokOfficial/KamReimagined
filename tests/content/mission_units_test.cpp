#include "populate_failures_string.hpp"

#include <kr/content/original_map.hpp>
#include <kr/core/state_hasher.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/kam_tiles.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/map_file.hpp>
#include <kr/data/map_object_rules.hpp>
#include <kr/data/mission_script.hpp>
#include <kr/data/movement_rules.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/terrain_transitions.hpp>
#include <kr/data/unit_dat.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/data/work_plans.hpp>
#include <kr/sim/passability.hpp>
#include <kr/sim/placement.hpp>
#include <kr/sim/terrain_kind.hpp>
#include <kr/sim/unit.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace fs = std::filesystem;

using kr::content::MissionUnit;
using kr::content::OriginalMapResult;
using kr::sim::Direction;
using kr::sim::TilePos;
using kr::sim::UnitType;

namespace {

    constexpr std::uint64_t kSeed = 1;        // a fixed match seed
    constexpr std::uint16_t kWaterTile = 192; // water, not walkable
    constexpr std::uint16_t kCornTile = 60;   // corn field

    // SET_UNIT ids and the type ids units.json gives them.
    constexpr UnitType kSerf{0};
    constexpr UnitType kMilitia{14};
    constexpr UnitType kWolf{28};
    constexpr UnitType kFish{29};

    const kr::data::TerrainKindTable& kindTable() {
        static const kr::data::TerrainKindTable table = [] {
            auto read = kr::data::readTerrainKinds(KR_TERRAIN_KINDS_PATH);
            REQUIRE(read.ok());
            return std::move(read.table);
        }();
        return table;
    }

    const kr::data::TerrainTransitions& transitions() {
        static const kr::data::TerrainTransitions loaded = [] {
            auto read = kr::data::readTerrainTransitions(KR_TERRAIN_TRANSITIONS_PATH, kindTable());
            REQUIRE(read.ok());
            return std::move(read.transitions);
        }();
        return loaded;
    }

    const kr::data::MapObjectRuleTable& objectRules() {
        static const kr::data::MapObjectRuleTable table = [] {
            auto read = kr::data::readMapObjectRules(KR_OBJECTS_ASSETS_DIR "/map_objects.json");
            REQUIRE(read.ok());
            return std::move(read.table);
        }();
        return table;
    }

    const kr::data::HouseTypeTable& houseTypes() {
        static const kr::data::HouseTypeTable table = [] {
            auto read = kr::data::readHouseTypes(KR_HOUSES_ASSETS_DIR "/houses.json");
            REQUIRE(read.ok());
            return std::move(read.table);
        }();
        return table;
    }

    const kr::data::UnitTypeTable& unitTypes() {
        static const kr::data::UnitTypeTable table = [] {
            auto read = kr::data::readUnitTypes(KR_UNITS_ASSETS_DIR "/units.json");
            REQUIRE(read.ok());
            return std::move(read.table);
        }();
        return table;
    }

    // Without unit.dat: every type has zero stats, enough for placement.
    const kr::sim::UnitDefinitions& unitDefinitions() {
        static const kr::sim::UnitDefinitions definitions =
            kr::sim::makeUnitDefinitions(unitTypes(), kr::data::UnitDatFile{}, {});
        return definitions;
    }

    // The house economy as far as populateWorld reads it: the resident of a house whose houses.json worker
    // has no post (the barracks' recruit), so ADD_UNIT_TO_LAST recruits have a type to be placed as.
    const std::vector<kr::data::HouseEconomy>& residentEconomy() {
        static const std::vector<kr::data::HouseEconomy> economy = [] {
            std::vector<kr::data::HouseEconomy> list(houseTypes().types.size());
            for (const auto& type : houseTypes().types) {
                if (!type.worker.empty() && !type.workerPost) {
                    const auto unit = unitTypes().idOfKey(type.worker);
                    REQUIRE(unit.has_value());
                    list[type.id].resident = static_cast<std::uint8_t>(*unit);
                }
            }
            return list;
        }();
        return economy;
    }

    // Synthetic tiles.json: every tile walkable soil grass, kWaterTile water only, kCornTile corn.
    const std::vector<kr::data::TileDefinition>& tileDefinitions() {
        static const std::vector<kr::data::TileDefinition> tiles = [] {
            std::vector<kr::data::TileDefinition> list(256);
            for (std::size_t id = 0; id < list.size(); ++id) {
                list[id].id = static_cast<std::uint16_t>(id);
                list[id].walkable = true;
                list[id].roadable = true;
                list[id].soil = true;
                list[id].cornerKinds.fill(static_cast<std::uint8_t>(kr::sim::TerrainKind::Grass));
            }
            list[kWaterTile].walkable = false;
            list[kWaterTile].soil = false;
            list[kWaterTile].water = true;
            list[kCornTile].corn = true;
            return list;
        }();
        return tiles;
    }

    const std::array<kr::data::MapElement, kr::data::kMapElementCount>& mapElements() {
        static const std::array<kr::data::MapElement, kr::data::kMapElementCount> elements{};
        return elements;
    }

    // edge x edge flat grass tiles, base tile 0 without layers, no objects.
    kr::data::MapFile flatMap(std::int32_t edge = 10) {
        kr::data::MapFile map;
        map.format = kr::data::MapFormat::Remake;
        map.revision = 16000;
        map.verticesX = edge + 1;
        map.verticesY = edge + 1;
        map.tiles.resize(static_cast<std::size_t>((edge + 1) * (edge + 1)));
        map.vertexKinds.assign(map.tiles.size(), static_cast<std::uint8_t>(kr::sim::TerrainKind::Grass));
        return map;
    }

    void setTile(kr::data::MapFile& map, std::int32_t x, std::int32_t y, std::uint16_t tile) {
        map.tiles[static_cast<std::size_t>(y * map.verticesX + x)].terrain = tile;
    }

    OriginalMapResult load(const kr::data::MapFile& map, std::string_view text) {
        const kr::content::MissionTerrainRules rules{objectRules(), kindTable(),       tileDefinitions(),
                                                     mapElements(), houseTypes(),      {},
                                                     nullptr,       &unitDefinitions()};
        auto result = kr::content::loadOriginalMap(
            map, transitions(), {.encoded = false, .commands = kr::data::tokenizeMission(text)}, rules);
        INFO(result.error);
        REQUIRE(result.ok());
        return result;
    }

    // The loaded map in a World, as the game builds it; every house, unit and group must go in.
    kr::sim::World populate(const OriginalMapResult& result) {
        kr::sim::World world(result.map->terrain, kSeed, houseTypes(), unitDefinitions(),
                             kr::sim::PassabilityRules(kindTable(), mapElements()));
        CHECK(kr::content::populateWorld(world, *result.map) == kr::content::PopulateFailures{});
        return world;
    }

    std::vector<TilePos> tilesOf(const std::vector<MissionUnit>& units) {
        std::vector<TilePos> tiles;
        for (const MissionUnit& unit : units) {
            tiles.push_back(unit.tile);
        }
        return tiles;
    }

    std::vector<TilePos> memberTiles(const kr::content::MissionGroup& group) {
        std::vector<TilePos> tiles;
        for (const auto& member : group.members) {
            tiles.push_back(member.tile);
        }
        return tiles;
    }

    const kr::data::MovementRules& movementRules() {
        static const kr::data::MovementRules rules = [] {
            const auto read = kr::data::readMovementRules(KR_UNITS_ASSETS_DIR "/movement.json");
            REQUIRE(read.ok());
            return read.rules;
        }();
        return rules;
    }

    // `definitions` with movement.json's rules, as the game builds them.
    kr::sim::UnitDefinitions withMovement(kr::sim::UnitDefinitions definitions) {
        definitions.animal = movementRules().animal;
        definitions.pathCost = movementRules().pathCost;
        definitions.walk = movementRules().walk;
        definitions.group = movementRules().group;
        definitions.interaction = movementRules().interaction;
        definitions.outOfTheWay = movementRules().outOfTheWay;
        definitions.jam = movementRules().jam;
        return definitions;
    }

    // unitDefinitions() where militia walk at speed 24 (10 ticks a straight step, 14 a diagonal one).
    const kr::sim::UnitDefinitions& walkingDefinitions() {
        static const kr::sim::UnitDefinitions definitions = [] {
            kr::sim::UnitDefinitions walking = withMovement(unitDefinitions());
            walking.stepTicks.resize(walking.types.types.size());
            walking.stepTicks[static_cast<std::size_t>(kMilitia)] =
                kr::data::stepTicksOf(movementRules().speed, 24);
            return walking;
        }();
        return definitions;
    }

    std::string repeat(std::string_view command, std::size_t times) {
        std::string text;
        for (std::size_t i = 0; i < times; ++i) {
            text += command;
        }
        return text;
    }

}

TEST_CASE("SET_UNIT takes the next free tile of the spiral", "[game][mission][units]") {
    const auto result = load(flatMap(), "!SET_CURR_PLAYER 3" + repeat(" !SET_UNIT 0 5 5", 3));
    REQUIRE(result.map->units.size() == 3);
    CHECK(tilesOf(result.map->units) == std::vector<TilePos>{{5, 5}, {5, 4}, {6, 4}});
    for (const MissionUnit& unit : result.map->units) {
        CHECK(unit.type == kSerf);
        CHECK(unit.owner == 3);
        CHECK(unit.direction == Direction::S);
    }
    CHECK(result.mission.units == 3);
    CHECK(result.mission.warnings.empty());
    const kr::sim::World world = populate(result);
    CHECK(world.units().size() == 3);
}

TEST_CASE("A second group at the same origin steps around the first", "[game][mission][units]") {
    const auto result = load(flatMap(), "!SET_CURR_PLAYER 0 !SET_GROUP 14 5 5 0 3 3 !SET_GROUP 14 5 5 0 3 3");
    REQUIRE(result.map->groups.size() == 2);
    CHECK(memberTiles(result.map->groups[0]) == std::vector<TilePos>{{5, 5}, {4, 5}, {6, 5}});
    CHECK(memberTiles(result.map->groups[1]) == std::vector<TilePos>{{5, 4}, {4, 4}, {6, 4}});
    CHECK(result.mission.groups == 2);
    CHECK(result.mission.units == 6);
    const kr::sim::World world = populate(result);
    CHECK(world.groups().size() == 2);
    CHECK(world.units().size() == 6);
}

TEST_CASE("populateWorld gives units their slots in file order across SET_GROUP and SET_UNIT",
          "[game][mission][units]") {
    // Slot order is the draw order of equal sort keys, so a later SET_UNIT must not overtake a group.
    const auto result =
        load(flatMap(), "!SET_CURR_PLAYER 0 !SET_GROUP 14 5 5 0 2 2 !SET_UNIT 0 2 2 !SET_GROUP 14 8 8 0 1 1");
    REQUIRE(result.map->groups.size() == 2);
    REQUIRE(result.map->units.size() == 1);
    const kr::sim::World world = populate(result);
    const auto slotAt = [&world](TilePos tile) { return world.unitAt(tile).slot; };
    const auto& first = world.groups().get(world.groups().idAt(0))->members;
    REQUIRE(first.size() == 2);
    CHECK(first[0].slot == 0);
    CHECK(first[1].slot == 1);
    CHECK(slotAt({2, 2}) == 2);
    CHECK(slotAt({8, 8}) == 3);
}

TEST_CASE("A unit stays in the WalkConnect area of the tile it asked for", "[game][mission][units]") {
    // Water columns 3 and 5 leave column 4 a strip of its own; the spiral reaches 8 of its tiles.
    kr::data::MapFile map = flatMap();
    for (std::int32_t y = 0; y <= 10; ++y) {
        setTile(map, 3, y, kWaterTile);
        setTile(map, 5, y, kWaterTile);
    }
    const auto result = load(map, "!SET_CURR_PLAYER 0" + repeat(" !SET_UNIT 0 4 5", 9));
    CHECK(result.map->units.size() == 8);
    CHECK(std::ranges::all_of(result.map->units, [](const MissionUnit& u) { return u.tile.x == 4; }));
    CHECK(result.mission.unitsRejected == 1);
    CHECK(result.mission.warnings.size() == 1);
    populate(result);
}

TEST_CASE("Fish need water of the asked tile's area", "[game][mission][units]") {
    kr::data::MapFile map = flatMap();
    for (std::int32_t y = 6; y <= 9; ++y) {
        for (std::int32_t x = 6; x <= 9; ++x) {
            setTile(map, x, y, kWaterTile);
        }
    }
    // No player needed for animals. On land the asked tile has a walk area no water tile shares.
    const auto result =
        load(map, "!SET_UNIT 25 2 2 !SET_UNIT 25 7 7 !SET_UNIT 25 8 8 40 !SET_UNIT 25 6 9 300");
    REQUIRE(result.map->units.size() == 3);
    CHECK(result.mission.unitsRejected == 1);
    CHECK(tilesOf(result.map->units) == std::vector<TilePos>{{7, 7}, {8, 8}, {6, 9}});
    CHECK(result.map->units[0].fishCount == 10);
    CHECK(result.map->units[1].fishCount == 40);
    CHECK(result.map->units[2].fishCount == 10);
    for (const MissionUnit& unit : result.map->units) {
        CHECK(unit.type == kFish);
        CHECK(unit.owner == kr::sim::kNatureOwner);
    }
    CHECK(result.mission.animals == 3);
    // The shoal size goes into World.
    const kr::sim::World world = populate(result);
    CHECK(world.units().get(world.unitAt({7, 7}))->fishCount == 10);
    CHECK(world.units().get(world.unitAt({8, 8}))->fishCount == 40);
}

TEST_CASE("51 taken tiles leave the next unit out and the mission goes on", "[game][mission][units]") {
    const auto result =
        load(flatMap(), "!SET_CURR_PLAYER 0" + repeat(" !SET_UNIT 0 5 5", 52) + " !SET_UNIT 0 0 9");
    CHECK(result.map->units.size() == 52);
    CHECK(result.mission.unitsRejected == 1);
    CHECK(result.map->units.back().tile == TilePos{0, 9});
    populate(result);
}

TEST_CASE("A unit placed before a house rejects it, one placed after steps aside", "[game][mission][units]") {
    // Storehouse at 4 5: plan x 2..4, y 3..5.
    const auto before = load(flatMap(), "!SET_CURR_PLAYER 0 !SET_UNIT 0 3 4 !SET_HOUSE 11 4 5");
    CHECK(before.map->houses.empty());
    CHECK(before.mission.housesRejected == 1);
    CHECK(before.mission.housesRejectedByUnits == 1);
    CHECK(before.mission.warnings.size() == 1);

    const auto animal = load(flatMap(), "!SET_UNIT 24 3 4 !SET_CURR_PLAYER 0 !SET_HOUSE 11 4 5");
    REQUIRE(animal.map->units.size() == 1);
    CHECK(animal.map->units[0].type == kWolf);
    CHECK(animal.mission.housesRejectedByUnits == 1);

    const auto after = load(flatMap(), "!SET_CURR_PLAYER 0 !SET_HOUSE 11 4 5 !SET_UNIT 0 3 4");
    REQUIRE(after.map->houses.size() == 1);
    REQUIRE(after.map->units.size() == 1);
    CHECK(after.map->units[0].tile == TilePos{3, 2}); // the first spiral tile off the plan
    const kr::sim::World world = populate(after);
    CHECK_FALSE(world.unitAt({3, 2}).empty());
}

TEST_CASE("SET_UNIT_BY_STOCK places a person below the first storehouse's entrance",
          "[game][mission][units]") {
    const auto result =
        load(flatMap(), "!SET_CURR_PLAYER 1 !SET_UNIT_BY_STOCK 0 !SET_STOCK 4 5 !SET_UNIT_BY_STOCK 1");
    REQUIRE(result.map->units.size() == 1);
    CHECK(result.map->units[0].tile == TilePos{3, 6}); // entrance 3 5
    CHECK(result.map->units[0].owner == 1);
    populate(result);
}

TEST_CASE("The flag bearer is the first member placed; units per row are clamped", "[game][mission][units]") {
    // Origin on the last vertex column: members 0, 1, 3, 4 do not fit, 2 and 5 do.
    const auto result = load(flatMap(), "!SET_CURR_PLAYER 0 !SET_GROUP 14 10 5 4 3 6 !SET_GROUP_FOOD");
    REQUIRE(result.map->groups.size() == 1);
    const kr::content::MissionGroup& group = result.map->groups[0];
    CHECK(memberTiles(group) == std::vector<TilePos>{{9, 5}, {9, 4}});
    CHECK(group.unitsPerRow == 2);
    CHECK(group.direction == Direction::S);
    CHECK(result.mission.unitsRejected == 4);
    for (const auto& member : group.members) {
        CHECK(member.type == kMilitia);
        CHECK(member.condition == 2700);
    }
    const kr::sim::World world = populate(result);
    world.groups().forEach([&](auto, const kr::sim::Group& g) {
        REQUIRE_FALSE(g.members.empty());
        CHECK(world.units().get(g.members[0])->tile == TilePos{9, 5});
    });
}

TEST_CASE("Members share the group's direction and condition; citizens come single",
          "[game][mission][units]") {
    const auto result = load(flatMap(), "!SET_CURR_PLAYER 0 !SET_GROUP 15 5 5 2 2 4 !SET_GROUP 0 2 2 2 0 3"
                                        " !SET_GROUP_FOOD !SET_GROUP 14 7 7 0 3 0 !SET_GROUP_FOOD 5");
    REQUIRE(result.map->groups.size() == 1);
    const kr::content::MissionGroup& group = result.map->groups[0];
    REQUIRE(group.members.size() == 4);
    for (const auto& member : group.members) {
        CHECK(member.condition == group.members[0].condition);
        CHECK(member.condition >= 1350);
        CHECK(member.condition <= 1890);
    }
    CHECK(group.direction == Direction::E);
    // Three citizens facing south, each with its own condition; no group, so both foods only warn.
    REQUIRE(result.map->units.size() == 3);
    for (const MissionUnit& unit : result.map->units) {
        CHECK(unit.type == kSerf);
        CHECK(unit.direction == Direction::S);
    }
    CHECK(result.mission.warnings.size() == 2);
    populate(result);
}

TEST_CASE("Broken unit commands warn and are skipped", "[game][mission][units]") {
    for (const std::string_view command :
         {"!SET_GROUP 14 5 5", "!SET_GROUP 14 5 5 8 3 3", "!SET_GROUP 14 5 5 0 0 3",
          "!SET_GROUP 28 5 5 0 3 3", "!SET_GROUP 30 5 5 0 3 3", "!SET_UNIT 99 5 5", "!SET_UNIT -1 5 5",
          "!SET_UNIT_FOOD 100", "!SET_GROUP_FOOD 100", "!SET_UNIT_BY_STOCK 24"}) {
        INFO(command);
        const auto result = load(flatMap(), "!SET_CURR_PLAYER 0 !SET_STOCK 4 5 " + std::string(command));
        CHECK(result.map->units.empty());
        CHECK(result.map->groups.empty());
        CHECK(result.mission.warnings.size() == 1);
    }
    // Outside the map, before any player (people) and an empty group: skipped without a word.
    for (const std::string_view quiet :
         {"!SET_CURR_PLAYER 0 !SET_UNIT 0 11 5", "!SET_UNIT 0 5 5",
          "!SET_CURR_PLAYER 0 !SET_GROUP 14 5 5 0 3 0", "!SET_CURR_PLAYER 0 !SET_GROUP 14 5 -1 0 3 3"}) {
        INFO(quiet);
        const auto result = load(flatMap(), quiet);
        CHECK(result.map->units.empty());
        CHECK(result.mission.warnings.empty());
    }
}

TEST_CASE("Start conditions follow KaM Remake's distribution and replay", "[game][mission][units]") {
    std::string text = "!SET_CURR_PLAYER 0";
    for (std::int32_t y = 0; y < 40; ++y) {
        for (std::int32_t x = 0; x < 50; ++x) {
            text += " !SET_UNIT 0 " + std::to_string(x) + " " + std::to_string(y);
        }
    }
    const auto result = load(flatMap(50), text);
    REQUIRE(result.map->units.size() == 2000);
    std::int64_t sum = 0;
    std::int32_t low = 2700;
    std::int32_t high = 0;
    for (const MissionUnit& unit : result.map->units) {
        sum += unit.condition;
        low = std::min(low, unit.condition);
        high = std::max(high, unit.condition);
    }
    CHECK(low >= 1350);
    CHECK(low <= 1360);
    CHECK(high <= 1890);
    CHECK(high >= 1880);
    const std::int64_t mean = sum / 2000;
    CHECK(mean >= 1610);
    CHECK(mean <= 1630);
    CHECK(load(flatMap(50), text).map->units == result.map->units);
}

TEST_CASE("SET_UNIT_FOOD and SET_GROUP_FOOD clamp; -1 keeps the drawn condition", "[game][mission][units]") {
    const std::string unit = "!SET_CURR_PLAYER 0 !SET_UNIT 0 2 2";
    const std::int32_t drawn = load(flatMap(), unit).map->units.at(0).condition;
    CHECK(load(flatMap(), unit + " !SET_UNIT_FOOD -1").map->units.at(0).condition == drawn);
    CHECK(load(flatMap(), unit + " !SET_UNIT_FOOD 5000").map->units.at(0).condition == 2700);
    CHECK(load(flatMap(), unit + " !SET_UNIT_FOOD -5").map->units.at(0).condition == 0);
    CHECK(load(flatMap(), unit + " !SET_UNIT_FOOD 100").map->units.at(0).condition == 100);
    // A new current player forgets the last unit.
    const auto forgotten = load(flatMap(), unit + " !SET_CURR_PLAYER 1 !SET_UNIT_FOOD 100");
    CHECK(forgotten.map->units.at(0).condition == drawn);
    CHECK(forgotten.mission.warnings.size() == 1);

    const auto group = load(flatMap(), "!SET_CURR_PLAYER 0 !SET_GROUP 14 5 5 0 3 3 !SET_GROUP_FOOD 9999");
    for (const auto& member : group.map->groups.at(0).members) {
        CHECK(member.condition == 2700);
    }
}

// economy-g3-production.md F6: the field registry, not the tile look, says what is a crop field.
TEST_CASE("A corn-looking tile outside the field registry does not repel a wolf", "[game][mission][units]") {
    kr::data::MapFile map = flatMap();
    setTile(map, 1, 1, kCornTile);
    const auto result = load(map, "!SET_CURR_PLAYER 0 !SET_UNIT 24 1 1");
    REQUIRE(result.map->units.size() == 1);
    CHECK(result.map->units[0].tile == TilePos{1, 1});
}

TEST_CASE("Units start with the still frame of their direction", "[game][mission][units]") {
    kr::data::MapFile map = flatMap();
    const auto result = load(map, "!SET_CURR_PLAYER 0 !SET_FIELD 1 1 !SET_UNIT 0 2 2 !SET_UNIT 24 8 8"
                                  " !SET_UNIT 24 1 1 !SET_GROUP 14 5 5 0 1 1 !SET_GROUP 14 7 3 2 1 1");
    // The wolf asked for the registered corn field keeps off it.
    REQUIRE(result.map->units.size() == 3);
    CHECK(result.map->units[2].tile != TilePos{1, 1});
    const kr::sim::World world = populate(result);
    const auto& still = unitTypes().render.stillFrames;
    const auto unitOn = [&](TilePos tile) { return *world.units().get(world.unitAt(tile)); };
    CHECK(unitOn({2, 2}).direction == Direction::S);
    CHECK(unitOn({2, 2}).animStep == still[static_cast<std::size_t>(Direction::S)]);
    CHECK(unitOn({2, 2}).animStep == 6);
    CHECK(unitOn({8, 8}).owner == kr::sim::kNatureOwner);
    CHECK(unitOn({8, 8}).animStep == 6);
    CHECK(unitOn({5, 5}).direction == Direction::N);
    CHECK(unitOn({5, 5}).animStep == 3);
    CHECK(unitOn({7, 3}).direction == Direction::E);
    CHECK(unitOn({7, 3}).animStep == 2);
    // Slots follow the file order.
    std::vector<TilePos> bySlot;
    world.units().forEach([&](auto, const kr::sim::Unit& u) { bySlot.push_back(u.tile); });
    CHECK(bySlot == std::vector<TilePos>{{2, 2}, {8, 8}, result.map->units[2].tile, {5, 5}, {7, 3}});
}

TEST_CASE("every KaM Remake campaign mission places its units in the World",
          "[game][mission][units][kam][slow]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const fs::path defines = fs::path(kamDir) / "data" / "defines";
    const auto elements = kr::data::readMapElements(defines / "mapelem.dat");
    REQUIRE(elements.ok());
    const auto tiles = kr::data::readKamTiles(defines / "tiles.json", kindTable());
    REQUIRE(tiles.ok());
    auto dat = kr::data::readUnitDat(defines / "unit.dat");
    REQUIRE(dat.ok());
    CHECK(kr::data::applyStatPatches(unitTypes(), dat.file).empty());
    const kr::sim::UnitDefinitions definitions = kr::sim::makeUnitDefinitions(unitTypes(), dat.file, {});
    const kr::content::MissionTerrainRules rules{objectRules(), kindTable(), tiles.tiles, elements.elements,
                                                 houseTypes(),  {},          nullptr,     &definitions};
    const kr::sim::PassabilityRules passabilityRules(kindTable(), elements.elements);
    const auto passabilityOf = [&](UnitType type) {
        return static_cast<kr::sim::Passability>(
            definitions.types.types[static_cast<std::size_t>(type)].passability);
    };

    std::size_t missions = 0;
    kr::content::MissionTerrainStats total;
    std::size_t notPassable = 0;
    std::string examples;
    for (const auto& entry : fs::recursive_directory_iterator(fs::path(kamDir) / "Campaigns")) {
        if (!entry.is_regular_file() || entry.path().extension() != ".dat") {
            continue;
        }
        INFO(entry.path().string());
        const auto mission = kr::data::readMission(entry.path());
        REQUIRE(mission.ok());
        fs::path mapPath = entry.path();
        const auto map = kr::data::readMap(mapPath.replace_extension(".map"));
        REQUIRE(map.ok());
        if (map.file.vertexKinds.empty()) {
            continue; // no ADDN: the map itself does not load yet
        }
        const auto result = kr::content::loadOriginalMap(map.file, transitions(), mission.script, rules);
        INFO(result.error);
        REQUIRE(result.ok());
        ++missions;
        total.units += result.mission.units;
        total.animals += result.mission.animals;
        total.groups += result.mission.groups;
        total.unitsRejected += result.mission.unitsRejected;
        total.housesRejectedByUnits += result.mission.housesRejectedByUnits;

        kr::sim::World world(result.map->terrain, kSeed, houseTypes(), definitions, passabilityRules, {},
                             residentEconomy(), objectRules().fields);
        CHECK(kr::content::populateWorld(world, *result.map) == kr::content::PopulateFailures{});
        // The import counts the barracks' recruits in their houses, not among the units.
        std::size_t recruits = 0;
        for (const kr::content::MissionHouse& house : result.map->houses) {
            recruits += house.recruits;
        }
        CHECK(world.units().size() == result.mission.units + recruits);
        CHECK(world.groups().size() == result.mission.groups);
        // World judges the final terrain (roads laid, Terrain heights), which the import never saw. A recruit
        // inside its barracks stands on no tile of the map.
        world.units().forEach([&](auto, const kr::sim::Unit& unit) {
            if (!unit.insideHouse &&
                !world.passability().passable(unit.tile.x, unit.tile.y, passabilityOf(unit.type))) {
                ++notPassable;
                examples += entry.path().stem().string() + " type " +
                            std::to_string(static_cast<int>(unit.type)) + " at " +
                            std::to_string(unit.tile.x) + "," + std::to_string(unit.tile.y) + "; ";
            }
        });
    }
    INFO(examples);
    CHECK(missions > 0);
    CHECK(total.units > 0);
    CHECK(total.groups > 0);
    CHECK(total.animals > 0);
    // KaM Remake lays the script's roads after every unit and keeps the units where they stand, so these
    // 9 end on tiles the final terrain no longer lets them on (ADR-0008 point 4): crabs (type 32) on roads
    // in OFL06 (90,16), TBK06 (29,17), (29,13), HFV08 (73,76), (68,64), (104,35); people on slopes next to
    // flattened roads in SUS04 (type 13 at 150,30; type 3 at 144,40) and THA02 (type 17 at 97,107).
    CHECK(notPassable == 9);
    WARN(std::to_string(missions) + " missions: " + std::to_string(total.units) + " units (" +
         std::to_string(total.animals) + " animals) in " + std::to_string(total.groups) +
         " groups and alone, " + std::to_string(total.unitsRejected) + " left out, " +
         std::to_string(total.housesRejectedByUnits) + " houses rejected by units, " +
         std::to_string(notPassable) + " on tiles World finds impassable");
}

TEST_CASE("Campaign animals wander for 400 ticks, keep the occupancy and replay alike",
          "[game][mission][units][animal][kam][slow]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const fs::path defines = fs::path(kamDir) / "data" / "defines";
    const auto elements = kr::data::readMapElements(defines / "mapelem.dat");
    REQUIRE(elements.ok());
    const auto tiles = kr::data::readKamTiles(defines / "tiles.json", kindTable());
    REQUIRE(tiles.ok());
    auto dat = kr::data::readUnitDat(defines / "unit.dat");
    REQUIRE(dat.ok());
    CHECK(kr::data::applyStatPatches(unitTypes(), dat.file).empty());
    const auto movement = kr::data::readMovementRules(KR_UNITS_ASSETS_DIR "/movement.json");
    REQUIRE(movement.ok());
    kr::sim::UnitDefinitions definitions =
        kr::sim::makeUnitDefinitions(unitTypes(), dat.file, movement.rules.speed);
    definitions.animal = movement.rules.animal;
    const kr::content::MissionTerrainRules rules{objectRules(), kindTable(), tiles.tiles, elements.elements,
                                                 houseTypes(),  {},          nullptr,     &definitions};
    const kr::sim::PassabilityRules passabilityRules(kindTable(), elements.elements);

    // OER07 has the most animals of all campaign missions (1256). When their first stay ends in tick 10,
    // 108 of them find every neighbour their species may enter held (CheckAnimalIsStuck) and vanish in
    // tick 11, as TKMTaskDie closes them a tick after the kill; no other dies within 400 ticks. The stuck
    // test draws no random numbers, so the seed changes none of it.
    constexpr std::size_t kStuckAtStart = 108;
    constexpr std::uint32_t kDeathTick = 11;
    constexpr std::uint32_t kTicks = 400;
    const std::string bestName = "OER07";
    std::optional<OriginalMapResult> best;
    for (const auto& entry : fs::recursive_directory_iterator(fs::path(kamDir) / "Campaigns")) {
        if (entry.is_regular_file() && entry.path().extension() == ".dat" &&
            entry.path().stem() == bestName) {
            const auto mission = kr::data::readMission(entry.path());
            REQUIRE(mission.ok());
            fs::path mapPath = entry.path();
            const auto map = kr::data::readMap(mapPath.replace_extension(".map"));
            REQUIRE(map.ok());
            best = kr::content::loadOriginalMap(map.file, transitions(), mission.script, rules);
            REQUIRE(best->ok());
        }
    }
    REQUIRE(best);
    REQUIRE(best->mission.animals > 1000);

    const auto start = [&](std::uint64_t seed) {
        kr::sim::World world(best->map->terrain, seed, houseTypes(), definitions, passabilityRules, {}, {},
                             objectRules().fields);
        REQUIRE(kr::content::populateWorld(world, *best->map) == kr::content::PopulateFailures{});
        return world;
    };
    const auto hashOf = [](const kr::sim::World& world) {
        kr::core::StateHasher hasher;
        world.hashState(hasher);
        return hasher.value();
    };
    const auto animalSlots = [](const kr::sim::World& world) {
        std::vector<std::uint32_t> slots;
        world.units().forEach([&](kr::sim::EntityId<kr::sim::Unit> id, const kr::sim::Unit& unit) {
            if (unit.owner == kr::sim::kNatureOwner) {
                slots.push_back(id.slot);
            }
        });
        return slots;
    };
    kr::sim::World world = start(20261021);
    kr::sim::World replay = start(20261021);
    kr::sim::World other = start(7);
    std::vector<TilePos> startTiles;
    world.units().forEach([&](auto, const kr::sim::Unit& unit) { startTiles.push_back(unit.tile); });
    const std::size_t animalsAtStart = best->mission.animals;
    REQUIRE(animalSlots(world).size() == animalsAtStart);
    std::vector<std::uint32_t> deathTicks; // one entry per death, in both seeds
    std::vector<std::uint32_t> otherDeathTicks;
    const auto countDeaths = [&](const kr::sim::World& w, std::size_t before,
                                 std::vector<std::uint32_t>& out) {
        const std::size_t after = animalSlots(w).size();
        out.insert(out.end(), before - after, w.tickCount());
        return after;
    };
    std::size_t alive = animalsAtStart;
    std::size_t otherAlive = animalsAtStart;
    for (std::uint32_t tick = 0; tick < kTicks; ++tick) {
        world.tick();
        replay.tick();
        other.tick();
        REQUIRE(hashOf(world) == hashOf(replay));
        alive = countDeaths(world, alive, deathTicks);
        otherAlive = countDeaths(other, otherAlive, otherDeathTicks);
        if (tick % 25 == 0) {
            kr::sim::UnitOccupancy rebuilt(world.terrain().width(), world.terrain().height());
            REQUIRE(rebuilt.rebuild(world.units()));
            REQUIRE(rebuilt == world.occupancy());
        }
    }
    CHECK(hashOf(world) != hashOf(other));
    CHECK(deathTicks == std::vector<std::uint32_t>(kStuckAtStart, kDeathTick));
    CHECK(otherDeathTicks == deathTicks);
    CHECK(animalSlots(other) == animalSlots(world)); // the same animals died
    std::size_t moved = 0;
    std::size_t animals = 0;
    world.units().forEach([&](kr::sim::EntityId<kr::sim::Unit> id, const kr::sim::Unit& unit) {
        if (unit.owner == kr::sim::kNatureOwner) {
            ++animals;
            moved += id.slot < startTiles.size() && unit.tile != startTiles[id.slot] ? 1U : 0U;
        }
    });
    CHECK(moved > animals / 2);
    WARN(bestName + ": " + std::to_string(animalsAtStart) + " animals, " + std::to_string(animals) +
         " alive after 400 ticks, " + std::to_string(moved) + " away from their start tile");
}

// unit-group-orders.md Q3: SEND_GROUP x y dir orders the last SET_GROUP's group to tile (x, y); dir -1 keeps
// the facing.
TEST_CASE("SEND_GROUP orders the last group to its tile", "[game][mission][units][group]") {
    const auto result = load(flatMap(), "!SET_CURR_PLAYER 0 !SET_GROUP 14 2 2 0 3 3 !SEND_GROUP 7 7 4"
                                        " !SET_GROUP 14 2 6 0 1 1 !SEND_GROUP 8 3 -1 !SEND_GROUP 9 9 7");
    using kr::content::MissionGroupOrder;
    // A map holds one order per group, so the later one takes the earlier one's place.
    CHECK(result.map->groupOrders ==
          std::vector<MissionGroupOrder>{{.group = 0, .tile = {7, 7}, .direction = Direction::S},
                                         {.group = 1, .tile = {9, 9}, .direction = Direction::NW}});
    CHECK(result.mission.warnings.empty());
    const kr::sim::World world = populate(result);
    const kr::sim::Group& second = *world.groups().get(world.groups().idAt(1));
    CHECK(second.order == kr::sim::GroupOrder::WalkTo);
    CHECK(second.orderKind == kr::sim::GroupOrderKind::Mission);
    CHECK(second.orderTile == TilePos{9, 9});
    CHECK(second.direction == Direction::NW);
}

TEST_CASE("Units a SET_STOCK storehouse is laid over are moved out of it", "[game][mission][units]") {
    const auto result =
        load(flatMap(), "!SET_CURR_PLAYER 0 !SET_UNIT 0 3 4 !SET_GROUP 14 4 5 0 1 1 !SET_STOCK 4 5");
    REQUIRE(result.map->units.size() == 1);
    REQUIRE(result.map->groups.size() == 1);
    const kr::sim::World world = populate(result);
    CHECK(world.units().size() == 2);
    const TilePos unit = result.map->units[0].tile;
    const TilePos member = result.map->groups[0].members.at(0).tile;
    CHECK(world.terrain().lockAt(unit.x, unit.y) == kr::sim::TileLock::None);
    CHECK(world.terrain().lockAt(member.x, member.y) == kr::sim::TileLock::None);
    CHECK(unit != member);
}

TEST_CASE("Broken SEND_GROUP commands warn and are skipped", "[game][mission][units][group]") {
    // No group yet, a group of citizens, a group a new player forgot, a direction out of -1..7 and none.
    for (const std::string_view text :
         {"!SET_CURR_PLAYER 0 !SEND_GROUP 5 5 0",
          "!SET_CURR_PLAYER 0 !SET_GROUP 0 2 2 0 1 1 !SEND_GROUP 5 5 0",
          "!SET_CURR_PLAYER 0 !SET_GROUP 14 2 2 0 1 1 !SET_CURR_PLAYER 1 !SEND_GROUP 5 5 0",
          "!SET_CURR_PLAYER 0 !SET_GROUP 14 2 2 0 1 1 !SEND_GROUP 5 5 8",
          "!SET_CURR_PLAYER 0 !SET_GROUP 14 2 2 0 1 1 !SEND_GROUP 5 5"}) {
        INFO(text);
        const auto result = load(flatMap(), text);
        CHECK(result.map->groupOrders.empty());
        CHECK(result.mission.warnings.size() == 1);
    }
    // Off KaM Remake's map, or without a player: skipped without a word.
    for (const std::string_view quiet :
         {"!SET_CURR_PLAYER 0 !SET_GROUP 14 2 2 0 1 1 !SEND_GROUP 11 5 0", "!SEND_GROUP 5 5 0"}) {
        INFO(quiet);
        const auto result = load(flatMap(), quiet);
        CHECK(result.map->groupOrders.empty());
        CHECK(result.mission.warnings.empty());
    }
}

// unit-group-orders.md Q3: KaM Remake's map runs 1..MapX, so the vertex column and row past our last tile are
// on it; the order is given and the members off the tiles go to the closest free ones (Q1).
TEST_CASE("SEND_GROUP to the vertex row past the last tile is given", "[game][mission][units][group]") {
    for (const TilePos target : {TilePos{10, 5}, TilePos{5, 10}, TilePos{10, 10}}) {
        const std::string text = "!SET_CURR_PLAYER 0 !SET_GROUP 14 2 2 0 1 1 !SEND_GROUP " +
                                 std::to_string(target.x) + " " + std::to_string(target.y) + " 2";
        INFO(text);
        const auto result = load(flatMap(), text);
        CHECK(result.mission.warnings.empty());
        CHECK(result.map->groupOrders == std::vector<kr::content::MissionGroupOrder>{
                                             {.group = 0, .tile = target, .direction = Direction::E}});
        const kr::sim::World world = populate(result);
        const kr::sim::Group& group = *world.groups().get(world.groups().idAt(0));
        CHECK(group.order == kr::sim::GroupOrder::WalkTo);
        CHECK(group.orderTile == target);
    }
}

// T13 (movement review §12): a SEND_GROUP member takes its order in tick 1, before its action, and moves in
// the same update (unit-walk.md L4 (b), unit-group-orders.md Q3); then the group forms up facing `dir`.
TEST_CASE("T13: SEND_GROUP members first move in tick 1 and form up at the target",
          "[game][mission][units][group]") {
    // A row facing north turns into a row facing south: each member walks straight south to the slot
    // below it, so no first step waits for another member.
    const auto result = load(flatMap(16), "!SET_CURR_PLAYER 0 !SET_GROUP 14 5 3 0 3 3 !SEND_GROUP 5 10 4");
    kr::sim::World world(result.map->terrain, kSeed, houseTypes(), walkingDefinitions(),
                         kr::sim::PassabilityRules(kindTable(), mapElements()));
    REQUIRE(kr::content::populateWorld(world, *result.map) == kr::content::PopulateFailures{});
    const auto id = world.groups().idAt(0);
    const auto groupNow = [&]() -> const kr::sim::Group& { return *world.groups().get(id); };
    const auto memberAt = [&](std::size_t i) -> const kr::sim::Unit& {
        return *world.units().get(groupNow().members[i]);
    };
    REQUIRE(groupNow().members.size() == 3);
    for (std::size_t i = 0; i < 3; ++i) {
        CHECK_FALSE(memberAt(i).isStepping());
    }
    world.tick();
    for (std::size_t i = 0; i < 3; ++i) {
        INFO(i);
        CHECK(memberAt(i).next == TilePos{memberAt(i).tile.x, memberAt(i).tile.y + 1});
        CHECK(memberAt(i).step == 1);
    }
    for (std::uint32_t i = 0; i < 400 && groupNow().order != kr::sim::GroupOrder::None; ++i) {
        world.tick();
    }
    REQUIRE(groupNow().order == kr::sim::GroupOrder::None);
    for (std::size_t i = 0; i < 3; ++i) {
        const TilePos offset = kr::sim::groupOffset(Direction::S, static_cast<std::int32_t>(i), 3);
        CHECK(memberAt(i).tile == TilePos{5 + offset.x, 10 + offset.y});
        CHECK(memberAt(i).direction == Direction::S);
        CHECK_FALSE(memberAt(i).isStepping());
    }
}

// The first visible march on the campaign maps. Every campaign SEND_GROUP is imported and given; a few
// missions march. With the interactions of W8 and the detours of W9 every group ends its order within
// kTicks. The guard below stays strict for a regression: a group still marching after kTicks may only have
// members whose next tile a unit holds, never one that is stuck for another reason.
TEST_CASE("Campaign SEND_GROUP groups march to their targets", "[game][mission][units][group][kam][slow]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const fs::path defines = fs::path(kamDir) / "data" / "defines";
    const auto elements = kr::data::readMapElements(defines / "mapelem.dat");
    REQUIRE(elements.ok());
    const auto tiles = kr::data::readKamTiles(defines / "tiles.json", kindTable());
    REQUIRE(tiles.ok());
    auto dat = kr::data::readUnitDat(defines / "unit.dat");
    REQUIRE(dat.ok());
    CHECK(kr::data::applyStatPatches(unitTypes(), dat.file).empty());
    const kr::sim::UnitDefinitions definitions =
        withMovement(kr::sim::makeUnitDefinitions(unitTypes(), dat.file, movementRules().speed));
    const kr::content::MissionTerrainRules rules{objectRules(), kindTable(), tiles.tiles, elements.elements,
                                                 houseTypes(),  {},          nullptr,     &definitions};
    const kr::sim::PassabilityRules passabilityRules(kindTable(), elements.elements);

    // Groups ordered and orders ended within kTicks. Before W8 TSK01, TCK01 and OER10 stalled on a mate's
    // slot, head-on, in a chain and behind another group (0 done); with the push of W8b every group forms
    // up.
    struct Marched {
        std::string_view name;
        std::size_t groups;
        std::size_t done;
    };
    constexpr std::array kMarched{Marched{"TSK01", 2, 2}, Marched{"TCK01", 2, 2}, Marched{"OER10", 12, 12},
                                  Marched{"AED03", 4, 4}, Marched{"VAS08", 3, 3}};
    constexpr std::uint32_t kTicks = 3000;
    std::size_t missions = 0;
    std::size_t groups = 0;
    std::size_t marched = 0;
    std::string unexplained; // members still busy for another reason than a held next tile
    for (const auto& entry : fs::recursive_directory_iterator(fs::path(kamDir) / "Campaigns")) {
        if (!entry.is_regular_file() || entry.path().extension() != ".dat") {
            continue;
        }
        const auto mission = kr::data::readMission(entry.path());
        REQUIRE(mission.ok());
        fs::path mapPath = entry.path();
        const auto map = kr::data::readMap(mapPath.replace_extension(".map"));
        REQUIRE(map.ok());
        if (map.file.vertexKinds.empty()) {
            continue;
        }
        const auto result = kr::content::loadOriginalMap(map.file, transitions(), mission.script, rules);
        REQUIRE(result.ok());
        if (result.map->groupOrders.empty()) {
            continue;
        }
        const std::string name = entry.path().stem().string();
        INFO(name);
        ++missions;
        CHECK(std::ranges::none_of(result.mission.warnings, [](const std::string& warning) {
            return warning.starts_with("SEND_GROUP");
        }));
        kr::sim::World world(result.map->terrain, kSeed, houseTypes(), definitions, passabilityRules, {},
                             residentEconomy(), objectRules().fields);
        REQUIRE(kr::content::populateWorld(world, *result.map) == kr::content::PopulateFailures{});
        std::vector<kr::sim::EntityId<kr::sim::Group>> ordered;
        world.groups().forEach([&](kr::sim::EntityId<kr::sim::Group> id, const kr::sim::Group& group) {
            if (group.order != kr::sim::GroupOrder::None) {
                ordered.push_back(id);
            }
        });
        groups += ordered.size();
        const auto expected =
            std::ranges::find(kMarched, std::string_view(name), [](const Marched& m) { return m.name; });
        if (expected == kMarched.end()) {
            continue;
        }
        ++marched;
        const auto marching = [&] {
            return std::ranges::count_if(ordered, [&](kr::sim::EntityId<kr::sim::Group> id) {
                return world.groups().get(id)->order != kr::sim::GroupOrder::None;
            });
        };
        while (world.tickCount() < kTicks && marching() > 0) {
            world.tick();
        }
        CHECK(ordered.size() == expected->groups);
        CHECK(ordered.size() - static_cast<std::size_t>(marching()) == expected->done);
        for (const kr::sim::EntityId<kr::sim::Group> id : ordered) {
            const kr::sim::Group& group = *world.groups().get(id);
            if (group.order == kr::sim::GroupOrder::None) {
                continue;
            }
            const std::string where = name + " group " + std::to_string(id.slot);
            bool anyWaiting = false;
            for (const kr::sim::EntityId<kr::sim::Unit> member : group.members) {
                const kr::sim::Unit& unit = *world.units().get(member);
                const std::string at =
                    " member at " + std::to_string(unit.tile.x) + "," + std::to_string(unit.tile.y) + "; ";
                if (const auto* stay = std::get_if<kr::sim::StayAction>(&unit.action);
                    stay != nullptr && !unit.isStepping()) {
                    // Idle on its slot or given up on: neither a locked stay nor an order still to take.
                    const auto* order = std::get_if<kr::sim::MemberOrderTask>(&unit.task);
                    if (stay->locked || (order != nullptr && order->pending != kr::sim::PendingOrder::None)) {
                        unexplained += where + " idle" + at;
                    }
                    continue;
                }
                const auto* walk = std::get_if<kr::sim::WalkAction>(&unit.action);
                const bool waiting =
                    walk != nullptr && !unit.isStepping() && walk->routeIndex < walk->route.size() &&
                    !world
                         .unitAt(kr::sim::neighbour(unit.tile,
                                                    static_cast<Direction>(walk->route[walk->routeIndex])))
                         .empty();
                anyWaiting = anyWaiting || waiting;
                if (!waiting) {
                    unexplained += where + at;
                }
            }
            if (!anyWaiting) {
                unexplained += where + " has no member waiting for a held tile; ";
            }
        }
    }
    CHECK(missions == 42);
    CHECK(groups == 202);
    CHECK(marched == kMarched.size());
    CHECK(unexplained == "");
}
