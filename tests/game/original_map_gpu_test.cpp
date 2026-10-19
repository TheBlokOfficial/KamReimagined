// GPU test of a real campaign map: the first TSK map loaded the way the game does it (loadOriginalMap, saved
// look, real tileset, masks and tiles.json), rendered offscreen. Needs KR_KAM_REMAKE_DIR and a GL 4.6
// driver, else it is skipped. Set KR_RENDER_DUMP_DIR to a directory to get BMP screenshots of the map centre
// and its four corners (to check the darkened map border by eye).

#include "../render/gpu_test_support.hpp"

#include <kr/data/kam_tiles.hpp>
#include <kr/data/map_file.hpp>
#include <kr/data/rxx_file.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/terrain_transitions.hpp>
#include <kr/data/tile_look_conversion.hpp>
#include <kr/game/original_map.hpp>
#include <kr/render/terrain_renderer.hpp>

#include <catch2/catch_test_macros.hpp>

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

}

TEST_CASE("the first TSK campaign map renders with its saved look", "[game][gpu][kam]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const fs::path kam(kamDir);
    const auto kinds = kr::data::readTerrainKinds(KR_TERRAIN_KINDS_PATH);
    INFO(kinds.error.toString());
    REQUIRE(kinds.ok());
    auto transitions = kr::data::readTerrainTransitions(KR_TERRAIN_TRANSITIONS_PATH, kinds.table);
    INFO(transitions.error.toString());
    REQUIRE(transitions.ok());
    const auto masks = kr::data::maskImageTiles(transitions.transitions);
    INFO(masks.message);
    REQUIRE(masks.ok());
    const auto definitions = kr::data::readKamTiles(kam / "data" / "defines" / "tiles.json", kinds.table);
    INFO(definitions.error.toString());
    REQUIRE(definitions.ok());
    const auto tileset =
        kr::data::readRxx(kam / "data" / "Sprites" / "Tileset.rxx", kr::data::RxxLayout::Standard);
    REQUIRE(tileset.ok());
    const fs::path mapPath = kam / "Campaigns" / "The Shattered Kingdom" / "TSK01" / "TSK01.map";
    const auto file = kr::data::readMap(mapPath);
    INFO(file.message);
    REQUIRE(file.ok());
    auto loaded = kr::game::loadOriginalMap(file.file, transitions.transitions);
    INFO(loaded.error);
    REQUIRE(loaded.ok());
    const kr::sim::Terrain& terrain = loaded.map->terrain;

    auto window = gpu_test::createWindowOrSkip();
    gpu_test::OffscreenTarget target(kViewport);
    REQUIRE(target.complete());
    kr::render::TerrainRenderer renderer = gpu_test::createRenderer(
        tileset.file.sprites, kr::render::TerrainStyle(kinds.table.baseTiles(), transitions.transitions),
        {masks.tileIds, definitions.tiles});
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
