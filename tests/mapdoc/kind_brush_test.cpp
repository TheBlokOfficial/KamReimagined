#include "mapdoc_support.hpp"

#include <kr/content/kr_map.hpp>
#include <kr/content/mine_sites.hpp>
#include <kr/mapdoc/map_file.hpp>
#include <kr/sim/build_query.hpp>
#include <kr/sim/ore_dig.hpp>
#include <kr/sim/world_save.hpp>

#include <array>
#include <string>
#include <utility>
#include <vector>

using namespace kr;
using namespace kr::mapdoc;
using kr::mapdoc::testing::fileBytes;
using kr::mapdoc::testing::kEdge;
using kr::mapdoc::testing::stateHash;

namespace {

    using Kind = sim::TerrainKind;

    // The furnished map as a converted one could be: a saved look, a base override and a mine site that
    // only the tile's picture explains, and a deposit on a slope.
    content::MapDocument convertedMap() {
        content::MapDocument document = testing::furnishedMap();
        sim::Terrain& terrain = document.map.terrain;
        for (std::int32_t y = 0; y <= kEdge; ++y) {
            for (std::int32_t x = 0; x <= kEdge; ++x) {
                terrain.setVertexHeight(x, y, static_cast<std::uint8_t>(y * 2));
            }
        }
        terrain.resetGround();
        document.meta.locations = {{.human = true}}; // the storehouse needs an owner to be saved
        document.map.look.looks.assign(static_cast<std::size_t>(kEdge * kEdge), {.baseTile = 0xFFFF});
        document.map.look.kindSnapshot.assign(terrain.kinds().begin(), terrain.kinds().end());
        terrain.setTileBase(6, 24, sim::kTileBaseSet | 3);
        terrain.setMineSite(6, 24, sim::kMineSiteIron);
        terrain.setDeposit(24, 24, sim::encodeDeposit({data::DepositResource::Coal, 3, false}));
        return document;
    }

    void sample(EditorDocument& document, DisplayWorld& display, Stroke& stroke, Kind kind, Shape shape,
                std::int32_t size, sim::TilePos centre) {
        paint(stroke, display.world(), KindBrush{kind}, {.shape = shape, .size = size}, centre, 16, false);
        display.mirror(document.data(), stroke.takeChange());
        display.settle();
    }

    // Every tile with a corner inside the painted square holds the mine sites of its corners.
    void checkMineSites(const sim::Terrain& terrain, std::int32_t from, std::int32_t to) {
        const testing::GameData& data = testing::gameData();
        for (std::int32_t y = from - 1; y <= to; ++y) {
            for (std::int32_t x = from - 1; x <= to; ++x) {
                INFO("tile " << x << ", " << y);
                CHECK(terrain.mineSiteAt(x, y) ==
                      content::mineSiteFromCorners({terrain.kindAt(x, y), terrain.kindAt(x + 1, y),
                                                    terrain.kindAt(x + 1, y + 1), terrain.kindAt(x, y + 1)},
                                                   data.sim.terrainKinds, data.import.tileDefinitions));
            }
        }
    }

}

TEST_CASE("Kind strokes undo and redo to the same file, and the display world follows", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document(convertedMap(), testing::rules());
    DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
    const auto rebuiltHash = [&] {
        return stateHash(
            DisplayWorld(document.data(), testing::gameData().sim, content::testing::testLogger()).world());
    };
    const std::string start = fileBytes(document);

    // Iron beside the imported site, over itself and over a part of it, then a mountain over the deposit.
    Stroke& first = document.beginStroke();
    sample(document, display, first, Kind::Iron, Shape::Square, 5, {6, 23});
    sample(document, display, first, Kind::IronMount, Shape::Square, 3, {6, 23});
    sample(document, display, first, Kind::Stone, Shape::Circle, 7, {24, 24});
    document.endStroke();
    const std::string middle = fileBytes(document);
    const auto replaced = sim::decodeDeposit(document.data().map.terrain.depositAt(24, 24));
    REQUIRE(replaced); // the coal is gone with its ground, and the painted stone holds its own
    CHECK(replaced->resource == data::DepositResource::Stone);
    CHECK(stateHash(display.world()) == rebuiltHash());

    Stroke& second = document.beginStroke();
    sample(document, display, second, Kind::Grass, Shape::Square, 7, {6, 23});
    sample(document, display, second, Kind::Grass, Shape::Circle, 7, {24, 24});
    document.endStroke();
    const std::string end = fileBytes(document);
    CHECK(stateHash(display.world()) == rebuiltHash());

    const auto show = [&](const std::optional<Change>& change) {
        REQUIRE(change);
        display.mirror(document.data(), *change);
        display.settle();
        CHECK(stateHash(display.world()) == rebuiltHash());
    };
    show(document.undo());
    CHECK(fileBytes(document) == middle);
    show(document.undo());
    CHECK(fileBytes(document) == start);
    show(document.redo());
    CHECK(fileBytes(document) == middle);
    show(document.redo());
    CHECK(fileBytes(document) == end);
}

