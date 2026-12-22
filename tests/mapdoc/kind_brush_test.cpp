#include "mapdoc_support.hpp"

#include <kr/content/kr_map.hpp>
#include <kr/content/mine_sites.hpp>
#include <kr/core/state_hasher.hpp>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace kr;
using namespace kr::mapdoc;
using kr::mapdoc::testing::kEdge;

namespace {

    using Kind = sim::TerrainKind;

    std::string fileBytes(const EditorDocument& document) {
        const std::filesystem::path folder =
            std::filesystem::temp_directory_path() / "kr_mapdoc_kind_brush_test";
        const testing::GameData& data = testing::gameData();
        const content::KrMapRules rules{.tiles = data.import.tileDefinitions,
                                        .houses = data.sim.houseTypes,
                                        .units = data.sim.unitDefinitions.types,
                                        .wares = data.sim.wares,
                                        .fieldStages = data.sim.fieldStages,
                                        .playerColors = data.import.playerColors};
        const auto issues = content::writeKrMap(folder, "kinds", document.data(), rules);
        for (const auto& issue : issues) {
            UNSCOPED_INFO(issue.where << ": " << issue.message);
        }
        REQUIRE(issues.empty());
        std::string bytes;
        for (const char* name : {"kinds.krmap", "kinds.krlayers"}) {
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
                std::int32_t radius, sim::TilePos centre, bool erase = false) {
        paint(stroke, display.world(), KindBrush{kind}, {.shape = shape, .radius = radius}, centre, 16,
              erase);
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
    sample(document, display, first, Kind::Iron, Shape::Square, 2, {6, 23});
    sample(document, display, first, Kind::IronMount, Shape::Square, 1, {6, 23});
    sample(document, display, first, Kind::Stone, Shape::Circle, 3, {24, 24});
    document.endStroke();
    const std::string middle = fileBytes(document);
    CHECK(document.data().map.terrain.depositAt(24, 24) == sim::kDepositNone);
    CHECK(stateHash(display.world()) == rebuiltHash());

    Stroke& second = document.beginStroke();
    sample(document, display, second, Kind::Grass, Shape::Square, 3, {6, 23});
    sample(document, display, second, Kind::Grass, Shape::Circle, 3, {24, 24}, true);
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
    sample(document, display, first, Kind::Iron, Shape::Square, 1, {6, 5});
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

TEST_CASE("Erasing a painted mountain shows the ground beneath", "[mapdoc]") {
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
    sample(document, display, stroke, Kind::GoldMount, Shape::Circle, 0, {8, 8}, true);
    CHECK(terrain.kindAt(8, 8) == Kind::Dirt);
    CHECK(terrain.heightAt(8, 8) == 0);

    // A look-less map cannot be saved with a Custom vertex.
    sample(document, display, stroke, Kind::Custom, Shape::Circle, 0, {8, 8});
    CHECK(terrain.kindAt(8, 8) == Kind::Dirt);
    CHECK(terrain.groundAt(8, 8) == Kind::Dirt);
    document.endStroke();
}

TEST_CASE("The kind brush leaves alone what a house, road or field stands on", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document(testing::furnishedMap(), testing::rules());
    DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
    const sim::Terrain& terrain = document.data().map.terrain;

    Stroke& stroke = document.beginStroke();
    sample(document, display, stroke, Kind::Water, Shape::Square, kMaxBrushRadius, {15, 15});
    document.endStroke();
    CHECK(terrain.kindAt(10, 12) == Kind::Grass); // the storehouse
    const sim::PassabilityRules& rules = display.world().passabilityRules();
    const auto groundAt = [&](std::int32_t x, std::int32_t y) {
        return sim::tileSurroundings(terrain, x, y, sim::HeightScale::Terrain);
    };
    // A corner of water still leaves soil or a road's footing, two do not.
    CHECK(sim::tileIsSoil(groundAt(20, 20), rules)); // the corn field
    CHECK(sim::tileRoadable(groundAt(5, 4), rules)); // the road
    CHECK(terrain.kindAt(26, 26) == Kind::Water);
}
