#include "mapdoc_support.hpp"

#include <algorithm>
#include <vector>

using namespace kr;
using namespace kr::mapdoc;
using kr::mapdoc::testing::kEdge;

namespace {

    std::vector<std::uint8_t> objectsOf(const EditorDocument& document) {
        const auto objects = document.data().map.terrain.objects();
        return {objects.begin(), objects.end()};
    }

    // A drag across the map as the editor paints it, mirrored after every sample.
    void dragTrees(EditorDocument& document, DisplayWorld& display, std::uint32_t seed) {
        Stroke& stroke = document.beginStroke();
        for (std::int32_t y = 0; y < kEdge; y += 3) {
            for (std::int32_t x = 0; x < kEdge; x += 3) {
                paint(stroke, display.world(), TreeBrush{.densityPercent = 50, .seed = seed},
                      {.shape = Shape::Circle, .size = 7}, {x, y}, 16, false);
                display.mirror(document.data(), stroke.takeChange());
                display.settle();
            }
        }
        document.endStroke();
    }

}

TEST_CASE("Tree brush depends only on the seed and the samples", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument first(testing::furnishedMap(), testing::rules());
    EditorDocument second(testing::furnishedMap(), testing::rules());
    DisplayWorld firstDisplay(first.data(), testing::gameData().sim, content::testing::testLogger());
    DisplayWorld secondDisplay(second.data(), testing::gameData().sim, content::testing::testLogger());

    dragTrees(first, firstDisplay, 7);
    dragTrees(second, secondDisplay, 7);
    const std::vector<std::uint8_t> painted = objectsOf(first);
    REQUIRE(painted == objectsOf(second));

    dragTrees(first, firstDisplay, 7);
    CHECK(objectsOf(first) == painted);
}

TEST_CASE("Tree brush keeps trees off roads, fields, houses and each other", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document(testing::furnishedMap(), testing::rules());
    DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
    REQUIRE(display.world().fieldAt({20, 20}));
    dragTrees(document, display, 3);

    const sim::Terrain& terrain = document.data().map.terrain;
    const sim::TreeRules& trees = testing::gameData().sim.treeRules;
    int planted = 0;
    int houseTiles = 0;
    for (std::int32_t y = 0; y < kEdge; ++y) {
        for (std::int32_t x = 0; x < kEdge; ++x) {
            const bool house = !display.world().houseAt({x, y}).empty();
            houseTiles += house ? 1 : 0;
            if (terrain.objectAt(x, y) == sim::Terrain::kNoObject) {
                continue;
            }
            // A field's stage writes its own object into the world, not into the document.
            ++planted;
            INFO("tree at " << x << ", " << y);
            CHECK_FALSE(house);
            CHECK(trees.startAge(terrain.objectAt(x, y)) == trees.fullAge());
            CHECK_FALSE((x == 20 && y == 20));
            // The road on row 4 keeps its own row and the one below it, on the tree's north side, clear.
            CHECK(y != 4);
            CHECK(y != 5);
            for (std::int32_t dy = 0; dy <= 1; ++dy) {
                for (std::int32_t dx = -1; dx <= 1; ++dx) {
                    if ((dy == 0 && dx <= 0) || !terrain.containsTile(x + dx, y + dy)) {
                        continue;
                    }
                    CHECK(terrain.objectAt(x + dx, y + dy) == sim::Terrain::kNoObject);
                }
            }
        }
    }
    CHECK(planted > 0);
    CHECK(houseTiles > 0);
}

namespace {

    // One sample over the whole map.
    void sample(EditorDocument& document, DisplayWorld& display, const Brush& brush) {
        Stroke& stroke = document.beginStroke();
        paint(stroke, display.world(), brush, {.shape = Shape::Square, .size = kMaxBrushSize},
              {kEdge / 2, kEdge / 2}, 16, false);
        display.mirror(document.data(), stroke.takeChange());
        display.settle();
        document.endStroke();
    }