TEST_CASE("Undo restores the mine site of a tile whose site a kind stroke left unchanged", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document = EditorDocument::flat(16, 16, testing::rules());
    DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
    const sim::Terrain& terrain = document.data().map.terrain;

    Stroke& first = document.beginStroke();
    sample(document, display, first, Kind::Iron, Shape::Square, 3, {6, 5});
    document.endStroke();
    checkMineSites(terrain, 5, 8);
    // The foot of the painted rows.
    REQUIRE(terrain.mineSiteAt(6, 7) == sim::kMineSiteIron);
    const std::string painted = fileBytes(document);

    // A top corner of the foot changes to the other iron kind, which leaves the site as it was.
    Stroke& second = document.beginStroke();
    sample(document, display, second, Kind::IronMount, Shape::Circle, 0, {6, 7});
    document.endStroke();
    CHECK(terrain.mineSiteAt(6, 7) == sim::kMineSiteIron);
    REQUIRE(document.undo());
    CHECK(fileBytes(document) == painted);
    checkMineSites(terrain, 5, 8);
}

TEST_CASE("A painted mountain keeps the ground beneath", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document = EditorDocument::flat(16, 16, testing::rules());
    DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
    const sim::Terrain& terrain = document.data().map.terrain;

    Stroke& stroke = document.beginStroke();
    sample(document, display, stroke, Kind::Dirt, Shape::Circle, 0, {8, 8});
    sample(document, display, stroke, Kind::Stone, Shape::Circle, 0, {8, 8});
    stroke.setHeight(8, 8, 90); // the mountain's own height
    sample(document, display, stroke, Kind::GoldMount, Shape::Circle, 0, {8, 8});
    CHECK(terrain.groundAt(8, 8) == Kind::Dirt);
    CHECK(terrain.targetAt(8, 8) == 0);

    // A look-less map cannot be saved with a Custom vertex.
    sample(document, display, stroke, Kind::Dirt, Shape::Circle, 0, {8, 8});
    sample(document, display, stroke, Kind::Custom, Shape::Circle, 0, {8, 8});
    CHECK(terrain.kindAt(8, 8) == Kind::Dirt);
    CHECK(terrain.groundAt(8, 8) == Kind::Dirt);
    document.endStroke();
}

// An imported map holds ore and rock with the same kind as their ground; digging would then uncover rock.
TEST_CASE("Painting over a mountain stored as its own ground lays grass beneath", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    content::MapDocument imported = EditorDocument::flat(16, 16, testing::rules()).data();
    const std::array<std::pair<Kind, Kind>, 3> cases{
        {{Kind::Iron, Kind::Stone}, {Kind::Stone, Kind::Stone}, {Kind::Iron, Kind::Coal}}};
    for (std::int32_t i = 0; i < 3; ++i) {
        imported.map.terrain.setVertexKind(4 * i + 2, 8, cases[static_cast<std::size_t>(i)].first);
        imported.map.terrain.setVertexGround(4 * i + 2, 8, cases[static_cast<std::size_t>(i)].first);
    }

    EditorDocument document(imported, testing::rules());
    Stroke& stroke = document.beginStroke();
    for (std::int32_t i = 0; i < 3; ++i) {
        stroke.setKind(4 * i + 2, 8, cases[static_cast<std::size_t>(i)].second);
        CHECK(document.data().map.terrain.groundAt(4 * i + 2, 8) == Kind::Grass);
    }
    document.endStroke();
}

