// GPU test of a real campaign map: the first TSK map loaded the way the game does it (loadOriginalMap, saved
// look, real tileset, masks and tiles.json), rendered offscreen. Needs KR_KAM_REMAKE_DIR and a GL 4.6
// driver, else it is skipped. Set KR_RENDER_DUMP_DIR to a directory to get BMP screenshots of the map centre
// and its four corners (to check the darkened map border by eye).

#include "../render/gpu_test_support.hpp"

#include <kr/content/original_map.hpp>
#include <kr/data/kam_tiles.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/map_file.hpp>
#include <kr/data/map_object_rules.hpp>
#include <kr/data/rxx_file.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/terrain_transitions.hpp>
#include <kr/data/tile_look_conversion.hpp>
#include <kr/data/tile_overlays.hpp>
#include <kr/render/terrain_renderer.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

using kr::render::TerrainCamera;
using kr::render::Viewport;

namespace {

    constexpr Viewport kViewport{512, 384};

    void writeBmp(const fs::path& path, const std::vector<std::uint8_t>& rgbaTopDown, Viewport size) {
        const auto width = static_cast<std::uint32_t>(size.width);
        const auto height = static_cast<std::uint32_t>(size.height);
        const std::uint32_t imageBytes = width * height * 4;
        std::vector<std::uint8_t> header(54, 0);
        const auto put32 = [&header](std::size_t at, std::uint32_t value) {
            for (std::size_t i = 0; i < 4; ++i) {
                header[at + i] = static_cast<std::uint8_t>(value >> (8 * i));
            }
        };
        header[0] = 'B';
        header[1] = 'M';
        put32(2, 54 + imageBytes);
        put32(10, 54);
        put32(14, 40);
        put32(18, width);
        put32(22, static_cast<std::uint32_t>(-static_cast<std::int32_t>(height))); // negative: rows top-down
        header[26] = 1;
        header[28] = 32;
        put32(34, imageBytes);
        std::vector<std::uint8_t> bgra(rgbaTopDown.size());
        for (std::size_t i = 0; i < rgbaTopDown.size(); i += 4) {
            bgra[i] = rgbaTopDown[i + 2];
            bgra[i + 1] = rgbaTopDown[i + 1];
            bgra[i + 2] = rgbaTopDown[i];
            bgra[i + 3] = rgbaTopDown[i + 3];
        }
        std::ofstream file(path, std::ios::binary);
        file.write(reinterpret_cast<const char*>(header.data()), static_cast<std::streamsize>(header.size()));
        file.write(reinterpret_cast<const char*>(bgra.data()), static_cast<std::streamsize>(bgra.size()));
    }

    std::size_t distinctColours(const std::vector<std::uint8_t>& rgba) {
        std::set<std::uint32_t> colours;
        for (std::size_t i = 0; i + 3 < rgba.size(); i += 4) {
            colours.insert(std::uint32_t{rgba[i]} | std::uint32_t{rgba[i + 1]} << 8 |
                           std::uint32_t{rgba[i + 2]} << 16);
        }
        return colours.size();
    }

    // The game's own data and the KaM Remake files the terrain pass needs, read like the game does.
    struct RealAssets {
        kr::data::TerrainKindsResult kinds;
        kr::data::TerrainTransitionsResult transitions;
        kr::data::MaskImageTilesResult masks;
        kr::data::TileDefinitionsResult definitions;
        kr::data::RxxReadResult tileset;
        fs::path mapPath;

        explicit RealAssets(const fs::path& kam)
            : kinds(kr::data::readTerrainKinds(KR_TERRAIN_KINDS_PATH)),
              transitions(kr::data::readTerrainTransitions(KR_TERRAIN_TRANSITIONS_PATH, kinds.table)),
              masks(kr::data::maskImageTiles(transitions.transitions)),
              definitions(kr::data::readKamTiles(kam / "data" / "defines" / "tiles.json", kinds.table)),
              tileset(
                  kr::data::readRxx(kam / "data" / "Sprites" / "Tileset.rxx", kr::data::RxxLayout::Standard)),
              mapPath(kam / "Campaigns" / "The Shattered Kingdom" / "TSK01" / "TSK01.map") {
            INFO(kinds.error.toString()
                 << transitions.error.toString() << masks.message << definitions.error.toString());
            REQUIRE((kinds.ok() && transitions.ok() && masks.ok() && definitions.ok() && tileset.ok()));
        }

        kr::render::TerrainRenderer renderer(const kr::data::TileOverlayRules* overlays = nullptr) const {
            return gpu_test::createRenderer(
                tileset.file.sprites,
                kr::render::TerrainStyle(kinds.table.baseTiles(), transitions.transitions),
                {masks.tileIds, definitions.tiles, overlays});
        }
    };

}

