#include "mapdoc_support.hpp"

#include <kr/content/kr_map.hpp>
#include <kr/mapdoc/locks.hpp>

#include <string>

using namespace kr;
using namespace kr::mapdoc;

namespace {

    template <typename Table> const auto& typeOf(const Table& types, std::string_view key) {
        const auto found = std::ranges::find(types, key, [](const auto& type) { return type.key; });
        REQUIRE(found != types.end());
        return *found;
    }

    void addPlayers(EditorDocument& document, int count) {
        for (int i = 0; i < count; ++i) {
            REQUIRE(document.beginStroke().addPlayer());
            document.endStroke();
        }
    }

    void set(EditorDocument& document, std::uint8_t player, const PlayerSettings& settings) {
        REQUIRE(document.beginStroke().setPlayer(player, settings));
        document.endStroke();
    }

    void setTeam(EditorDocument& document, std::uint8_t player, std::uint8_t team) {
        PlayerSettings settings = document.player(player);
        settings.team = team;
        set(document, player, settings);
    }

    // Three players with a house, a loose unit and a group with a march order each; rules of, about and
    // between them; an animal.
    content::MapDocument threePlayerMap() {
        const testing::GameData& data = testing::gameData();
        const auto unit = [&](std::string_view key) {
            return static_cast<sim::UnitType>(typeOf(data.sim.unitDefinitions.types.types, key).id);
        };
        content::MapDocument document = EditorDocument::flat(64, 64, testing::rules()).data();
        content::OriginalMap& map = document.map;
        document.meta.locations.clear();
        const std::uint8_t store = typeOf(data.sim.houseTypes.types, "store").id;
        for (std::uint8_t player = 0; player < 3; ++player) {
            const std::int32_t x = 10 + 15 * player;
            document.meta.locations.push_back({.human = true, .classicAi = true});
            map.houses.push_back({.type = store, .owner = player, .x = x, .y = 12});
            map.units.push_back(
                {.command = 2U * player, .type = unit("serf"), .owner = player, .tile = {x, 20}});
            map.groups.push_back({.command = 2U * player + 1,
                                  .owner = player,
                                  .members = {{.type = unit("militia"), .tile = {x, 30}}}});
            map.groupOrders.push_back({.group = player, .tile = {x, 40}, .direction = std::nullopt});
            map.centerScreens[player] = sim::TilePos{x, 12};
            map.houseLocks.push_back({.hand = player, .type = store, .mode = sim::HouseLock::Blocked});
            map.unitLocks.push_back({.hand = player, .type = static_cast<std::uint8_t>(unit("militia"))});
            map.tradeLocks.push_back({.hand = player, .ware = player});
            map.clearUps.push_back({.hand = player, .at = {x, 12}, .radius = 3});
            map.goals.push_back({.hand = player,
                                 .kind = content::MissionGoalKind::Victory,
                                 .condition = 3,
                                 .target = static_cast<std::uint8_t>((player + 1) % 3)});
        }
        map.units.push_back(
            {.command = 9, .type = unit("wolf"), .owner = sim::kNatureOwner, .tile = {60, 8}});
        for (std::uint8_t player = 0; player < 3; ++player) {
            map.terrain.setTileOverlay(player, 50, sim::TileOverlay::Road);
            map.terrain.setRoadOwner(player, 50, player);
        }
        map.alliances = {{.hand = 0, .other = 2, .alliance = sim::Alliance::Ally},
                         {.hand = 2, .other = 0, .alliance = sim::Alliance::Ally},
                         {.hand = 0, .other = 1, .alliance = sim::Alliance::Enemy}};
        map.aiSetups[2].emplace();
        document.meta.defaultHuman = 1;
        return document;
    }

}

TEST_CASE("Player edits undo to the start and redo to the end byte for byte", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document = EditorDocument::flat(32, 32, testing::rules());
    const std::string start = testing::fileBytes(document);
    std::vector<std::string> steps{start};
    const auto step = [&] { steps.push_back(testing::fileBytes(document)); };

    addPlayers(document, 1);
    step();
    addPlayers(document, 1);
    step();
    CHECK(document.player(0).color != document.player(1).color);
    set(document, 1,
        {.human = false, .ai = true, .color = {1, 2, 3}, .team = 2, .start = sim::TilePos{5, 6}});
    step();
    setTeam(document, 2, 2);
    step();
    REQUIRE(document.beginStroke().setDefaultHuman(2));
    document.endStroke();
    step();
    REQUIRE(document.beginStroke().removePlayer(0));
    document.endStroke();
    step();

    // Nothing to change is no step.
    set(document, 0, document.player(0));
    CHECK_FALSE(document.beginStroke().setDefaultHuman(0));
    document.endStroke();

    for (std::size_t i = steps.size() - 1; i-- > 0;) {
        REQUIRE(document.undo());
        CHECK(testing::fileBytes(document) == steps[i]);
    }
    CHECK_FALSE(document.canUndo());
    for (std::size_t i = 1; i < steps.size(); ++i) {
        REQUIRE(document.redo());
        CHECK(testing::fileBytes(document) == steps[i]);
    }
    CHECK_FALSE(document.canRedo());
}