TEST_CASE("Coal lies flat on the ground it keeps", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document = EditorDocument::flat(16, 16, testing::rules());
    DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
    const sim::Terrain& terrain = document.data().map.terrain;

    Stroke& stroke = document.beginStroke();
    sample(document, display, stroke, Kind::Dirt, Shape::Circle, 0, {8, 8});
    sample(document, display, stroke, Kind::Coal, Shape::Circle, 0, {8, 8});
    stroke.setHeight(8, 8, 60);
    CHECK(terrain.groundAt(8, 8) == Kind::Dirt);
    CHECK(terrain.targetAt(8, 8) == 60);

    // Stone over coal starts its mountain from where the coal lies.
    sample(document, display, stroke, Kind::Stone, Shape::Circle, 0, {8, 8});
    CHECK(terrain.groundAt(8, 8) == Kind::Dirt);
    CHECK(terrain.targetAt(8, 8) == 60);
    stroke.setHeight(8, 8, 90);
    CHECK(terrain.targetAt(8, 8) == 60);

    sample(document, display, stroke, Kind::Coal, Shape::Circle, 0, {8, 8});
    CHECK(terrain.groundAt(8, 8) == Kind::Dirt);
    CHECK(terrain.targetAt(8, 8) == 90);
    document.endStroke();
}

TEST_CASE("A house, road and field over painted water are kept by a save and by a match", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const content::SimData& data = testing::gameData().sim;
    EditorDocument document(testing::furnishedMap(), testing::rules());
    DisplayWorld display(document.data(), data, content::testing::testLogger());
    const sim::Terrain& terrain = document.data().map.terrain;
    const std::string dry = fileBytes(document);

    // Two brushes wide enough for the storehouse, the road row and the corn field.
    Stroke& stroke = document.beginStroke();
    sample(document, display, stroke, Kind::Water, Shape::Square, kMaxBrushSize, {10, 8});
    sample(document, display, stroke, Kind::Water, Shape::Square, kMaxBrushSize, {20, 20});
    document.endStroke();
    for (const sim::TilePos tile : {sim::TilePos{10, 12}, sim::TilePos{10, 4}, sim::TilePos{20, 20}}) {
        INFO("tile " << tile.x << ", " << tile.y);
        CHECK(terrain.kindAt(tile.x, tile.y) == Kind::Water);
    }
    const std::string wet = fileBytes(document);
    REQUIRE(document.undo());
    CHECK(fileBytes(document) == dry);
    REQUIRE(document.redo());
    CHECK(fileBytes(document) == wet);

    const std::filesystem::path maps = std::filesystem::temp_directory_path() / "kr_mapdoc_wet_test";
    std::filesystem::remove_all(maps);
    REQUIRE(saveNewMap(document.data(), maps, "Wet", testing::rules()).empty());
    content::KrMapReadResult read = content::readKrMap(
        maps / "Wet" / "Wet.krmap", {.tiles = testing::gameData().import.tileDefinitions,
                                     .houses = data.houseTypes,
                                     .units = data.unitDefinitions.types,
                                     .wares = data.wares,
                                     .fieldStages = data.fieldStages,
                                     .playerColors = testing::gameData().import.playerColors});
    std::filesystem::remove_all(maps);
    REQUIRE(read.ok());

    sim::World match = content::buildWorld(read.document->map, data, 1, content::testing::testLogger());
    for (int tick = 0; tick < 3000; ++tick) {
        match.tick();
    }
    CHECK_FALSE(match.houseAt({10, 12}).empty());
    CHECK(match.fieldAt({20, 20}));
    CHECK(match.terrain().overlayAt(10, 4) == sim::TileOverlay::Road);
    sim::World loaded = content::makeRulesWorld(data, 1);
    CHECK(sim::loadWorld(sim::saveWorld(match), loaded) == core::ReadError::None);
}

