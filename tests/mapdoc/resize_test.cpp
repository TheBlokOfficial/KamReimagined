#include "mapdoc_support.hpp"

#include <kr/content/kr_map.hpp>
#include <kr/content/match_assembly.hpp>
#include <kr/mapdoc/map_file.hpp>
#include <kr/mapdoc/resize.hpp>

#include <algorithm>
#include <chrono>
#include <filesystem>

using namespace kr;
using namespace kr::mapdoc;

namespace {

    std::uint8_t houseType(const char* key) {
        const auto& types = testing::gameData().sim.houseTypes.types;
        const auto found = std::ranges::find(types, key, &data::HouseTypeDefinition::key);
        REQUIRE(found != types.end());
        return found->id;
    }

    sim::UnitType unitType(std::string_view key) {
        const auto& types = testing::gameData().sim.unitDefinitions.types.types;
        const auto found = std::ranges::find(types, key, &data::UnitTypeDefinition::key);
        REQUIRE(found != types.end());
        return static_cast<sim::UnitType>(found - types.begin());
    }

    // A 40 x 40 map with something of every kind the format holds, part of it within 4 tiles of the
    // left edge.
    content::MapDocument fullMap() {
        content::MapDocument document = EditorDocument::flat(40, 40, testing::rules()).data();
        content::OriginalMap& map = document.map;
        document.meta.locations = {{.human = true}, {.classicAi = true}};

        for (std::int32_t x = 0; x < 40; ++x) {
            map.terrain.setTileOverlay(x, 4, sim::TileOverlay::Road);
            map.terrain.setRoadOwner(x, 4, 0);
        }
        // A mountain that reaches the left edge, over sand, and coal at the right one.
        for (std::int32_t y = 28; y <= 32; ++y) {
            map.terrain.setVertexKind(0, y, sim::TerrainKind::Stone);
            map.terrain.setVertexGround(0, y, sim::TerrainKind::Sand);
            map.terrain.setVertexHeight(0, y, 90);
            map.terrain.setVertexTarget(0, y, 20);
            map.terrain.setVertexKind(40, y, sim::TerrainKind::Coal);
        }
        map.terrain.setTileObject(7, 7, 0);
        map.terrain.setDeposit(2, 29, 3);
        map.look.styles.assign(std::size_t{40} * 40, 0);
        map.look.styles[41] = data::kTileStylePlain;

        map.houses = {
            {.type = houseType("store"), .owner = 0, .x = 10, .y = 12},
            {.type = houseType("barracks"), .owner = 1, .x = 30, .y = 20, .rallyPoint = sim::TilePos{33, 25}},
            {.type = houseType("store"), .owner = 1, .x = 2, .y = 36}};
        map.units = {{.command = 0, .type = unitType("serf"), .owner = 0, .tile = {20, 30}},
                     {.command = 1, .type = unitType("serf"), .owner = 1, .tile = {1, 10}}};
        const sim::UnitType militia = unitType("militia");
        map.groups = {{.command = 2,
                       .owner = 1,
                       .unitsPerRow = 2,
                       .members = {{militia, {2, 16}, 2000}, {militia, {8, 16}, 2000}}},
                      {.command = 3, .owner = 0, .unitsPerRow = 1, .members = {{militia, {1, 22}, 2000}}},
                      {.command = 4, .owner = 0, .unitsPerRow = 1, .members = {{militia, {24, 24}, 2000}}}};
        map.groupOrders = {{.group = 1, .tile = {15, 15}, .direction = {}},
                           {.group = 2, .tile = {26, 26}, .direction = {}}};
        map.fields = {{.tile = {1, 20}, .kind = sim::FieldKind::Corn},
                      {.tile = {20, 20}, .kind = sim::FieldKind::Corn}};
        map.clearUps = {{.hand = 0, .at = {25, 25}, .radius = 5},
                        {.hand = 0, .at = {2, 25}, .radius = 30},
                        {.hand = 1, .all = true, .at = {}}};
        map.centerScreens[0] = sim::TilePos{12, 12};
        map.centerScreens[1] = sim::TilePos{2, 2};
        data::AiSetup ai;
        ai.startX = 30;
        ai.startY = 20;
        ai.defence = {{.x = 2, .y = 2}, {.x = 28, .y = 28}};
        ai.attacks = {{.target = data::AiAttackTarget::Position, .x = 12, .y = 12}};
        map.aiSetups[1] = ai;
        return document;
    }

}

TEST_CASE("A grown map cut back gives the same files, and undo restores them", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document(fullMap(), testing::rules());
    const std::string original = testing::fileBytes(document);

    REQUIRE(document.resize({.left = 8, .top = 5, .right = 3, .bottom = 11}));
    const content::OriginalMap& map = document.data().map;
    CHECK(map.terrain.width() == 51);
    CHECK(map.houses.front().x == 18);
    REQUIRE(map.clearUps.size() == 3);
    CHECK(map.clearUps.front().at == sim::TilePos{33, 30});
    const std::string grown = testing::fileBytes(document);
    REQUIRE(document.resize({.left = -8, .top = -5, .right = -3, .bottom = -11}));
    CHECK(testing::fileBytes(document) == original);

    // A stroke on the larger size, to be undone across the change of size.
    REQUIRE(document.undo());
    Stroke& stroke = document.beginStroke();
    stroke.setHeight(45, 45, 60);
    document.endStroke();
    REQUIRE(document.undo());
    CHECK(testing::fileBytes(document) == grown);
    const std::optional<Change> back = document.undo();
    REQUIRE(back);
    CHECK(back->resized);
    CHECK(back->moved == sim::TilePos{-8, -5});
    CHECK(testing::fileBytes(document) == original);
    CHECK_FALSE(document.unsaved());
    REQUIRE(document.redo());
    CHECK(testing::fileBytes(document) == grown);
}

