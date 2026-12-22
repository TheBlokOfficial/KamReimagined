#include "mapdoc_support.hpp"

#include <kr/sim/terrain.hpp>

#include <algorithm>
#include <cstdint>
#include <vector>

using namespace kr;
using namespace kr::mapdoc;
using kr::mapdoc::testing::fileBytes;
using kr::mapdoc::testing::kEdge;
using kr::mapdoc::testing::stateHash;

namespace {

    constexpr sim::TilePos kCentre{16, 24};

    // The furnished map on rolling ground, with a mountain beside kCentre that stands above its ground.
    content::MapDocument hillyMap() {
        content::MapDocument document = testing::furnishedMap();
        sim::Terrain& terrain = document.map.terrain;
        for (std::int32_t y = 0; y <= kEdge; ++y) {
            for (std::int32_t x = 0; x <= kEdge; ++x) {
                terrain.setVertexHeight(x, y, static_cast<std::uint8_t>((x * 7 + y * 13) % 23 + y));
            }
        }
        terrain.resetGround();
        terrain.setVertexKind(kCentre.x + 1, kCentre.y, sim::TerrainKind::Stone);
        terrain.setVertexHeight(kCentre.x + 1, kCentre.y, 90);
        document.meta.locations = {{.human = true}}; // the storehouse needs an owner to be saved
        return document;
    }

    void sample(EditorDocument& document, DisplayWorld& display, const HeightBrush& brush, BrushArea area,
                sim::TilePos centre, std::int32_t elapsedMs, bool erase = false) {
        Stroke& stroke = document.openStroke();
        paint(stroke, display.world(), brush, area, centre, elapsedMs, erase);
        display.mirror(document.data(), stroke.takeChange());
        display.settle();
    }

    // Where no mountain stands, the target is the height.
    void checkTargets(const sim::Terrain& terrain) {
        for (std::int32_t y = 0; y <= kEdge; ++y) {
            for (std::int32_t x = 0; x <= kEdge; ++x) {
                if (!isMountainKind(terrain.kindAt(x, y))) {
                    INFO("vertex " << x << ", " << y);
                    REQUIRE(terrain.targetAt(x, y) == terrain.heightAt(x, y));
                }
            }
        }
    }

}

TEST_CASE("Height strokes undo and redo to the same file, and the display world follows", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document(hillyMap(), testing::rules());
    DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
    const sim::Terrain& terrain = document.data().map.terrain;
    const std::uint8_t ground = terrain.targetAt(kCentre.x + 1, kCentre.y);
    const auto rebuiltHash = [&] {
        return stateHash(
            DisplayWorld(document.data(), testing::gameData().sim, content::testing::testLogger()).world());
    };
    const auto show = [&](const std::optional<Change>& change) {
        REQUIRE(change);
        display.mirror(document.data(), *change);
        display.settle();
        CHECK(stateHash(display.world()) == rebuiltHash());
    };

    const std::vector<HeightBrush> brushes{{.mode = HeightMode::Raise},
                                           {.mode = HeightMode::Lower, .slope = 12},
                                           {.mode = HeightMode::Flatten, .slope = 1},
                                           {.mode = HeightMode::Smooth},
                                           {.mode = HeightMode::Constant, .level = 33}};
    std::vector<std::string> states{fileBytes(document)};
    for (const HeightBrush& brush : brushes) {
        INFO("mode " << static_cast<int>(brush.mode));
        static_cast<void>(document.beginStroke());
        // Twice at one place, so that the stroke revisits its vertices.
        sample(document, display, brush, {.radius = 4}, kCentre, 300);
        sample(document, display, brush, {.radius = 4}, kCentre, 300);
        document.endStroke();
        states.push_back(fileBytes(document));
        CHECK(states.back() != states[states.size() - 2]);
        CHECK(stateHash(display.world()) == rebuiltHash());
        CHECK(terrain.targetAt(kCentre.x + 1, kCentre.y) == ground);
        checkTargets(terrain);
    }
    CHECK(terrain.heightAt(kCentre.x + 1, kCentre.y) == 33);

    for (std::size_t step = states.size() - 1; step > 0; --step) {
        show(document.undo());
        CHECK(fileBytes(document) == states[step - 1]);
    }
    for (std::size_t step = 1; step < states.size(); ++step) {
        show(document.redo());
        CHECK(fileBytes(document) == states[step]);
    }
}