TEST_CASE("Painted ore is mineable, survives a save and goes with an undo", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const content::SimData& data = testing::gameData().sim;
    const content::KrMapRules readRules{.tiles = testing::gameData().import.tileDefinitions,
                                        .houses = data.houseTypes,
                                        .units = data.unitDefinitions.types,
                                        .wares = data.wares,
                                        .fieldStages = data.fieldStages,
                                        .playerColors = testing::gameData().import.playerColors};
    using Resource = data::DepositResource;
    for (const auto& [kind, resource] :
         {std::pair{Kind::Stone, Resource::Stone}, std::pair{Kind::Coal, Resource::Coal},
          std::pair{Kind::Iron, Resource::Iron}, std::pair{Kind::Gold, Resource::Gold}}) {
        INFO("kind " << static_cast<int>(kind));
        EditorDocument document = EditorDocument::flat(32, 32, testing::rules());
        DisplayWorld display(document.data(), data, content::testing::testLogger());
        const std::string start = fileBytes(document);

        Stroke& stroke = document.beginStroke();
        sample(document, display, stroke, kind, Shape::Square, 9, {16, 14});
        document.endStroke();
        const auto deposit = sim::decodeDeposit(document.data().map.terrain.depositAt(16, 14));
        REQUIRE(deposit);
        CHECK(deposit->resource == resource);

        const std::filesystem::path maps = std::filesystem::temp_directory_path() / "kr_mapdoc_ore_test";
        std::filesystem::remove_all(maps);
        REQUIRE(saveNewMap(document.data(), maps, "Ore", testing::rules()).empty());
        const content::KrMapReadResult read = content::readKrMap(maps / "Ore" / "Ore.krmap", readRules);
        REQUIRE(read.ok());
        const sim::Terrain& loaded = read.document->map.terrain;
        CHECK(std::ranges::equal(loaded.deposits(), document.data().map.terrain.deposits()));

        // The game's own rule for a mine: a place to build it whose work area holds ore to dig. Stone is
        // cut by a quarry's worker wherever the deposit lies.
        if (resource != Resource::Stone) {
            const DisplayWorld match(*read.document, data, content::testing::testLogger());
            bool usable = false;
            for (std::size_t type = 0; type < data.houseEconomy.size(); ++type) {
                const std::optional<data::OreArea>& area = data.houseEconomy[type].oreArea;
                if (!area || area->ore != resource) {
                    continue;
                }
                for (std::int32_t y = 0; y < 32 && !usable; ++y) {
                    for (std::int32_t x = 0; x < 32 && !usable; ++x) {
                        usable = sim::checkHousePlan(match.world(), sim::BuildQueryInputs{}, 0,
                                                     static_cast<std::uint8_t>(type), x, y)
                                     .valid &&
                                 !sim::oreCandidates(match.world().terrain(), {x, y}, *area).empty();
                    }
                }
            }
            CHECK(usable);
        }

        REQUIRE(document.undo());
        CHECK(fileBytes(document) == start);
    }
}

TEST_CASE("Painted ore is richest in the middle of a round and of a square brush", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    for (const Shape shape : {Shape::Square, Shape::Circle}) {
        INFO("shape " << static_cast<int>(shape));
        EditorDocument document = EditorDocument::flat(32, 32, testing::rules());
        DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
        Stroke& stroke = document.beginStroke();
        sample(document, display, stroke, Kind::Coal, shape, 9, {16, 16});
        document.endStroke();
        const auto stageAt = [&](std::int32_t dx, std::int32_t dy) {
            const auto deposit = sim::decodeDeposit(document.data().map.terrain.depositAt(16 + dx, 16 + dy));
            return deposit ? static_cast<int>(deposit->stage) : 0;
        };
        for (std::int32_t ring = 0; ring <= 4; ++ring) {
            INFO("ring " << ring);
            CHECK(stageAt(ring, 0) == 5 - ring);
            CHECK(stageAt(0, -ring) == 5 - ring);
        }
        // Off the axes a square counts the larger distance, a circle the straight one.
        CHECK(stageAt(2, 2) == 3);
        CHECK(stageAt(3, 3) == (shape == Shape::Square ? 2 : 1));
        CHECK(stageAt(4, 4) == (shape == Shape::Square ? 1 : 0));
    }
}

