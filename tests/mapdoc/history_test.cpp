#include "mapdoc_support.hpp"

#include <kr/content/kr_map.hpp>
#include <kr/core/state_hasher.hpp>
#include <kr/mapdoc/compose.hpp>
#include <kr/mapdoc/new_map.hpp>
#include <kr/mapdoc/place.hpp>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace kr;
using namespace kr::mapdoc;

namespace {

    // Every byte the document's terrain stores, mine sites included.
    std::vector<std::uint8_t> terrainBytes(const sim::Terrain& terrain) {
        std::vector<std::uint8_t> bytes;
        for (const auto layer :
             {terrain.heights(), terrain.kinds(), terrain.objects(), terrain.overlays(), terrain.locks(),
              terrain.tileBases(), terrain.mineSites(), terrain.deposits()}) {
            bytes.insert(bytes.end(), layer.begin(), layer.end());
        }
        return bytes;
    }

    std::string fileBytes(const EditorDocument& document) {
        const std::filesystem::path folder =
            std::filesystem::temp_directory_path() / "kr_mapdoc_history_test";
        const testing::GameData& data = testing::gameData();
        const content::KrMapRules rules{.tiles = data.import.tileDefinitions,
                                        .houses = data.sim.houseTypes,
                                        .units = data.sim.unitDefinitions.types,
                                        .wares = data.sim.wares,
                                        .fieldStages = data.sim.fieldStages,
                                        .playerColors = data.import.playerColors};
        const auto issues = content::writeKrMap(folder, "history", document.data(), rules);
        REQUIRE(issues.empty());
        std::string bytes;
        for (const char* name : {"history.krmap", "history.krlayers"}) {
            std::ifstream file(folder / name, std::ios::binary);
            REQUIRE(file);
            bytes.append(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
        }
        std::filesystem::remove_all(folder);
        return bytes;
    }

    std::uint64_t stateHash(const sim::World& world) {
        core::StateHasher hasher;
        world.hashState(hasher);
        return hasher.value();
    }

    void show(EditorDocument& document, DisplayWorld& display, const std::optional<Change>& change) {
        REQUIRE(change);
        display.mirror(document.data(), *change);
        display.settle();
    }

}

TEST_CASE("Undo to the start and redo to the end give the document back exactly", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document = EditorDocument::flat(16, 16, testing::rules());
    const std::vector<std::uint8_t> start = terrainBytes(document.data().map.terrain);
    const std::string startFile = fileBytes(document);

    Stroke& first = document.beginStroke();
    TileState tile = first.tile(3, 3);
    tile.object = 1;
    tile.tileBase = sim::kTileBaseSet | 3;
    tile.mineSite = sim::kMineSiteIron;
    first.setTile(3, 3, tile);
    tile.object = 2;
    first.setTile(3, 3, tile); // revisited: the first old value stays
    first.setHeight(0, 0, 40);
    first.setHeight(16, 16, 90);
    first.setHeight(16, 16, 100);
    document.endStroke();
    const std::vector<std::uint8_t> middle = terrainBytes(document.data().map.terrain);

    Stroke& second = document.beginStroke();
    TileState other = second.tile(3, 3);
    other.object = sim::Terrain::kNoObject;
    other.tileBase = sim::kTileBaseNone;
    other.mineSite = 0;
    second.setTile(3, 3, other);
    second.setHeight(16, 16, 5);
    document.endStroke();
    const std::vector<std::uint8_t> end = terrainBytes(document.data().map.terrain);
    const std::string endFile = fileBytes(document);

    REQUIRE(document.undo());
    CHECK(terrainBytes(document.data().map.terrain) == middle);
    REQUIRE(document.undo());
    CHECK(terrainBytes(document.data().map.terrain) == start);
    CHECK(fileBytes(document) == startFile);
    CHECK_FALSE(document.undo());
    REQUIRE(document.redo());
    CHECK(terrainBytes(document.data().map.terrain) == middle);
    REQUIRE(document.redo());
    CHECK(terrainBytes(document.data().map.terrain) == end);
    CHECK(fileBytes(document) == endFile);
    CHECK_FALSE(document.redo());
}

TEST_CASE("Replacing the map undoes and redoes to the same files and teams", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const auto setTeam = [](Stroke& stroke, const EditorDocument& document, std::uint8_t player,
                            std::uint8_t team) {
        PlayerSettings settings = document.player(player);
        settings.team = team;
        stroke.setPlayer(player, settings);
    };

    // A team of one, which the alliances of the map do not hold.
    EditorDocument document = EditorDocument::flat(16, 16, testing::rules());
    Stroke& own = document.beginStroke();
    setTeam(own, document, 0, 2);
    document.endStroke();
    const std::string before = fileBytes(document);

    EditorDocument other = EditorDocument::flat(16, 16, testing::rules());
    Stroke& allies = other.beginStroke();
    REQUIRE(allies.addPlayer());
    setTeam(allies, other, 0, 3);
    setTeam(allies, other, 1, 3);
    allies.setHeight(5, 5, 30);
    other.endStroke();
    content::MapDocument replacement = other.data();
    replacement.meta.title = "Not kept";

    const std::optional<Change> change = document.replaceMap(std::move(replacement));
    REQUIRE(change);
    CHECK(change->replaced);
    CHECK_FALSE(change->resized);
    CHECK(document.data().meta.title.empty());
    REQUIRE(document.playerCount() == 2);
    CHECK(document.player(0).team == 1);
    CHECK(document.player(1).team == 1);
    const std::string after = fileBytes(document);

    REQUIRE(document.undo());
    CHECK(fileBytes(document) == before);
    CHECK(document.playerCount() == 1);
    CHECK(document.player(0).team == 2);
    REQUIRE(document.redo());
    CHECK(fileBytes(document) == after);
    CHECK(document.player(1).team == 1);
}

TEST_CASE("The map's fog setting undoes and redoes to the same file", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document = EditorDocument::flat(8, 8, testing::rules());
    const std::string startFile = fileBytes(document);
    document.beginStroke().setMapFog({.dynamic = false, .locked = true});
    document.endStroke();
    const std::string endFile = fileBytes(document);
    CHECK(endFile != startFile);
    REQUIRE(document.undo());
    CHECK(fileBytes(document) == startFile);
    REQUIRE(document.redo());
    CHECK(fileBytes(document) == endFile);
}

TEST_CASE("Only a stroke that changed something drops redo, and an open one blocks the history", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document = EditorDocument::flat(8, 8, testing::rules());
    document.beginStroke().setHeight(1, 1, 10);
    document.endStroke();
    REQUIRE(document.undo());
    const std::uint64_t revision = document.revision();

    Stroke& unchanged = document.beginStroke();
    unchanged.setHeight(2, 2, 10);
    unchanged.setHeight(2, 2, 0);
    CHECK_FALSE(document.undo());
    CHECK_FALSE(document.redo());
    CHECK(document.strokeOpen());
    document.endStroke();
    CHECK(document.revision() == revision);
    REQUIRE(document.redo());
    CHECK(document.data().map.terrain.heightAt(1, 1) == 10);

    REQUIRE(document.undo());
    document.beginStroke().setHeight(3, 3, 20);
    document.endStroke();
    CHECK_FALSE(document.redo());
}

TEST_CASE("The history forgets its oldest steps", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document = EditorDocument::flat(8, 8, testing::rules());
    for (std::size_t step = 0; step <= kMaxHistorySteps; ++step) {
        document.beginStroke().setHeight(0, 0, static_cast<std::uint8_t>(step % 2 + 1));
        document.endStroke();
    }
    std::size_t undone = 0;
    while (document.undo()) {
        ++undone;
    }
    CHECK(undone == kMaxHistorySteps);
    CHECK(document.data().map.terrain.heightAt(0, 0) == 1); // as the dropped first step left it
}

TEST_CASE("The display world after undo equals one built from the document", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document = EditorDocument::flat(16, 16, testing::rules());
    DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
    const auto rebuiltHash = [&] {
        return stateHash(
            DisplayWorld(document.data(), testing::gameData().sim, content::testing::testLogger()).world());
    };
    // Not a tree: a rebuilt world registers the trees it finds and a mirrored one does not.
    int rock = 0;
    while (rock < sim::Terrain::kNoObject &&
           !display.world().passabilityRules().allBlocked(static_cast<std::uint8_t>(rock))) {
        ++rock;
    }
    REQUIRE(rock < sim::Terrain::kNoObject);
    const auto walkable = [&] {
        return display.world().passability().passable(8, 8, sim::Passability::Walk);
    };

    Stroke& stroke = document.beginStroke();
    TileState tile = stroke.tile(8, 8);
    tile.object = static_cast<std::uint8_t>(rock);
    stroke.setTile(8, 8, tile);
    TileState road = stroke.tile(2, 2);
    road.overlay = static_cast<std::uint8_t>(sim::TileOverlay::Road);
    stroke.setTile(2, 2, road);
    for (std::int32_t x = 4; x <= 12; ++x) {
        stroke.setHeight(x, 12, 200);
    }
    display.mirror(document.data(), stroke.takeChange());
    display.settle();
    document.endStroke();
    REQUIRE_FALSE(walkable());
    CHECK(stateHash(display.world()) == rebuiltHash());

    show(document, display, document.undo());
    CHECK(walkable());
    CHECK(stateHash(display.world()) == rebuiltHash());

    show(document, display, document.redo());
    CHECK_FALSE(walkable());
    CHECK(stateHash(display.world()) == rebuiltHash());
}

TEST_CASE("Strokes and a resize keep the flat map composed from the layers, and undo gives both back",
          "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document = newMap({.width = 40, .height = 40, .seed = 3}, testing::rules());
    DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());

