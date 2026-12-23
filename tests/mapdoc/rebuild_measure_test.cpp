#include "mapdoc_support.hpp"

#include <kr/content/original_map.hpp>
#include <kr/data/map_file.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>

using namespace kr;
using namespace kr::mapdoc;

namespace {

    constexpr std::int32_t kHouses = 200;
    constexpr std::int32_t kUnits = 500;
    constexpr std::int32_t kFields = 1000;

    template <class Function> double medianMs(Function&& function) {
        std::array<double, 5> times{};
        for (double& time : times) {
            const auto start = std::chrono::steady_clock::now();
            function();
            time =
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        }
        std::ranges::sort(times);
        return times[times.size() / 2];
    }

    void report(const std::string& name, const content::MapDocument& document, DisplayWorld& display) {
        content::OriginalMap source = document.map;
        source.look = {}; // a rebuild leaves the look out of its copy
        std::size_t copiedTiles = 0;
        const double copy = medianMs([&] {
            const content::OriginalMap copied = source;
            copiedTiles = copied.terrain.objects().size();
        });
        const double rebuild = medianMs(
            [&] { display.mirror(document, Change{.terrain = {}, .removed = {}, .rebuild = true}); });
        std::cout << "rebuild " << name << " " << source.terrain.width() << "x" << source.terrain.height()
                  << ": " << rebuild << " ms, of which the map copy " << copy << " ms; "
                  << display.world().houses().size() << " houses, " << display.world().units().size()
                  << " units, " << display.world().fields().size() << " fields" << std::endl;
        CHECK(copiedTiles > 0);
    }

    // The median of erasing `entity` of `list` and settling, over five erases that are each undone.
    template <class T>
    void reportErase(const std::string& name, content::MapDocument& document, DisplayWorld& display,
                     std::vector<T> content::OriginalMap::* list) {
        const T value = (document.map.*list).back();
        const std::uint32_t builds = display.builds();
        std::array<double, 5> erase{};
        std::array<double, 5> restore{};
        const auto timed = [&](const Change& change) {
            const auto start = std::chrono::steady_clock::now();
            display.mirror(document, change);
            display.settle();
            return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start)
                .count();
        };
        for (std::size_t i = 0; i < erase.size(); ++i) {
            (document.map.*list).pop_back();
            erase[i] = timed(Change{.terrain = {}, .removed = {value}});
            (document.map.*list).push_back(value);
            restore[i] = timed(Change{.terrain = {}, .removed = {}, .added = {value}});
        }
        std::ranges::sort(erase);
        std::ranges::sort(restore);
        const double rebuild = medianMs(
            [&] { display.mirror(document, Change{.terrain = {}, .removed = {}, .rebuild = true}); });
        std::cout << "erase " << name << " " << document.map.terrain.width() << ": " << erase[2]
                  << " ms, restore " << restore[2] << " ms, rebuild " << rebuild << " ms" << std::endl;
        CHECK(display.builds() == builds + 5);
        CHECK(erase[2] * 4 < rebuild);
        CHECK(restore[2] * 4 < rebuild);
    }

    // Flat grass with storehouses, serfs and young corn fields, none overlapping.
    content::MapDocument crowdedMap(std::int32_t edge) {
        const auto& types = testing::gameData().sim.houseTypes.types;
        const auto store = std::ranges::find(types, "store", &data::HouseTypeDefinition::key);
        REQUIRE(store != types.end());
        content::OriginalMap map{.terrain = sim::Terrain(edge, edge),
                                 .look = {},
                                 .houses = {},
                                 .playerColors = content::defaultPlayerColors(testing::gameData().import),
                                 .units = {},
                                 .groups = {},
                                 .groupOrders = {},
                                 .alliances = {},
                                 .houseLocks = {},
                                 .fields = {}};
        for (std::int32_t i = 0; i < kHouses; ++i) {
            map.houses.push_back({.type = store->id, .owner = 0, .x = 8 + i % 20 * 8, .y = 8 + i / 20 * 8});
        }
        for (std::int32_t i = 0; i < kUnits; ++i) {
            map.units.push_back({.type = {}, .owner = 0, .tile = {8 + i % 100 * 2, 100 + i / 100 * 2}});
        }
        for (std::int32_t i = 0; i < kFields; ++i) {
            map.fields.push_back(
                {.tile = {8 + i % 100, 140 + i / 100}, .kind = sim::FieldKind::Corn, .stage = 0});
        }
        return content::MapDocument{.map = std::move(map)};
    }

}

TEST_CASE("Display world rebuild time with many entities", "[mapdoc][.measure]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    for (const std::int32_t edge : {256, 1024}) {
        const content::MapDocument document = crowdedMap(edge);
        DisplayWorld display(document, testing::gameData().sim, content::testing::testLogger());
        REQUIRE(display.world().houses().size() == kHouses);
        REQUIRE(display.world().units().size() == kUnits);
        REQUIRE(display.world().fields().size() == kFields);
        report("synthetic", document, display);
        content::MapDocument edited = document;
        reportErase("house", edited, display, &content::OriginalMap::houses);
        reportErase("unit", edited, display, &content::OriginalMap::units);
        reportErase("field", edited, display, &content::OriginalMap::fields);
    }
}