    // Requires some objects, none of them on a house, field, road or deposit.
    void checkBareGround(const EditorDocument& document, const DisplayWorld& display) {
        const sim::Terrain& terrain = document.data().map.terrain;
        int placed = 0;
        for (std::int32_t y = 0; y < kEdge; ++y) {
            for (std::int32_t x = 0; x < kEdge; ++x) {
                if (terrain.objectAt(x, y) == sim::Terrain::kNoObject) {
                    continue;
                }
                ++placed;
                INFO("object at " << x << ", " << y);
                CHECK(display.world().houseAt({x, y}).empty());
                CHECK_FALSE(display.world().fieldAt({x, y}));
                CHECK(terrain.overlayAt(x, y) == sim::TileOverlay::None);
                CHECK(terrain.depositAt(x, y) == sim::kDepositNone);
            }
        }
        CHECK(placed > 0);
    }

    struct Painted {
        std::vector<std::uint8_t> first;
        std::vector<std::uint8_t> repeated;
    };

    // Lays a patch of coal deposits, then paints `brush` twice, checking the ground it chose.
    Painted paintTwice(const Brush& brush) {
        EditorDocument document(testing::furnishedMap(), testing::rules());
        DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
        Stroke& coal = document.beginStroke();
        paint(coal, display.world(), KindBrush{.kind = sim::TerrainKind::Coal},
              {.shape = Shape::Square, .size = 5}, {26, 26}, 16, false);
        display.mirror(document.data(), coal.takeChange());
        document.endStroke();
        REQUIRE(document.data().map.terrain.depositAt(26, 26) != sim::kDepositNone);

        sample(document, display, brush);
        checkBareGround(document, display);
        Painted painted{.first = objectsOf(document), .repeated = {}};
        sample(document, display, brush);
        painted.repeated = objectsOf(document);
        return painted;
    }

}

TEST_CASE("Scattering depends on the seed alone and keeps to bare ground", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const data::ObjectGroups& groups = testing::gameData().import.objectGroups;
    // Stumps and stones both, and every entry blocking or not as the map elements have it.
    const std::vector<std::uint8_t>& stones = groups.groups[4].objects;

    for (const bool replace : {false, true}) {
        INFO("replace " << replace);
        const Brush scatter = ScatterBrush{.objects = stones,
                                           .ground = data::ObjectGround::Roadable,
                                           .densityPercent = 40,
                                           .seed = 5,
                                           .replace = replace};
        const Painted once = paintTwice(scatter);
        CHECK(once.repeated == once.first);
        CHECK(paintTwice(scatter).first == once.first);
    }

    // Painting a kind scatters too; grass under the road and beside the house stays as it is.
    const Brush kind = KindBrush{
        .kind = sim::TerrainKind::Grass,
        .scatter = KindScatter{.groups = &groups, .densityPercent = 40, .seed = 5},
    };
    const Painted once = paintTwice(kind);
    CHECK(once.repeated == once.first);
    CHECK(paintTwice(kind).first == once.first);

    const Brush trees =
        TreeBrush{.densityPercent = 60, .seed = 5, .stage = TreeStage::Mixed, .replace = true};
    const Painted planted = paintTwice(trees);
    CHECK(planted.repeated == planted.first);
    CHECK(paintTwice(trees).first == planted.first);
}

