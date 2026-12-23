#include "mapdoc_support.hpp"

#include <kr/content/kr_map.hpp>
#include <kr/mapdoc/units.hpp>

using namespace kr;
using namespace kr::mapdoc;

namespace {

    sim::UnitType unitType(std::string_view key) {
        const auto& types = testing::gameData().sim.unitDefinitions.types.types;
        const auto found = std::ranges::find(types, key, &data::UnitTypeDefinition::key);
        REQUIRE(found != types.end());
        return static_cast<sim::UnitType>(found - types.begin());
    }

    // The furnished map with a pond and two militia groups, each with a march order.
    content::MapDocument peopledMap() {
        content::MapDocument document = testing::furnishedMap();
        for (std::int32_t y = 24; y <= 28; ++y) {
            for (std::int32_t x = 4; x <= 8; ++x) {
                document.map.terrain.setVertexKind(x, y, sim::TerrainKind::Water);
            }
        }
        const sim::UnitType militia = unitType("militia");
        for (std::uint32_t i = 0; i < 2; ++i) {
            const auto x = static_cast<std::int32_t>(20 + 4 * i);
            document.map.groups.push_back(
                {.command = i + 1,
                 .owner = 0,
                 .direction = sim::Direction::S,
                 .unitsPerRow = 2,
                 .members = {{.type = militia, .tile = {x, 8}, .condition = 1000},
                             {.type = militia, .tile = {x + 1, 8}, .condition = 1000}}});
            document.map.groupOrders.push_back({.group = i, .tile = {x, 16}, .direction = {}});
        }
        return document;
    }

    template <typename Edit> void apply(EditorDocument& document, DisplayWorld& display, const Edit& edit) {
        Stroke& stroke = document.beginStroke();
        CHECK(edit(stroke));
        display.mirror(document.data(), stroke.takeChange());
        document.endStroke();
        display.settle();
    }

    void show(EditorDocument& document, DisplayWorld& display, const std::optional<Change>& change) {
        REQUIRE(change);
        display.mirror(document.data(), *change);
        display.settle();
    }

    // What the world holds of units and groups, free of ids and slots, which an erase leaves different
    // from a rebuild.
    std::vector<std::string> people(const sim::World& world) {
        std::vector<std::string> lines;
        const auto text = [](auto... values) { return ((std::to_string(values) + ' ') + ...); };
        world.units().forEachAlive([&](sim::EntityId<sim::Unit>, const sim::Unit& unit) {
            lines.push_back("unit " + text(static_cast<int>(unit.type), int{unit.owner}, unit.tile.x,
                                           unit.tile.y, unit.condition, int{!unit.group.empty()}));
        });
        world.groups().forEachAlive([&](sim::EntityId<sim::Group>, const sim::Group& group) {
            const sim::Unit& leader = *world.units().get(group.members.front());
            lines.push_back("group " + text(int{group.owner}, leader.tile.x, leader.tile.y,
                                            group.members.size(), int{group.unitsPerRow},
                                            static_cast<int>(group.order), group.orderTile.x,
                                            group.orderTile.y));
        });
        std::ranges::sort(lines);
        return lines;
    }

    DisplayWorld rebuild(const EditorDocument& document) {
        return {document.data(), testing::gameData().sim, content::testing::testLogger()};
    }

}

TEST_CASE("Placing and erasing units and groups is mirrored, undone and redone exactly", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document(peopledMap(), testing::rules());
    DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
    const std::string start = testing::fileBytes(document);
    const std::vector<std::string> startPeople = people(display.world());

    apply(document, display,
          [&](Stroke& stroke) { return placeCitizen(stroke, display.world(), 0, unitType("serf"), {3, 8}); });
    apply(document, display,
          [&](Stroke& stroke) { return placeAnimal(stroke, display.world(), unitType("wolf"), {16, 24}); });
    apply(document, display,
          [&](Stroke& stroke) { return placeAnimal(stroke, display.world(), unitType("fish"), {6, 26}, 7); });
    apply(document, display, [&](Stroke& stroke) {
        return placeGroup(stroke, display.world(), 0, unitType("militia"), {12, 24}, sim::Direction::NE, 7,
                          3);
    });
    CHECK(testing::stateHash(display.world()) == testing::stateHash(rebuild(document).world()));

    // The first group, so the march order of the second is renumbered.
    apply(document, display, [&](Stroke& stroke) { return eraseUnitAt(stroke, {21, 8}); });
    REQUIRE(document.data().map.groupOrders.size() == 1);
    CHECK(document.data().map.groupOrders.front().group == 0);
    CHECK(people(display.world()) == people(rebuild(document).world()));
    apply(document, display, [&](Stroke& stroke) { return eraseUnitAt(stroke, {3, 8}); });
    apply(document, display, [&](Stroke& stroke) { return eraseUnitAt(stroke, {16, 24}); });
    apply(document, display, [&](Stroke& stroke) { return eraseUnitAt(stroke, {6, 26}); });
    apply(document, display, [&](Stroke& stroke) { return eraseUnitAt(stroke, {12, 24}); });
    CHECK(people(display.world()) == people(rebuild(document).world()));

    const std::string end = testing::fileBytes(document);
    CHECK(end != start);
    while (document.canUndo()) {
        show(document, display, document.undo());
    }
    CHECK(testing::fileBytes(document) == start);
    CHECK(people(display.world()) == startPeople);
    while (document.canRedo()) {
        show(document, display, document.redo());
    }
    CHECK(testing::fileBytes(document) == end);
    CHECK(people(display.world()) == people(rebuild(document).world()));
    CHECK(display.builds() == 1);
}