    // The layers as they are, which must give the flat map, and the files the flat map saves as.
    struct Snapshot {
        std::string file;
        LayerStack layers;
    };
    const auto snapshot = [&] {
        content::MapDocument composed = document.data();
        CHECK(composeMap(document.layers(), composed, testing::rules()).terrain.empty());
        return Snapshot{testing::fileBytes(document), document.layers()};
    };
    std::vector<Snapshot> steps{snapshot()};
    const auto step = [&](auto&& edit) {
        Stroke& stroke = document.beginStroke();
        edit(stroke);
        display.mirror(document.data(), stroke.takeChange());
        display.settle();
        document.endStroke();
        steps.push_back(snapshot());
    };
    const auto dab = [&](const Brush& brush, sim::TilePos centre, bool erase = false) {
        step([&](Stroke& stroke) {
            paint(stroke, display.world(), brush, {.size = 7, .radius = 4}, centre, 200, erase);
        });
    };

    const sim::Terrain& terrain = document.data().map.terrain;
    dab(KindBrush{sim::TerrainKind::Water}, {8, 8});
    dab(KindBrush{sim::TerrainKind::Stone}, {24, 24});
    dab(HeightBrush{.mode = HeightMode::Raise, .unitsPerSecond = 100}, {24, 24});
    dab(HeightBrush{.mode = HeightMode::Smooth, .unitsPerSecond = 100}, {24, 24});
    dab(HeightBrush{.mode = HeightMode::Constant, .level = 50}, {32, 8});
    CHECK(terrain.heightAt(32, 8) == 50);
    dab(HeightBrush{.mode = HeightMode::Lower, .unitsPerSecond = 100}, {32, 8});
    CHECK(terrain.heightAt(32, 8) == 30);
    dab(KindBrush{sim::TerrainKind::Coal}, {24, 24});
    dab(KindBrush{sim::TerrainKind::Grass}, {24, 24});
    CHECK(terrain.targetAt(24, 24) == terrain.heightAt(24, 24));
    dab(ObjectBrush{.object = 1}, {8, 32});
    step([&](Stroke& stroke) {
        CHECK(placeField(stroke, display.world(), 0, {8, 32}, sim::FieldKind::Corn, 0));
    });
    dab(ObjectBrush{.object = 1}, {8, 32}, true);

    const auto walk = [&] {
        for (std::size_t i = steps.size() - 1; i-- > 0;) {
            INFO("undo to " << i);
            REQUIRE(document.undo());
            CHECK(testing::fileBytes(document) == steps[i].file);
            CHECK(document.layers().base == steps[i].layers.base);
            CHECK(document.layers().layers == steps[i].layers.layers);
        }
        for (std::size_t i = 1; i < steps.size(); ++i) {
            INFO("redo to " << i);
            REQUIRE(document.redo());
            CHECK(testing::fileBytes(document) == steps[i].file);
            CHECK(document.layers().layers == steps[i].layers.layers);
        }
    };
    REQUIRE(document.resize({.left = 3, .top = -2, .right = -1, .bottom = 4}));
    steps.push_back(snapshot());
    walk();
}