TEST_CASE("A picked species stands alone, also on ground it does not suit", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document(testing::furnishedMap(), testing::rules());
    DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
    Stroke& sand = document.beginStroke();
    paint(sand, display.world(), KindBrush{.kind = sim::TerrainKind::Sand},
          {.shape = Shape::Square, .size = 8}, {26, 26}, 16, false);
    display.mirror(document.data(), sand.takeChange());
    document.endStroke();

    // A species of the dirt trees; the ground around the sand is grass.
    constexpr std::uint8_t sapling = 149;
    const sim::TreeRules& trees = testing::gameData().sim.treeRules;
    REQUIRE(trees.isSapling(sapling));
    sample(document, display,
           TreeBrush{.densityPercent = 100, .seed = 5, .stage = TreeStage::Mixed, .sapling = sapling});

    std::vector<std::uint8_t> stages;
    for (const TreeStage stage : {TreeStage::Young, TreeStage::Medium, TreeStage::Big, TreeStage::Full}) {
        stages.push_back(treeStageObject(trees, sapling, stage));
    }
    const sim::Terrain& terrain = document.data().map.terrain;
    int planted = 0;
    for (std::int32_t y = 0; y < kEdge; ++y) {
        for (std::int32_t x = 0; x < kEdge; ++x) {
            const std::uint8_t object = terrain.objectAt(x, y);
            INFO("tile " << x << ", " << y);
            if (x >= 23 && x < 29 && y >= 23 && y < 29) {
                REQUIRE(terrain.kindAt(x, y) == sim::TerrainKind::Sand);
                CHECK(object == sim::Terrain::kNoObject);
            }
            if (object != sim::Terrain::kNoObject) {
                ++planted;
                CHECK(std::ranges::find(stages, object) != stages.end());
            }
        }
    }
    CHECK(planted > 0);
}

TEST_CASE("A picked object strews by tile and seed, and one tile always takes what was picked", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    constexpr std::uint8_t bush = 210;
    constexpr std::uint8_t sapling = 149;
    const Brush strewn = ScatterBrush{.densityPercent = 35, .seed = 5, .object = bush};
    const Painted once = paintTwice(strewn);
    CHECK(once.repeated == once.first);
    CHECK(paintTwice(strewn).first == once.first);
    const auto placed = std::ranges::count(once.first, bush);
    CHECK(placed > std::ssize(once.first) / 10);
    CHECK(placed < std::ssize(once.first) / 2);

    const sim::TreeRules& trees = testing::gameData().sim.treeRules;
    for (const std::int32_t size : {0, 1}) {
        for (std::uint32_t seed = 1; seed <= 4; ++seed) {
            INFO("size " << size << ", seed " << seed);
            EditorDocument document(testing::furnishedMap(), testing::rules());
            DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
            Stroke& stroke = document.beginStroke();
            const BrushArea area{.size = size};
            paint(stroke, display.world(), ScatterBrush{.densityPercent = 0, .seed = seed, .object = bush},
                  area, {26, 26}, 16, false);
            paint(stroke, display.world(), TreeBrush{.densityPercent = 0, .seed = seed, .sapling = sapling},
                  area, {10, 26}, 16, false);
            display.mirror(document.data(), stroke.takeChange());
            document.endStroke();
            const sim::Terrain& terrain = document.data().map.terrain;
            CHECK(terrain.objectAt(26, 26) == bush);
            CHECK(terrain.objectAt(10, 26) == treeStageObject(trees, sapling, TreeStage::Full));
        }
    }
}

TEST_CASE("A cancelled stroke gives the document its objects back", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document(testing::furnishedMap(), testing::rules());
    DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
    dragTrees(document, display, 1);
    const std::vector<std::uint8_t> before = objectsOf(document);

    Stroke& stroke = document.beginStroke();
    const BrushArea area{.shape = Shape::Square, .radius = kMaxBrushRadius};
    paint(stroke, display.world(), ObjectBrush{}, area, {kEdge / 2, kEdge / 2}, 16, true);
    display.mirror(document.data(), stroke.takeChange());
    CHECK(objectsOf(document) != before);
    // The same tiles written twice in one stroke keep their first old value.
    paint(stroke, display.world(), TreeBrush{.densityPercent = 100, .seed = 9}, area, {kEdge / 2, kEdge / 2},
          16, false);
    display.mirror(document.data(), document.cancelStroke());
    CHECK_FALSE(document.strokeOpen());
    CHECK(objectsOf(document) == before);
}