TEST_CASE("A group's member count changes around its leader and is undone", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document(peopledMap(), testing::rules());
    DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
    const std::string start = testing::fileBytes(document);
    const sim::TilePos leader = document.data().map.groups[0].members.front().tile;
    const auto members = [&] { return document.data().map.groups[0].members.size(); };

    for (const std::int32_t count : {6, 1}) {
        apply(document, display, [&](Stroke& stroke) {
            return reshapeGroup(stroke, display.world(), 0, sim::Direction::S, 2, count);
        });
        CHECK(members() == static_cast<std::size_t>(count));
        CHECK(document.data().map.groups[0].members.front().tile == leader);
        CHECK(document.data().map.groups[0].members.back().condition == 1000);
        CHECK(people(display.world()) == people(rebuild(document).world()));
    }
    CHECK(document.data().map.groups[0].unitsPerRow == 1);

    while (document.canUndo()) {
        show(document, display, document.undo());
    }
    CHECK(testing::fileBytes(document) == start);
}

TEST_CASE("A group takes free tiles only, and a refused unit writes nothing", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document(peopledMap(), testing::rules());
    const DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
    const sim::UnitType serf = unitType("serf");
    const sim::UnitType militia = unitType("militia");
    const sim::UnitType fish = unitType("fish");

    Stroke& stroke = document.beginStroke();
    CHECK_FALSE(placeCitizen(stroke, display.world(), 0, serf, {20, 8}));   // on a warrior
    CHECK_FALSE(placeCitizen(stroke, display.world(), 0, serf, {10, 12}));  // on the storehouse
    CHECK_FALSE(placeCitizen(stroke, display.world(), 0, serf, {6, 26}));   // on water
    CHECK_FALSE(placeCitizen(stroke, display.world(), 0, serf, {-1, 0}));   // off the map
    CHECK_FALSE(placeCitizen(stroke, display.world(), 1, serf, {3, 8}));    // no such player
    CHECK_FALSE(placeCitizen(stroke, display.world(), 0, militia, {3, 8})); // no citizen
    CHECK_FALSE(placeAnimal(stroke, display.world(), fish, {3, 8}, 5));     // on land
    CHECK_FALSE(placeAnimal(stroke, display.world(), fish, {6, 26}, 0));    // no fish in the shoal
    CHECK_FALSE(placeGroup(stroke, display.world(), 0, militia, {20, 8}, sim::Direction::S, 4, 2));
    CHECK_FALSE(placeGroup(stroke, display.world(), 0, militia, {3, 8}, sim::Direction::S, 201, 2));
    CHECK_FALSE(eraseUnitAt(stroke, {3, 8}));
    const Change change = stroke.takeChange();
    CHECK(change.added.empty());
    CHECK(change.removed.empty());
    static_cast<void>(document.cancelStroke());

    // Facing north the second of a row of two stands west of the leader, here on the warrior at (21, 8).
    const std::vector<GroupSlot> slots =
        planGroup(document.data(), display.world(), militia, {22, 8}, sim::Direction::N, 2, 2);
    REQUIRE(slots.size() == 2);
    CHECK(slots[0].free());
    CHECK_FALSE(slots[1].free());
    REQUIRE(slots[1].stands);
    CHECK(unitTargetAt(document.data(), *slots[1].stands).kind == UnitTargetKind::Nothing);
    // In the corner the formation reaches off the map.
    CHECK(planGroup(document.data(), display.world(), militia, {0, 0}, sim::Direction::N, 9, 3).size() < 9);
}

