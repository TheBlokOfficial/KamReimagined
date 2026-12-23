#include "mapdoc_support.hpp"

#include <kr/mapdoc/compose.hpp>
#include <kr/mapdoc/new_map.hpp>
#include <kr/mapdoc/place.hpp>

#include <array>
#include <optional>
#include <string>
#include <vector>

using namespace kr;
using namespace kr::mapdoc;

namespace {

    using K = sim::TerrainKind;

    // A map as one that was opened: a mountain over sand and one over grass, both with ore, coal over dirt,
    // and a plain vertex whose target is off its height.
    content::MapDocument openedMap() {
        content::MapDocument document = testing::furnishedMap();
        sim::Terrain& terrain = document.map.terrain;
        const auto block = [&](sim::TilePos from, sim::TilePos to, K kind, K ground, std::uint8_t height,
                               std::uint8_t target) {
            for (std::int32_t y = from.y; y <= to.y; ++y) {
                for (std::int32_t x = from.x; x <= to.x; ++x) {
                    terrain.setVertexKind(x, y, kind);
                    terrain.setVertexGround(x, y, ground);
                    terrain.setVertexHeight(x, y, height);
                    terrain.setVertexTarget(x, y, target);
                }
            }
        };
        block({4, 6}, {10, 10}, K::Stone, K::Sand, 80, 30);
        block({22, 6}, {27, 10}, K::Gold, K::Grass, 60, 25);
        block({14, 6}, {18, 9}, K::Coal, K::Dirt, 20, 20);
        block({2, 28}, {2, 28}, K::Grass, K::Grass, 40, 15);
        for (std::int32_t x = 4; x < 10; ++x) {
            terrain.setDeposit(x, 7, 3);
        }
        terrain.clearVertexWrites();
        return document;
    }

    // Kind, ground, height and target of the vertices (8, 8) and (11, 8), then deposit and object of the
    // tile (7, 7).
    using Probe = std::array<int, 10>;

    Probe probe(const sim::Terrain& terrain) {
        Probe values{};
        std::size_t next = 0;
        for (const std::int32_t x : {8, 11}) {
            values[next++] = static_cast<int>(terrain.kindAt(x, 8));
            values[next++] = static_cast<int>(terrain.groundAt(x, 8));
            values[next++] = terrain.heightAt(x, 8);
            values[next++] = terrain.targetAt(x, 8);
        }
        values[next++] = terrain.depositAt(7, 7);
        values[next] = terrain.objectAt(7, 7);
        return values;
    }

    void show(const EditorDocument& document, DisplayWorld& display, Stroke& stroke) {
        display.mirror(document.data(), stroke.takeChange());
        display.settle();
    }

    template <class Edit> void step(EditorDocument& document, DisplayWorld& display, Edit&& edit) {
        Stroke& stroke = document.beginStroke();
        edit(stroke);
        show(document, display, stroke);
        document.endStroke();
    }

    void dab(EditorDocument& document, DisplayWorld& display, const Brush& brush, sim::TilePos at,
             std::int32_t size, bool erase = false) {
        step(document, display, [&](Stroke& stroke) {
            paint(stroke, display.world(), brush, {.size = size, .radius = 4}, at, 200, erase);
        });
    }

    // Strokes of every brush over each other around (8, 8), with the probe after each.
    std::vector<Probe> strokes(EditorDocument& document) {
        DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
        std::vector<Probe> probes;
        const auto after = [&] { probes.push_back(probe(document.data().map.terrain)); };
        const auto brush = [&](const Brush& used, std::int32_t size = 7, bool erase = false) {
            dab(document, display, used, {8, 8}, size, erase);
            after();
        };
        const auto height = [](HeightMode mode, std::uint8_t level = 0) {
            return HeightBrush{.mode = mode, .unitsPerSecond = 100, .level = level};
        };

        brush(KindBrush{K::Water});
        brush(KindBrush{K::Stone}, 5);
        brush(height(HeightMode::Raise));
        brush(KindBrush{K::Coal}, 3);
        brush(height(HeightMode::Smooth));
        brush(KindBrush{K::Grass});
        brush(height(HeightMode::Constant, 50));
        brush(KindBrush{K::IronMount}, 5);
        brush(height(HeightMode::Lower));
        brush(KindBrush{K::Sand});
        brush(ObjectBrush{.object = 1});
        brush(ObjectBrush{}, 5, true);
        step(document, display, [&](Stroke& stroke) {
            CHECK(placeField(stroke, display.world(), 0, {16, 24}, sim::FieldKind::Corn, 0));
        });
        step(document, display,
             [&](Stroke& stroke) { CHECK(placeRoad(stroke, display.world(), 0, {17, 24})); });
        CHECK(document.data().map.terrain.overlayAt(17, 24) == sim::TileOverlay::Road);
        CHECK(document.data().map.fields.back().tile == sim::TilePos{16, 24});
        return probes;
    }