TEST_CASE("The height brush moves painted coal together with the ground", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document = EditorDocument::flat(kEdge, kEdge, testing::rules());
    DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
    const sim::Terrain& terrain = document.data().map.terrain;

    Stroke& painted = document.beginStroke();
    paint(painted, display.world(), KindBrush{sim::TerrainKind::Coal}, {.shape = Shape::Square, .size = 5},
          kCentre, 16, false);
    display.mirror(document.data(), painted.takeChange());
    document.endStroke();
    REQUIRE(terrain.kindAt(kCentre.x, kCentre.y) == sim::TerrainKind::Coal);

    static_cast<void>(document.beginStroke());
    sample(document, display, {.mode = HeightMode::Raise}, {.radius = 4}, kCentre, 500);
    document.endStroke();
    CHECK(terrain.heightAt(kCentre.x, kCentre.y) > 0);
    CHECK(terrain.groundAt(kCentre.x, kCentre.y) == sim::TerrainKind::Grass);
    checkTargets(terrain);
}

TEST_CASE("Height painting does not depend on how the time is cut into samples", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const auto painted = [](HeightMode mode, const std::vector<std::int32_t>& times, bool erase = false) {
        EditorDocument document(hillyMap(), testing::rules());
        DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
        static_cast<void>(document.beginStroke());
        for (const std::int32_t time : times) {
            sample(document, display, {.mode = mode, .unitsPerSecond = 13, .slope = 8}, {.radius = 5},
                   kCentre, time, erase);
        }
        document.endStroke();
        return fileBytes(document);
    };
    std::vector<std::int32_t> frames(125, 7);
    frames.insert(frames.end(), 25, 1);
    for (const HeightMode mode :
         {HeightMode::Raise, HeightMode::Lower, HeightMode::Flatten, HeightMode::Smooth}) {
        INFO("mode " << static_cast<int>(mode));
        CHECK(painted(mode, {900}) == painted(mode, frames));
    }
    INFO("roughening");
    CHECK(painted(HeightMode::Flatten, {900}, true) == painted(HeightMode::Flatten, frames, true));
}

TEST_CASE("Roughening level ground repeats from its seed and undoes exactly", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const auto roughen = [](EditorDocument& document, std::uint32_t seed) {
        DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
        static_cast<void>(document.beginStroke());
        sample(document, display, {.mode = HeightMode::Flatten, .seed = seed}, {.radius = 5}, kCentre, 500,
               true);
        document.endStroke();
        return fileBytes(document);
    };
    // Height 0, so that a downward step that wrapped round would show as a peak.
    EditorDocument document = EditorDocument::flat(kEdge, kEdge, testing::rules());
    const std::string flat = fileBytes(document);
    const std::string rough = roughen(document, 7);
    CHECK(rough != flat);
    CHECK(std::ranges::max(document.data().map.terrain.heights()) < 128);
    REQUIRE(document.undo());
    CHECK(fileBytes(document) == flat);
    CHECK(roughen(document, 7) == rough);
    REQUIRE(document.undo());
    CHECK(roughen(document, 8) != rough);
}

TEST_CASE("The height brush moves the ground under a house and stops at the ends of the range", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    content::MapDocument furnished = testing::furnishedMap();
    furnished.meta.locations = {{.human = true}}; // the storehouse needs an owner to be saved
    EditorDocument document(std::move(furnished), testing::rules());
    DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
    const sim::Terrain& terrain = document.data().map.terrain;
    const BrushArea area{.shape = Shape::Square, .radius = kMaxBrushRadius};

    static_cast<void>(document.beginStroke());
    sample(document, display, {.unitsPerSecond = kMaxHeightSpeed}, area, {16, 16}, 60'000);
    CHECK(terrain.heightAt(16, 16) == sim::Terrain::kMaxHeight);
    CHECK(terrain.heightAt(10, 12) > 0); // a corner of the storehouse
    // The storehouse stands on the slope, in the edited world and in one built from the document.
    CHECK_FALSE(display.world().houseAt({10, 12}).empty());
    const DisplayWorld rebuilt(document.data(), testing::gameData().sim, content::testing::testLogger());
    CHECK(stateHash(display.world()) == stateHash(rebuilt.world()));
    CHECK_FALSE(rebuilt.world().houseAt({10, 12}).empty());
    CHECK_FALSE(fileBytes(document).empty()); // the save accepts it
    sample(document, display, {.unitsPerSecond = kMaxHeightSpeed}, area, {16, 16}, 60'000, true);
    CHECK(terrain.heightAt(16, 16) == 0);
    document.endStroke();
}