TEST_CASE("Reveal edits undo to the start and redo to the end byte for byte", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document = EditorDocument::flat(32, 32, testing::rules());
    std::vector<std::string> steps{testing::fileBytes(document)};
    const auto edit = [&](const auto& change) {
        REQUIRE(change(document.beginStroke()));
        document.endStroke();
        steps.push_back(testing::fileBytes(document));
    };

    edit([](Stroke& stroke) { return stroke.setReveal(0, {5, 6}, 4); });
    edit([](Stroke& stroke) { return stroke.setRevealAll(0, true); });
    edit([](Stroke& stroke) { return stroke.setReveal(0, {5, 6}, 9); }); // in place of the first
    REQUIRE(document.data().map.clearUps.size() == 2);
    edit([](Stroke& stroke) { return stroke.removeReveal(0, {5, 6}); });
    edit([](Stroke& stroke) { return stroke.setRevealAll(0, false); });
    CHECK(document.data().map.clearUps.empty());

    for (std::size_t i = steps.size() - 1; i-- > 0;) {
        REQUIRE(document.undo());
        CHECK(testing::fileBytes(document) == steps[i]);
    }
    CHECK_FALSE(document.canUndo());
    for (std::size_t i = 1; i < steps.size(); ++i) {
        REQUIRE(document.redo());
        CHECK(testing::fileBytes(document) == steps[i]);
    }
}

TEST_CASE("Removing a middle player leaves a valid map with the later players moved down", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document(threePlayerMap(), testing::rules());
    CHECK(document.player(0).team == 1);
    CHECK(document.player(2).team == 1);
    const std::string before = testing::fileBytes(document);
    const PlayerSettings third = document.player(2);
    DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
    const auto matchesRebuilt = [&](const Change& change) {
        display.mirror(document.data(), change);
        display.settle();
        const DisplayWorld rebuilt(document.data(), testing::gameData().sim, content::testing::testLogger());
        CHECK(testing::stateHash(display.world()) == testing::stateHash(rebuilt.world()));
    };

    Stroke& stroke = document.beginStroke();
    REQUIRE(stroke.removePlayer(1));
    const Change removed = stroke.takeChange();
    document.endStroke();
    CHECK(removed.players);
    matchesRebuilt(removed);

    const content::MapDocument& data = document.data();
    REQUIRE(document.playerCount() == 2);
    CHECK(document.player(1) == third);
    CHECK(data.meta.defaultHuman == 0);
    CHECK(data.map.terrain.roadOwnerAt(0, 50) == 0);
    CHECK(data.map.terrain.roadOwnerAt(1, 50) == sim::kRoadOwnerNone);
    CHECK(data.map.terrain.roadOwnerAt(2, 50) == 1);
    REQUIRE(data.map.houses.size() == 2);
    CHECK(data.map.houses[1].owner == 1);
    CHECK(data.map.units.size() == 3);
    REQUIRE(data.map.groupOrders.size() == 2);
    CHECK(data.map.groupOrders[1].group == 1);
    CHECK(data.map.groupOrders[1].tile == sim::TilePos{40, 40});
    CHECK(data.map.alliances.size() == 2);
    CHECK(data.map.goals.size() == 1); // only the third player's goal is not about the removed one
    REQUIRE(data.map.unitLocks.size() == 2);
    CHECK(data.map.unitLocks[1].hand == 1);
    CHECK(data.map.tradeLocks ==
          std::vector<content::MissionTradeLock>{{.hand = 0, .ware = 0}, {.hand = 1, .ware = 2}});

    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "kr_mapdoc_players_test";
    const content::KrMapRules rules{.tiles = testing::gameData().import.tileDefinitions,
                                    .houses = testing::gameData().sim.houseTypes,
                                    .units = testing::gameData().sim.unitDefinitions.types,
                                    .wares = testing::gameData().sim.wares,
                                    .fieldStages = testing::gameData().sim.fieldStages,
                                    .playerColors = testing::gameData().import.playerColors};
    REQUIRE(content::writeKrMap(folder, "players", data, rules).empty());
    const auto read = content::readKrMap(folder / "players.krmap", rules);
    REQUIRE(read.document);
    CHECK(EditorDocument(*read.document, testing::rules()).player(1) == third);
    std::filesystem::remove_all(folder);

    const auto undone = document.undo();
    REQUIRE(undone);
    CHECK(testing::fileBytes(document) == before);
    matchesRebuilt(*undone);
    const auto redone = document.redo();
    REQUIRE(redone);
    matchesRebuilt(*redone);
}