TEST_CASE("A cut removes what crosses the edge and leaves a map that plays", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const testing::GameData& data = testing::gameData();
    const content::MapDocument before = fullMap();
    const MapResize cut{.left = -4, .right = -2, .bottom = -3};
    // The store at the left edge, a serf, two warriors and the second player's start; the field, reveal,
    // march order and defence position near the left edge.
    CHECK(resizeLoss(before, cut, data.sim.houseTypes) == ResizeLoss{.houses = 1,
                                                                     .units = 3,
                                                                     .starts = 1,
                                                                     .fields = 1,
                                                                     .reveals = 1,
                                                                     .marchOrders = 1,
                                                                     .defencePositions = 1});

    EditorDocument document(before, testing::rules());
    REQUIRE(document.resize(cut));
    const content::OriginalMap& map = document.data().map;
    CHECK(map.houses.size() == 2);
    CHECK(map.units.size() == 1);
    REQUIRE(map.groups.size() == 2);
    CHECK(map.groups.front().members.size() == 1);
    REQUIRE(map.groupOrders.size() == 1);
    CHECK(map.groupOrders.front().group == 1);
    CHECK(map.fields.size() == 1);
    CHECK_FALSE(map.centerScreens[1]);
    CHECK(map.clearUps.size() == 2);
    CHECK(map.aiSetups[1]->defence.size() == 1);
    CHECK(document.playerCount() == 2);

    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "kr_mapdoc_resize_test";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    // Writing validates the map.
    for (const auto& issue : saveNewMap(document.data(), dir, "Cut", testing::rules())) {
        FAIL_CHECK(issue.where << ": " << issue.message);
    }
    content::MatchRequest request;
    request.mapPath = dir / "Cut" / "Cut.krmap";
    request.seed = 1;
    const content::AssembleResult match =
        content::assembleMatch(request, data.sim, data.import, content::testing::testLogger());
    CHECK(match.error.empty());
    std::filesystem::remove_all(dir);
}

TEST_CASE("Ground added beside a mountain is the ground beneath it", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const content::MapDocument grown = resizedMap(fullMap(), {.left = 2}, testing::rules());
    const sim::Terrain& terrain = grown.map.terrain;
    CHECK(terrain.kindAt(0, 30) == sim::TerrainKind::Sand);
    CHECK(terrain.heightAt(0, 30) == 20);
    CHECK(terrain.targetAt(0, 30) == 20);
    CHECK(terrain.kindAt(2, 30) == sim::TerrainKind::Stone);
}

TEST_CASE("Places on the last vertex column and row survive a resize", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    content::MapDocument document = fullMap();
    document.map.centerScreens[0] = sim::TilePos{40, 12};
    document.map.groupOrders = {{.group = 1, .tile = {15, 40}, .direction = {}}};
    document.map.clearUps = {{.hand = 0, .at = {40, 40}, .radius = 5}};

    const content::MapDocument resized = resizedMap(document, {.top = 2}, testing::rules());
    CHECK(resized.map.centerScreens[0] == sim::TilePos{40, 14});
    REQUIRE(resized.map.groupOrders.size() == 1);
    CHECK(resized.map.groupOrders.front().tile == sim::TilePos{15, 42});
    REQUIRE(resized.map.clearUps.size() == 1);
    CHECK(resized.map.clearUps.front().at == sim::TilePos{40, 42});
}

// Hidden: prints how long applying takes.
TEST_CASE("Time to resize a full 256 map", "[.measure][mapdoc]") {
    content::MapDocument document = EditorDocument::flat(256, 256, testing::rules()).data();
    document.map.houses = fullMap().map.houses;
    for (std::int32_t i = 0; i < 1000; ++i) {
        document.map.fields.push_back({.tile = {i % 250, 100 + i / 250}, .kind = sim::FieldKind::Corn});
    }
    EditorDocument editor(document, testing::rules());
    DisplayWorld display(editor.data(), testing::gameData().sim, content::testing::testLogger());
    const auto start = std::chrono::steady_clock::now();
    const std::optional<Change> change = editor.resize({.left = -1});
    const auto resized = std::chrono::steady_clock::now();
    REQUIRE(change);
    display.mirror(editor.data(), *change);
    const auto mirrored = std::chrono::steady_clock::now();
    const auto ms = [](auto span) {
        return std::chrono::duration_cast<std::chrono::milliseconds>(span).count();
    };
    WARN("document " << ms(resized - start) << " ms, display world " << ms(mirrored - resized) << " ms");
}