TEST_CASE("the first TSK campaign map renders with its saved look", "[game][gpu][kam]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const RealAssets assets{fs::path(kamDir)};
    const auto file = kr::data::readMap(assets.mapPath);
    INFO(file.message);
    REQUIRE(file.ok());
    auto loaded = kr::content::loadOriginalMap(file.file, assets.transitions.transitions);
    INFO(loaded.error);
    REQUIRE(loaded.ok());
    const kr::sim::Terrain& terrain = loaded.map->terrain;

    auto window = gpu_test::createWindowOrSkip();
    gpu_test::OffscreenTarget target(kViewport);
    REQUIRE(target.complete());
    kr::render::TerrainRenderer renderer = assets.renderer();
    renderer.setTerrain(terrain.view(), 1, std::move(loaded.map->look));

    const auto width = static_cast<float>(terrain.width());
    const auto height = static_cast<float>(terrain.height());
    const auto centre = target.render(renderer, {width * 0.5F, height * 0.5F, 1});
    CHECK(distinctColours(centre) > 64);

    if (const char* dumpDir = std::getenv("KR_RENDER_DUMP_DIR"); dumpDir != nullptr) {
        // Corner shots keep a few tiles of void beside the map; the bottom ones sit higher because vertices
        // are lifted by their height.
        const float marginX = 5.0F;
        const float marginTop = 4.0F;
        const float marginBottom = 2.0F;
        const std::array<std::pair<const char*, TerrainCamera>, 5> shots{{
            {"centre", {width * 0.5F, height * 0.5F, 1}},
            {"top_left", {marginX, marginTop, 1}},
            {"top_right", {width - marginX, marginTop, 1}},
            {"bottom_left", {marginX, height - marginBottom, 1}},
            {"bottom_right", {width - marginX, height - marginBottom, 1}},
        }};
        fs::create_directories(dumpDir);
        for (const auto& [name, camera] : shots) {
            writeBmp(fs::path(dumpDir) / ("tsk01_" + std::string(name) + ".bmp"),
                     target.render(renderer, camera), kViewport);
        }
    }
}

TEST_CASE("the first TSK campaign map shows its mission roads", "[game][gpu][kam]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const fs::path kam(kamDir);
    const RealAssets assets(kam);
    const auto elements = kr::data::readMapElements(kam / "data" / "defines" / "mapelem.dat");
    const auto objectRules = kr::data::readMapObjectRules(KR_OBJECTS_ASSETS_DIR "/map_objects.json");
    const auto overlays = kr::data::readTileOverlayRules(KR_TERRAIN_ASSETS_DIR "/overlays.json");
    REQUIRE((elements.ok() && objectRules.ok() && overlays.ok()));
    const kr::data::HouseTypeTable noHouses;
    const kr::content::MissionTerrainRules rules{objectRules.table,
                                                 assets.kinds.table,
                                                 assets.definitions.tiles,
                                                 elements.elements,
                                                 noHouses,
                                                 {},
                                                 nullptr,
                                                 nullptr};
    std::string note;
    auto loaded = kr::content::loadMapFile(assets.mapPath, assets.transitions.transitions, &rules, note);
    INFO(loaded.error << note);
    REQUIRE((loaded.ok() && note.empty()));
    const kr::sim::TerrainView view = loaded.map->terrain.view();
    const auto road = std::ranges::find(view.overlays, static_cast<std::uint8_t>(kr::sim::TileOverlay::Road));
    REQUIRE(road != view.overlays.end());
    const auto roadIndex = static_cast<std::int32_t>(road - view.overlays.begin());
    const std::int32_t roadX = roadIndex % view.width;
    const std::int32_t roadY = roadIndex / view.width;

    auto window = gpu_test::createWindowOrSkip();
    gpu_test::OffscreenTarget target(kViewport);
    REQUIRE(target.complete());
    // The same view with and without overlays, one texel per pixel, centred on the first road tile's centre.
    const TerrainCamera camera{static_cast<float>(roadX) + 0.5F, static_cast<float>(roadY) + 0.5F, 32.0F};
    kr::render::TerrainRenderer withRoads = assets.renderer(&overlays.rules);
    withRoads.setTerrain(view, 1, loaded.map->look);
    const auto roads = target.render(withRoads, camera);
    kr::render::TerrainRenderer plain = assets.renderer();
    plain.setTerrain(view, 1, loaded.map->look);
    const auto bare = target.render(plain, camera);
    // The road tile's quad is lifted by its heights; a 16 x 16 block at the view centre stays on it.
    std::size_t changed = 0;
    for (int y = kViewport.height / 2 - 8; y < kViewport.height / 2 + 8; ++y) {
        for (int x = kViewport.width / 2 - 8; x < kViewport.width / 2 + 8; ++x) {
            const auto at = (static_cast<std::size_t>(y) * static_cast<std::size_t>(kViewport.width) +
                             static_cast<std::size_t>(x)) *
                            4;
            changed +=
                roads[at] != bare[at] || roads[at + 1] != bare[at + 1] || roads[at + 2] != bare[at + 2];
        }
    }
    INFO("road tile " << roadX << ", " << roadY);
    CHECK(changed > 64);
    if (const char* dumpDir = std::getenv("KR_RENDER_DUMP_DIR"); dumpDir != nullptr) {
        fs::create_directories(dumpDir);
        writeBmp(fs::path(dumpDir) / "tsk01_roads.bmp", roads, kViewport);
        writeBmp(fs::path(dumpDir) / "tsk01_no_roads.bmp", bare, kViewport);
    }
}