TEST_CASE("Only the middle of the ore brush thins a vein, and undo brings back the tile's picture",
          "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    using Resource = data::DepositResource;
    content::MapDocument map = convertedMap();
    sim::Terrain& furnished = map.map.terrain;
    // The middle tile is iron already, so that no kind write clears its picture: only the deposit does.
    for (std::int32_t y = 16; y <= 17; ++y) {
        for (std::int32_t x = 16; x <= 17; ++x) {
            furnished.setVertexKind(x, y, Kind::Iron);
        }
    }
    // Rich ore under the middle and the rim of the brush, and poor ore between them.
    for (const std::int32_t x : {16, 18}) {
        furnished.setDeposit(x, 16, sim::encodeDeposit({Resource::Iron, 5, false}));
    }
    furnished.setDeposit(15, 16, sim::encodeDeposit({Resource::Iron, 1, false}));
    const auto middle = static_cast<std::size_t>(16 * kEdge + 16);
    map.map.look.looks[middle] = {.baseTile = 7};
    furnished.setTileBase(16, 16, sim::kTileBaseSet | 3);
    EditorDocument document(std::move(map), testing::rules());
    DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
    const sim::Terrain& terrain = document.data().map.terrain;
    const std::string start = fileBytes(document);
    const auto stageAt = [&](std::int32_t x) {
        const auto deposit = sim::decodeDeposit(terrain.depositAt(x, 16));
        return deposit ? static_cast<int>(deposit->stage) : 0;
    };

    Stroke& stroke = document.beginStroke();
    paint(stroke, display.world(), KindBrush{Kind::Iron, 3}, {.shape = Shape::Square, .size = 5}, {16, 16},
          16, false);
    document.endStroke();

    CHECK(stageAt(16) == 3); // the middle overwrites downwards
    CHECK(stageAt(15) == 2); // the ring around it raises
    CHECK(stageAt(18) == 5); // the rim leaves richer ore
    CHECK(document.data().map.look.looks[middle].baseTile == data::kNoSavedLook);
    CHECK(terrain.tileBaseAt(16, 16) == sim::kTileBaseNone);

    REQUIRE(document.undo());
    CHECK(fileBytes(document) == start);
}

TEST_CASE("Painted ore replaces a spent deposit and overwrites one in the middle", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    using Resource = data::DepositResource;
    content::MapDocument map = convertedMap();
    // An imported bare mountain, with a tree on one tile, and ore already partly dug.
    sim::Terrain& furnished = map.map.terrain;
    furnished.setDeposit(15, 15, sim::encodeDeposit({Resource::Iron, 0, true}));
    furnished.setDeposit(16, 15, sim::encodeDeposit({Resource::Gold, 0, true}));
    furnished.setDeposit(16, 16, sim::encodeDeposit({Resource::Iron, 2, false}));
    furnished.setTileObject(15, 15, 0);
    EditorDocument document(std::move(map), testing::rules());
    DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
    const sim::Terrain& terrain = document.data().map.terrain;
    const auto depositAt = [&](std::int32_t x, std::int32_t y) {
        return sim::decodeDeposit(terrain.depositAt(x, y));
    };

    Stroke& stroke = document.beginStroke();
    sample(document, display, stroke, Kind::Iron, Shape::Square, 5, {16, 16});
    for (const std::int32_t x : {15, 16}) {
        INFO("tile " << x);
        const auto laid = depositAt(x, 15);
        REQUIRE(laid);
        CHECK(laid->resource == Resource::Iron);
        CHECK_FALSE(laid->exhausted);
    }
    CHECK(terrain.objectAt(15, 15) == 0);
    const auto kept = depositAt(16, 16);
    REQUIRE(kept);
    CHECK(kept->stage == 5); // the brush's middle tile

    sample(document, display, stroke, Kind::IronMount, Shape::Square, 5, {16, 16});
    const auto bare = depositAt(16, 16);
    REQUIRE(bare);
    CHECK(bare->exhausted);
    document.endStroke();
}