TEST_CASE("Setting a house lock expands a release of all houses, and undo restores it", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    content::MapDocument start = EditorDocument::flat(16, 16, testing::rules()).data();
    start.map.houseLocks = {{.hand = 0, .mode = sim::HouseLock::Granted, .all = true}};
    EditorDocument document(start, testing::rules());
    const std::uint8_t school = typeOf(testing::gameData().sim.houseTypes.types, "school").id;
    const std::uint8_t store = typeOf(testing::gameData().sim.houseTypes.types, "store").id;
    const std::string before = testing::fileBytes(document);

    REQUIRE(document.beginStroke().setHouseLock(0, school, sim::HouseLock::Blocked));
    document.endStroke();
    CHECK(houseLock(document.data(), 0, school) == sim::HouseLock::Blocked);
    CHECK(houseLock(document.data(), 0, store) == sim::HouseLock::Granted);
    CHECK(std::ranges::none_of(document.data().map.houseLocks, &content::MissionHouseLock::all));

    REQUIRE(document.beginStroke().setHouseLock(0, school, sim::HouseLock::Default));
    document.endStroke();
    CHECK(houseLock(document.data(), 0, school) == sim::HouseLock::Default);
    CHECK(document.data().map.houseLocks.size() == testing::gameData().sim.houseTypes.types.size() - 1);

    REQUIRE(document.undo());
    REQUIRE(document.undo());
    CHECK(testing::fileBytes(document) == before);
}

TEST_CASE("Teams above four are saved, loaded and allied in a match", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const testing::GameData& data = testing::gameData();
    EditorDocument document = EditorDocument::flat(64, 64, testing::rules());
    addPlayers(document, 13);
    // Two players to a team, in order: a reopened map numbers its teams by their first member.
    for (std::uint8_t player = 0; player < 14; ++player) {
        setTeam(document, player, static_cast<std::uint8_t>(player / 2 + 1));
    }

    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "kr_mapdoc_teams_test";
    const content::KrMapRules rules{.tiles = data.import.tileDefinitions,
                                    .houses = data.sim.houseTypes,
                                    .units = data.sim.unitDefinitions.types,
                                    .wares = data.sim.wares,
                                    .fieldStages = data.sim.fieldStages,
                                    .playerColors = data.import.playerColors};
    REQUIRE(content::writeKrMap(folder, "teams", document.data(), rules).empty());
    const auto read = content::readKrMap(folder / "teams.krmap", rules);
    REQUIRE(read.document);
    const EditorDocument reopened(*read.document, testing::rules());
    for (std::uint8_t player = 0; player < 14; ++player) {
        CHECK(reopened.player(player).team == player / 2 + 1);
    }

    content::MatchRequest request;
    request.mapPath = folder / "teams.krmap";
    request.seed = 1;
    const content::AssembleResult match =
        content::assembleMatch(request, data.sim, data.import, content::testing::testLogger());
    INFO(match.error);
    REQUIRE(match.ok());
    const sim::World& world = match.setup->world;
    for (const std::uint8_t first : {std::uint8_t{8}, std::uint8_t{10}, std::uint8_t{12}}) {
        const auto second = static_cast<std::uint8_t>(first + 1);
        CHECK(world.alliance(first, second) == sim::Alliance::Ally);
        CHECK(world.alliance(second, first) == sim::Alliance::Ally);
        CHECK(world.alliance(first, 0) == sim::Alliance::Enemy);
    }
    std::filesystem::remove_all(folder);
}

TEST_CASE("A team change keeps the alliances of every pair consistent", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document = EditorDocument::flat(16, 16, testing::rules());
    addPlayers(document, 3);
    const auto allied = [&](std::uint8_t hand, std::uint8_t other) {
        return std::ranges::any_of(document.data().map.alliances, [&](const content::MissionAlliance& a) {
            return a.hand == hand && a.other == other && a.alliance == sim::Alliance::Ally;
        });
    };
    setTeam(document, 0, 1);
    setTeam(document, 1, 1);
    setTeam(document, 2, 1);
    setTeam(document, 3, 2);
    setTeam(document, 1, 2);
    for (std::uint8_t a = 0; a < 4; ++a) {
        for (std::uint8_t b = 0; b < 4; ++b) {
            if (a != b) {
                CHECK(allied(a, b) == (document.player(a).team == document.player(b).team));
            }
        }
    }
    CHECK(document.data().map.alliances.size() == 4);
}