TEST_CASE("Kind brush sample time on a 256 map", "[mapdoc][.measure]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document(crowdedMap(256), testing::rules());
    DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
    // The largest brush on open ground, every vertex changing kind in every sample.
    const BrushArea area{.shape = Shape::Square, .size = kMaxBrushSize};
    Stroke& stroke = document.beginStroke();
    bool iron = false;
    const double sample = medianMs([&] {
        iron = !iron;
        paint(stroke, display.world(), KindBrush{iron ? sim::TerrainKind::Iron : sim::TerrainKind::Dirt},
              area, {220, 220}, 16, false);
        display.mirror(document.data(), stroke.takeChange());
        display.settle();
    });
    document.endStroke();
    std::cout << "kind sample 256, size " << area.size << ": " << sample << " ms" << std::endl;
    CHECK(document.data().map.terrain.kindAt(220, 220) == sim::TerrainKind::Iron);
}

TEST_CASE("Height brush sample time on a 256 map", "[mapdoc][.measure]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    content::MapDocument rough = crowdedMap(256);
    for (std::int32_t y = 0; y <= 256; ++y) {
        for (std::int32_t x = 0; x <= 256; ++x) {
            rough.map.terrain.setVertexHeight(x, y, static_cast<std::uint8_t>((x + y) % 2 * 100));
        }
    }
    EditorDocument document(std::move(rough), testing::rules());
    DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
    // The costliest mode with the largest brush on open ground, a tenth of a second in each sample.
    const BrushArea area{.shape = Shape::Square, .radius = kMaxBrushRadius};
    Stroke& stroke = document.beginStroke();
    const double sample = medianMs([&] {
        paint(stroke, display.world(), HeightBrush{.mode = HeightMode::Smooth, .unitsPerSecond = 150}, area,
              {220, 220}, 100, false);
        display.mirror(document.data(), stroke.takeChange());
        display.settle();
    });
    document.endStroke();
    std::cout << "height sample 256, smooth, radius " << area.radius << ": " << sample << " ms" << std::endl;
    CHECK(document.data().map.terrain.heightAt(220, 220) != 0);
}

TEST_CASE("Brush sample time on the largest map", "[mapdoc][.measure]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    content::MapDocument rough = crowdedMap(1024);
    for (std::int32_t y = 0; y <= 1024; ++y) {
        for (std::int32_t x = 0; x <= 1024; ++x) {
            rough.map.terrain.setVertexHeight(x, y, static_cast<std::uint8_t>((x + y) % 2 * 100));
        }
    }
    EditorDocument document(std::move(rough), testing::rules());
    const DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
    // The document's own work only: what the display world does with the change is measured elsewhere.
    const BrushArea height{.shape = Shape::Square, .radius = kMaxBrushRadius};
    const BrushArea ground{.shape = Shape::Square, .size = kMaxBrushSize};
    bool up = false;
    Stroke& stroke = document.beginStroke();
    const double heightMs = medianMs([&] {
        up = !up;
        const HeightBrush brush{.mode = up ? HeightMode::Raise : HeightMode::Lower, .unitsPerSecond = 150};
        paint(stroke, display.world(), brush, height, {500, 500}, 100, false);
        static_cast<void>(stroke.takeChange());
    });
    bool iron = false;
    const double kindMs = medianMs([&] {
        iron = !iron;
        paint(stroke, display.world(), KindBrush{iron ? sim::TerrainKind::Iron : sim::TerrainKind::Dirt},
              ground, {600, 600}, 16, false);
        static_cast<void>(stroke.takeChange());
    });
    document.endStroke();
    const double previewMs = medianMs([&] {
        previewPaint(document, display.world(), KindBrush{sim::TerrainKind::Water}, ground, {300, 300},
                     [](const sim::TerrainView&, const sim::TerrainDirty&, std::span<const std::uint8_t>) {});
    });
    std::cout << "brush sample 1024: height " << heightMs << " ms, kind " << kindMs << " ms, preview "
              << previewMs << " ms" << std::endl;
    CHECK(document.data().map.terrain.kindAt(600, 600) == sim::TerrainKind::Iron);
}

TEST_CASE("Display world rebuild time on the largest installed map", "[mapdoc][.measure]") {
    const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
    if (dir == nullptr || content::testing::gamePackDir().empty()) {
        SKIP("needs the game data packs and KR_KAM_REMAKE_DIR");
    }
    std::filesystem::path largest;
    std::int64_t tiles = 0;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(dir)) {
        if (!entry.is_regular_file() || entry.path().extension() != ".map") {
            continue;
        }
        const data::MapReadResult size = data::readMapSize(entry.path());
        if (!size.ok()) {
            continue;
        }
        const std::int64_t count = std::int64_t{size.file.verticesX} * size.file.verticesY;
        // The name breaks ties, so the choice does not depend on the order of the directory.
        if (count > tiles || (count == tiles && entry.path() < largest)) {
            largest = entry.path();
            tiles = count;
        }
    }
    REQUIRE(tiles > 0);

    const auto& game = testing::gameData();
    const content::MissionTerrainRules rules = content::makeMissionRules(game.sim, game.import);
    std::string note;
    content::OriginalMapResult loaded = content::loadMapFile(largest, game.import.transitions, &rules, note);
    INFO(loaded.error);
    REQUIRE(loaded.ok());
    const content::MapDocument document{.map = std::move(*loaded.map)};
    DisplayWorld display(document, game.sim, content::testing::testLogger());
    std::cout << "largest installed map: " << largest.string() << std::endl;
    report(largest.stem().string(), document, display);
}