TEST_CASE("A saved map starts with its units where the document has them", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document(peopledMap(), testing::rules());
    DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
    apply(document, display,
          [&](Stroke& stroke) { return placeCitizen(stroke, display.world(), 0, unitType("serf"), {3, 8}); });
    apply(document, display,
          [&](Stroke& stroke) { return placeAnimal(stroke, display.world(), unitType("fish"), {6, 26}, 7); });
    apply(document, display, [&](Stroke& stroke) {
        return placeGroup(stroke, display.world(), 0, unitType("militia"), {12, 24}, sim::Direction::E, 6, 3);
    });

    const testing::GameData& data = testing::gameData();
    const content::KrMapRules rules{.tiles = data.import.tileDefinitions,
                                    .houses = data.sim.houseTypes,
                                    .units = data.sim.unitDefinitions.types,
                                    .wares = data.sim.wares,
                                    .fieldStages = data.sim.fieldStages,
                                    .playerColors = data.import.playerColors};
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "kr_mapdoc_units_start";
    REQUIRE(content::writeKrMap(folder, "units", document.data(), rules).empty());
    auto read = content::readKrMap(folder / "units.krmap", rules);
    std::filesystem::remove_all(folder);
    REQUIRE(read.ok());
    const sim::World match =
        content::buildWorld(read.document->map, data.sim, 1, content::testing::testLogger());

    std::size_t expected = document.data().map.units.size();
    for (const content::MissionUnit& unit : document.data().map.units) {
        const sim::Unit* found = match.units().get(match.unitAt(unit.tile));
        REQUIRE(found != nullptr);
        CHECK(found->type == unit.type);
        CHECK(found->owner == unit.owner);
        CHECK(found->condition == unit.condition);
    }
    for (const content::MissionGroup& group : document.data().map.groups) {
        expected += group.members.size();
        for (const auto& member : group.members) {
            const sim::Unit* found = match.units().get(match.unitAt(member.tile));
            REQUIRE(found != nullptr);
            CHECK(found->type == member.type);
            CHECK(found->condition == member.condition);
            CHECK_FALSE(found->group.empty());
        }
    }
    std::size_t alive = 0;
    match.units().forEachAlive([&](sim::EntityId<sim::Unit>, const sim::Unit&) { ++alive; });
    CHECK(alive == expected);
}

TEST_CASE("A group moves with all its men or not at all, and one undo puts it back", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document(peopledMap(), testing::rules());
    DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
    const std::string start = testing::fileBytes(document);
    const content::MissionGroup before = document.data().map.groups[0];
    const content::MissionGroup other = document.data().map.groups[1];
    const sim::TilePos leader = before.members.front().tile;

    Stroke& refused = document.beginStroke();
    // Water, a man of the other group, and the place and facing it has.
    CHECK_FALSE(moveGroup(refused, display.world(), 0, {6, 26}, sim::Direction::S));
    CHECK_FALSE(moveGroup(refused, display.world(), 0, other.members.front().tile, sim::Direction::S));
    CHECK_FALSE(moveGroup(refused, display.world(), 0, leader, before.direction));
    document.endStroke();
    CHECK(testing::fileBytes(document) == start);

    // One tile over, onto its own tiles.
    apply(document, display, [&](Stroke& stroke) {
        return moveGroup(stroke, display.world(), 0, {leader.x + 1, leader.y}, before.direction);
    });
    const content::MissionGroup& moved = document.data().map.groups[0];
    REQUIRE(moved.members.size() == before.members.size());
    CHECK(moved.members.front().tile == sim::TilePos{leader.x + 1, leader.y});
    CHECK(moved.members.back().condition == 1000);
    CHECK(moved.command == before.command);
    CHECK(moved.owner == before.owner);
    CHECK(moved.unitsPerRow == before.unitsPerRow);
    CHECK(document.data().map.groupOrders.size() == 2);
    CHECK(document.data().map.groups[1].members.front().tile == other.members.front().tile);
    CHECK(people(display.world()) == people(rebuild(document).world()));

    show(document, display, document.undo());
    CHECK(testing::fileBytes(document) == start);
}

TEST_CASE("A citizen moves and turns, but not onto a taken tile", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document(peopledMap(), testing::rules());
    DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
    apply(document, display,
          [&](Stroke& stroke) { return placeCitizen(stroke, display.world(), 0, unitType("serf"), {3, 8}); });
    const std::size_t index = document.data().map.units.size() - 1;

    Stroke& refused = document.beginStroke();
    CHECK_FALSE(moveUnit(refused, display.world(), index, {20, 8}, sim::Direction::N));
    document.endStroke();
    apply(document, display, [&](Stroke& stroke) {
        return moveUnit(stroke, display.world(), index, {3, 9}, sim::Direction::N);
    });
    CHECK(document.data().map.units[index].tile == sim::TilePos{3, 9});
    CHECK(document.data().map.units[index].direction == sim::Direction::N);
    CHECK(people(display.world()) == people(rebuild(document).world()));
}