TEST_CASE("A paint preview shows the terrain a click leaves and changes nothing", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document(convertedMap(), testing::rules());
    DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
    Stroke& water = document.beginStroke();
    sample(document, display, water, Kind::Water, Shape::Square, 9, {24, 24});
    document.endStroke();
    Stroke& undone = document.beginStroke();
    sample(document, display, undone, Kind::Snow, Shape::Square, 3, {6, 6});
    document.endStroke();
    REQUIRE(document.undo());

    const std::string before = fileBytes(document);
    const std::uint64_t revision = document.revision();
    const auto copy = [](const auto& values) { return std::vector(values.begin(), values.end()); };
    // Masked to the water, at whose corner the brush's middle vertex lies.
    const KindBrush snow{.kind = Kind::Snow, .mask = Kind::Water};
    // An even size, centred on a vertex.
    const BrushArea area{.shape = Shape::Circle, .size = 6};
    std::vector<std::uint8_t> kinds;
    std::vector<std::uint8_t> ground;
    std::vector<std::uint8_t> deposits;
    std::vector<std::uint8_t> heights;
    sim::VertexRect changed;
    previewPaint(
        document, display.world(), snow, area, {20, 20},
        [&](const sim::TerrainView& view, const sim::TerrainDirty& dirty, std::span<const std::uint8_t>) {
            kinds = copy(view.kinds);
            ground = copy(view.ground);
            deposits = copy(view.deposits);
            heights = copy(view.heights);
            changed = dirty.rect;
        });
    CHECK_FALSE(document.strokeOpen());
    CHECK(fileBytes(document) == before);
    CHECK(document.revision() == revision);
    CHECK(document.canUndo());
    CHECK(document.canRedo());

    Stroke& click = document.beginStroke();
    paint(click, display.world(), snow, area, {20, 20}, 16, false);
    const Change change = click.takeChange();
    document.endStroke();
    const sim::TerrainView view = document.data().map.terrain.view();
    CHECK(view.kinds[view.vertexIndex(18, 20)] != static_cast<std::uint8_t>(Kind::Snow)); // masked out
    CHECK(kinds == copy(view.kinds));
    CHECK(ground == copy(view.ground));
    CHECK(deposits == copy(view.deposits));
    CHECK(heights == copy(view.heights));
    CHECK(changed.x0 == change.terrain.rect.x0);
    CHECK(changed.y0 == change.terrain.rect.y0);
    CHECK(changed.x1 == change.terrain.rect.x1);
    CHECK(changed.y1 == change.terrain.rect.y1);
}

TEST_CASE("With no slope the whole ore brush lays its amount and overwrites richer ore", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document = EditorDocument::flat(32, 32, testing::rules());
    DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
    const BrushArea area{.shape = Shape::Circle, .size = 9};

    Stroke& stroke = document.beginStroke();
    sample(document, display, stroke, Kind::Coal, Shape::Square, 11, {16, 16}); // richer at the rim
    paint(stroke, display.world(), KindBrush{.kind = Kind::Coal, .amount = 2, .slope = 0}, area, {16, 16}, 16,
          false);
    for (const sim::TilePos tile : brushTiles(document.data().map.terrain.view(), area, {16, 16})) {
        INFO("tile " << tile.x << ", " << tile.y);
        const auto deposit = sim::decodeDeposit(document.data().map.terrain.depositAt(tile.x, tile.y));
        REQUIRE(deposit);
        CHECK(deposit->stage == 2);
    }
    document.endStroke();
}