    // The flat map is what the layers compose to.
    void checkComposed(const EditorDocument& document) {
        content::MapDocument composed = document.data();
        CHECK(composeMap(document.layers(), composed, testing::rules()).terrain.empty());
    }

}

// The expected values are those of an editor that writes the flat map directly.
TEST_CASE("Strokes on one layer give the flat map that editing it directly gives", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    SECTION("on a new map") {
        EditorDocument document = newMap({.width = 32, .height = 32, .seed = 11}, testing::rules());
        const std::vector<Probe> expected{
            {27, 27, 51, 51, 27, 27, 60, 60, 0, 255},  {19, 27, 51, 51, 19, 27, 60, 60, 4, 255},
            {19, 27, 71, 51, 19, 27, 67, 60, 4, 255},  {24, 27, 71, 71, 19, 27, 67, 60, 12, 255},
            {24, 27, 66, 66, 19, 27, 64, 60, 12, 255}, {1, 1, 66, 66, 1, 1, 64, 64, 0, 255},
            {1, 1, 50, 50, 1, 1, 50, 50, 0, 255},      {21, 1, 50, 50, 21, 1, 50, 50, 0, 255},
            {21, 1, 30, 50, 21, 1, 43, 50, 0, 255},    {8, 8, 30, 30, 8, 8, 43, 43, 0, 255},
            {8, 8, 30, 30, 8, 8, 43, 43, 0, 1},        {8, 8, 30, 30, 8, 8, 43, 43, 0, 255},
        };
        CHECK(strokes(document) == expected);
    }
    SECTION("on an opened map with mountains and deposits") {
        EditorDocument document(openedMap(), testing::rules());
        const std::vector<Probe> expected{
            {27, 27, 80, 80, 27, 27, 0, 0, 0, 255},   {19, 27, 80, 80, 19, 27, 0, 0, 4, 255},
            {19, 27, 100, 80, 19, 27, 7, 0, 4, 255},  {24, 27, 100, 100, 19, 27, 7, 0, 12, 255},
            {24, 27, 84, 84, 19, 27, 14, 0, 12, 255}, {1, 1, 84, 84, 1, 1, 14, 14, 0, 255},
            {1, 1, 50, 50, 1, 1, 50, 50, 0, 255},     {21, 1, 50, 50, 21, 1, 50, 50, 0, 255},
            {21, 1, 30, 50, 21, 1, 43, 50, 0, 255},   {8, 8, 30, 30, 8, 8, 43, 43, 0, 255},
            {8, 8, 30, 30, 8, 8, 43, 43, 0, 1},       {8, 8, 30, 30, 8, 8, 43, 43, 0, 255},
        };
        CHECK(strokes(document) == expected);
    }
}

TEST_CASE("An opened map stays composed from its layers through a resize, painting, undo and redo",
          "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document(openedMap(), testing::rules());
    std::vector<std::string> files;
    const auto record = [&] {
        checkComposed(document);
        files.push_back(testing::fileBytes(document));
    };
    record();

    // Grows the left and bottom, cuts the top.
    const MapResize by{.left = 5, .top = -2, .right = 0, .bottom = 4};
    const content::MapDocument expected = resizedMap(document.data(), by, testing::rules());
    REQUIRE(document.resize(by));
    record();
    const sim::Terrain& terrain = document.data().map.terrain;
    CHECK(std::ranges::equal(terrain.kinds(), expected.map.terrain.kinds()));
    CHECK(std::ranges::equal(terrain.heights(), expected.map.terrain.heights()));
    CHECK(std::ranges::equal(terrain.deposits(), expected.map.terrain.deposits()));
    CHECK(std::ranges::equal(terrain.objects(), expected.map.terrain.objects()));
    CHECK(probe(terrain) != probe(openedMap().map.terrain));

    DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
    const auto painted = [&](const Brush& brush, sim::TilePos at) {
        dab(document, display, brush, at, 5);
        record();
    };
    painted(KindBrush{K::Stone}, {2, 12});
    CHECK(terrain.kindAt(2, 12) == K::Stone);
    painted(HeightBrush{.mode = HeightMode::Raise, .unitsPerSecond = 100}, {2, 12});
    painted(KindBrush{K::Water}, {20, 32});
    CHECK(terrain.kindAt(20, 32) == K::Water);
    painted(ObjectBrush{.object = 1}, {2, 25});
    CHECK(terrain.objectAt(2, 25) == 1);

    for (std::size_t i = files.size() - 1; i-- > 0;) {
        INFO("undo to " << i);
        REQUIRE(document.undo());
        checkComposed(document);
        CHECK(testing::fileBytes(document) == files[i]);
    }
    for (std::size_t i = 1; i < files.size(); ++i) {
        INFO("redo to " << i);
        REQUIRE(document.redo());
        checkComposed(document);
        CHECK(testing::fileBytes(document) == files[i]);
    }
}