TEST_CASE("A masked stroke paints only over the kind it started on", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document = EditorDocument::flat(32, 32, testing::rules());
    DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
    const sim::Terrain& terrain = document.data().map.terrain;
    Stroke& setup = document.beginStroke();
    sample(document, display, setup, Kind::IronMount, Shape::Square, 6, {10, 16});
    sample(document, display, setup, Kind::Coal, Shape::Square, 6, {22, 16});
    document.endStroke();
    const auto copy = [](const auto& values) { return std::vector(values.begin(), values.end()); };
    const std::vector<std::uint8_t> kinds = copy(terrain.view().kinds);
    const std::vector<std::uint8_t> deposits = copy(terrain.view().deposits);

    // The first sample turns the start kind into another, which the later ones may not count as such.
    Stroke& stroke = document.beginStroke();
    const KindBrush brush{.kind = Kind::Iron, .amount = 3, .slope = 0, .mask = Kind::IronMount};
    for (const std::int32_t x : {10, 12, 10, 20}) {
        paint(stroke, display.world(), brush, {.shape = Shape::Square, .size = 9}, {x, 16}, 16, false);
    }
    document.endStroke();

    for (std::int32_t y = 0; y <= 32; ++y) {
        for (std::int32_t x = 0; x <= 32; ++x) {
            INFO("vertex " << x << ", " << y);
            const auto before = static_cast<Kind>(kinds[static_cast<std::size_t>(y * 33 + x)]);
            CHECK(terrain.kindAt(x, y) == (before == Kind::IronMount ? Kind::Iron : before));
        }
    }
    // The iron block's tiles are 7..12 by 13..18; around it lie grass, and the coal with its ore.
    for (std::int32_t y = 0; y < 32; ++y) {
        for (std::int32_t x = 0; x < 32; ++x) {
            INFO("tile " << x << ", " << y);
            if (x >= 7 && x <= 12 && y >= 13 && y <= 18) {
                const auto laid = sim::decodeDeposit(terrain.depositAt(x, y));
                REQUIRE(laid);
                CHECK(laid->resource == data::DepositResource::Iron);
                CHECK(laid->stage == 3);
            } else {
                CHECK(terrain.depositAt(x, y) == deposits[static_cast<std::size_t>(y * 32 + x)]);
            }
        }
    }
}

TEST_CASE("A kind stroke lays its tile style where its ground is the lowest, and undo takes it back",
          "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document(convertedMap(), testing::rules());
    DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
    const std::string start = fileBytes(document);
    const std::uint8_t east = data::makeTileStyle(1, true);
    const auto dab = [&](const KindBrush& brush, sim::TilePos centre) {
        Stroke& stroke = document.beginStroke();
        paint(stroke, display.world(), brush, {.shape = Shape::Square, .size = 3}, centre, 16, false);
        display.mirror(document.data(), stroke.takeChange());
        document.endStroke();
    };
    const auto styleAt = [&](std::int32_t x, std::int32_t y) {
        const std::vector<std::uint8_t>& styles = document.data().map.look.styles;
        return styles.empty() ? std::uint8_t{0} : styles[document.data().map.terrain.tileIndex(x, y)];
    };

    // Water on the tiles 15..17: the tiles around its vertices are its own and its shores.
    dab({.kind = Kind::Water, .style = east}, {16, 16});
    CHECK(styleAt(16, 16) == east);
    CHECK(styleAt(14, 16) == east); // a shore
    CHECK(styleAt(13, 16) == 0);
    const std::string painted = fileBytes(document);
    CHECK(painted != start);

    // Land painted beside the water styles its own tiles and leaves the shore as it was.
    dab({.kind = Kind::Grass, .style = data::makeTileStyle(std::nullopt, false)}, {12, 16});
    CHECK(styleAt(14, 16) == east);
    CHECK(styleAt(12, 16) == data::kTileStylePlain);

    // Masked to the grass, water repainted over the shore turns nothing: no water vertex is let through.
    dab({.kind = Kind::Water, .mask = Kind::Grass}, {13, 16});
    CHECK(styleAt(16, 16) == east);

    // The same ground painted again takes the new choice.
    dab({.kind = Kind::Water}, {16, 16});
    CHECK(styleAt(16, 16) == 0);
    CHECK(styleAt(14, 16) == 0);

    while (document.canUndo()) {
        REQUIRE(document.undo());
    }
    CHECK(fileBytes(document) == start);
}
