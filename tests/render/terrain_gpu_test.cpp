// GPU seam tests for the terrain renderer: render into an offscreen framebuffer cleared to magenta and check
// that no magenta survives inside the map's projected area (a crack between tiles or a missing tile would
// show it). They need a GL 4.6 driver; when no window or context can be created the tests are skipped, not
// failed. Set KR_RENDER_DUMP_DIR to a directory to also get BMP screenshots of the real-tileset test.

#include <kr/data/rxx_file.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/platform/gl.hpp>
#include <kr/platform/window.hpp>
#include <kr/render/terrain_appearance.hpp>
#include <kr/render/terrain_picking.hpp>
#include <kr/render/terrain_renderer.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/terrain_generator.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace fs = std::filesystem;

using kr::render::TerrainCamera;
using kr::render::TerrainPick;
using kr::render::TerrainRenderer;
using kr::render::TerrainStyle;
using kr::render::Viewport;
using kr::sim::Terrain;
using kr::sim::TerrainKind;

namespace {

    constexpr Viewport kViewport{400, 300};
    constexpr std::array<std::int32_t, 4> kZooms{1, 2, 3, 4};

    std::optional<kr::platform::Window> createWindowOrSkip() {
        auto created = kr::platform::Window::create(160, 120, "kr_render_gpu_tests");
        if (!created.ok()) {
            SKIP("no GL 4.6 context: " + created.error);
        }
        return std::move(created.window);
    }

    // Offscreen RGBA8 colour target, so the result does not depend on the window's size, DPI or visibility.
    class OffscreenTarget {
    public:
        explicit OffscreenTarget(Viewport size) : m_size(size) {
            glCreateFramebuffers(1, &m_framebuffer);
            glCreateRenderbuffers(1, &m_colour);
            glNamedRenderbufferStorage(m_colour, GL_RGBA8, size.width, size.height);
            glNamedFramebufferRenderbuffer(m_framebuffer, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, m_colour);
        }
        OffscreenTarget(const OffscreenTarget&) = delete;
        OffscreenTarget& operator=(const OffscreenTarget&) = delete;
        ~OffscreenTarget() {
            glDeleteFramebuffers(1, &m_framebuffer);
            glDeleteRenderbuffers(1, &m_colour);
        }

        [[nodiscard]] bool complete() const {
            return glCheckNamedFramebufferStatus(m_framebuffer, GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
        }

        // Returns RGBA rows top-down (screen order).
        std::vector<std::uint8_t> render(const TerrainRenderer& renderer, const TerrainCamera& camera,
                                         const std::optional<TerrainPick>& highlight = std::nullopt) {
            glBindFramebuffer(GL_FRAMEBUFFER, m_framebuffer);
            glViewport(0, 0, m_size.width, m_size.height);
            glClearColor(1.0F, 0.0F, 1.0F, 1.0F);
            glClear(GL_COLOR_BUFFER_BIT);
            renderer.draw(camera, m_size);
            if (highlight) {
                renderer.drawHighlight(camera, m_size, *highlight);
            }
            const auto rowBytes = static_cast<std::size_t>(m_size.width) * 4;
            std::vector<std::uint8_t> bottomUp(rowBytes * static_cast<std::size_t>(m_size.height));
            glPixelStorei(GL_PACK_ALIGNMENT, 1);
            glReadPixels(0, 0, m_size.width, m_size.height, GL_RGBA, GL_UNSIGNED_BYTE, bottomUp.data());
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            std::vector<std::uint8_t> topDown(bottomUp.size());
            for (std::size_t row = 0; row < static_cast<std::size_t>(m_size.height); ++row) {
                const std::size_t source = static_cast<std::size_t>(m_size.height) - 1 - row;
                std::copy_n(bottomUp.begin() + static_cast<std::ptrdiff_t>(source * rowBytes), rowBytes,
                            topDown.begin() + static_cast<std::ptrdiff_t>(row * rowBytes));
            }
            return topDown;
        }

    private:
        Viewport m_size;
        GLuint m_framebuffer = 0;
        GLuint m_colour = 0;
    };

    // Four opaque 32 x 32 tiles with texel detail; green never reaches 0, so no lighting can turn them
    // magenta.
    std::vector<kr::data::RxxSprite> syntheticTileset() {
        std::vector<kr::data::RxxSprite> sprites(4);
        for (std::size_t tile = 0; tile < sprites.size(); ++tile) {
            auto& sprite = sprites[tile];
            sprite.index = static_cast<std::int32_t>(tile + 1);
            sprite.present = true;
            sprite.width = 32;
            sprite.height = 32;
            sprite.rgba.resize(32 * 32 * 4);
            for (std::size_t texel = 0; texel < 32 * 32; ++texel) {
                const bool checker = ((texel % 32) / 4 + (texel / 32) / 4) % 2 == 0;
                sprite.rgba[texel * 4 + 0] = static_cast<std::uint8_t>(40 + 50 * tile);
                sprite.rgba[texel * 4 + 1] = static_cast<std::uint8_t>(checker ? 120 : 90);
                sprite.rgba[texel * 4 + 2] = static_cast<std::uint8_t>(checker ? 60 : 30);
                sprite.rgba[texel * 4 + 3] = 255;
            }
        }
        return sprites;
    }

    TerrainStyle syntheticStyle() {
        std::vector<kr::data::TerrainBaseTile> kinds;
        for (std::int16_t kind = 0; kind < kr::sim::kTerrainKindCount; ++kind) {
            kinds.push_back({static_cast<std::uint16_t>(kind % 4), kind});
        }
        return TerrainStyle(std::move(kinds));
    }

    TerrainRenderer createRenderer(std::span<const kr::data::RxxSprite> tileset, TerrainStyle style) {
        auto created = TerrainRenderer::create(tileset, std::move(style));
        INFO(created.error);
        REQUIRE(created.ok());
        return std::move(*created.renderer);
    }

    std::uint8_t spikyHeight(std::int32_t x, std::int32_t y) {
        return static_cast<std::uint8_t>((x * 37 + y * 91 + x * y * 13) % (Terrain::kMaxHeight + 1));
    }

    // Steep, irregular heights (neighbours differ by up to the full range) and mixed kinds.
    Terrain spikyTerrain(std::int32_t width, std::int32_t height) {
        Terrain terrain(width, height);
        for (std::int32_t y = 0; y <= height; ++y) {
            for (std::int32_t x = 0; x <= width; ++x) {
                terrain.setVertexHeight(x, y, spikyHeight(x, y));
                terrain.setVertexKind(x, y, static_cast<TerrainKind>((x + 2 * y) % 3 + 1));
            }
        }
        return terrain;
    }

    bool isMagenta(const std::vector<std::uint8_t>& pixels, int x, int y) {
        const std::size_t i = (static_cast<std::size_t>(y) * static_cast<std::size_t>(kViewport.width) +
                               static_cast<std::size_t>(x)) *
                              4;
        return pixels[i] == 255 && pixels[i + 1] == 0 && pixels[i + 2] == 255;
    }

    // Screen pixels certainly covered by the map: every screen column is covered from the (lifted) top edge
    // to the (lifted) bottom edge, so the band between origin.y and the bottom edge at maximum lift is
    // inside, minus a one-tile margin at the map border.
    struct PixelRect {
        int x0 = 0;
        int y0 = 0;
        int x1 = 0;
        int y1 = 0;
    };

    PixelRect coveredPixels(const TerrainCamera& camera, std::int32_t mapWidth, std::int32_t mapHeight) {
        const auto origin = kr::render::terrainOrigin(camera, kViewport);
        const float tile = 32.0F * static_cast<float>(camera.zoom);
        const float maxLift = static_cast<float>(Terrain::kMaxHeight * kr::render::kLiftTexelsPerHeightNum) /
                              static_cast<float>(kr::render::kLiftTexelsPerHeightDen) *
                              static_cast<float>(camera.zoom);
        const float margin = tile + 2.0F;
        const auto clampX = [](float v) {
            return std::clamp(static_cast<int>(std::floor(v)), 0, kViewport.width);
        };
        const auto clampY = [](float v) {
            return std::clamp(static_cast<int>(std::floor(v)), 0, kViewport.height);
        };
        return {clampX(origin.x + margin), clampY(origin.y + margin),
                clampX(origin.x + static_cast<float>(mapWidth) * tile - margin),
                clampY(origin.y + static_cast<float>(mapHeight) * tile - maxLift - margin)};
    }

    // Returns the number of checked pixels; fails on the first magenta one.
    int checkNoMagenta(const std::vector<std::uint8_t>& pixels, const TerrainCamera& camera,
                       std::int32_t mapWidth, std::int32_t mapHeight) {
        const PixelRect rect = coveredPixels(camera, mapWidth, mapHeight);
        int checked = 0;
        for (int y = rect.y0; y < rect.y1; ++y) {
            for (int x = rect.x0; x < rect.x1; ++x) {
                if (isMagenta(pixels, x, y)) {
                    FAIL_CHECK("magenta at (" << x << ", " << y << "), camera (" << camera.centreX << ", "
                                              << camera.centreY << ") zoom " << camera.zoom);
                    return checked;
                }
                ++checked;
            }
        }
        return checked;
    }

    void sweepCameras(OffscreenTarget& target, const TerrainRenderer& renderer, std::int32_t mapWidth,
                      std::int32_t mapHeight) {
        for (const std::int32_t zoom : kZooms) {
            // Sub-pixel steps at every zoom: 1 / 32 tile is one texel.
            for (int step = 0; step < 12; ++step) {
                const TerrainCamera camera{
                    static_cast<float>(mapWidth) * 0.5F + static_cast<float>(step) * 0.0173F,
                    static_cast<float>(mapHeight) * 0.5F + static_cast<float>(step) * 0.0119F, zoom};
                const auto pixels = target.render(renderer, camera);
                CHECK(checkNoMagenta(pixels, camera, mapWidth, mapHeight) > 0);
            }
        }
    }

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

}

TEST_CASE("terrain has no cracks on flat and hilly maps over a camera sweep", "[render][gpu]") {
    auto window = createWindowOrSkip();
    OffscreenTarget target(kViewport);
    REQUIRE(target.complete());
    const auto tileset = syntheticTileset();

    SECTION("flat") {
        const Terrain terrain(12, 10);
        TerrainRenderer renderer = createRenderer(tileset, syntheticStyle());
        renderer.setTerrain(terrain.view(), 5);
        sweepCameras(target, renderer, terrain.width(), terrain.height());
    }
    SECTION("generated hills") {
        const Terrain terrain = kr::sim::generateTerrain({24, 20, 3});
        TerrainRenderer renderer = createRenderer(tileset, syntheticStyle());
        renderer.setTerrain(terrain.view(), 5);
        sweepCameras(target, renderer, terrain.width(), terrain.height());
    }
    SECTION("spiky heights") {
        const Terrain terrain = spikyTerrain(12, 10);
        TerrainRenderer renderer = createRenderer(tileset, syntheticStyle());
        renderer.setTerrain(terrain.view(), 5);
        sweepCameras(target, renderer, terrain.width(), terrain.height());
    }
}

TEST_CASE("update() with dirty rectangles gives the same picture as a full upload", "[render][gpu]") {
    auto window = createWindowOrSkip();
    OffscreenTarget target(kViewport);
    REQUIRE(target.complete());
    const auto tileset = syntheticTileset();

    kr::sim::World world(Terrain(12, 10));
    TerrainRenderer incremental = createRenderer(tileset, syntheticStyle());
    incremental.setTerrain(world.terrainView(), 9);

    for (std::int32_t y = 3; y <= 6; ++y) {
        for (std::int32_t x = 4; x <= 7; ++x) {
            world.enqueue(kr::sim::SetVertexHeight{x, y, spikyHeight(x, y)});
        }
    }
    world.tick();
    incremental.update(world.terrainView(), world.lastTerrainDirty());
    world.enqueue(kr::sim::SetVertexKind{2, 7, TerrainKind::Moss});
    world.enqueue(kr::sim::SetVertexKind{9, 2, TerrainKind::PaleGrass});
    world.enqueue(kr::sim::SetVertexKind{10, 2, TerrainKind::PaleGrass});
    world.tick();
    incremental.update(world.terrainView(), world.lastTerrainDirty());

    TerrainRenderer full = createRenderer(tileset, syntheticStyle());
    full.setTerrain(world.terrainView(), 9);

    for (const std::int32_t zoom : {1, 2}) {
        const TerrainCamera camera{6.0F, 5.0F, zoom};
        CHECK(target.render(incremental, camera) == target.render(full, camera));
    }
}

TEST_CASE("drawHighlight outlines the picked tile and marks the picked vertex on the heights",
          "[render][gpu]") {
    auto window = createWindowOrSkip();
    OffscreenTarget target(kViewport);
    REQUIRE(target.complete());
    const auto tileset = syntheticTileset();
    Terrain terrain(12, 10);
    terrain.setVertexHeight(4, 3, 85); // 85 * 48 / 85 = 48 px up at zoom 1
    TerrainRenderer renderer = createRenderer(tileset, syntheticStyle());
    renderer.setTerrain(terrain.view(), 9);

    // Centre (6, 5) at zoom 1 in 400 x 300: origin (8, -10); vertex (4, 3) drawn at (136, 86 - 48).
    const TerrainCamera camera{6.0F, 5.0F, 1};
    const auto pick = kr::render::pickTerrain(terrain.view(), camera, kViewport, {136.5F, 39.5F});
    REQUIRE(pick.has_value());
    CHECK(pick->vertexX == 4);
    CHECK(pick->vertexY == 3);

    const auto pixels = target.render(renderer, camera, TerrainPick{3, 2, 4, 3});
    const auto colourAt = [&](int x, int y) {
        const auto offset = (static_cast<std::size_t>(y) * kViewport.width + static_cast<std::size_t>(x)) * 4;
        return std::array<int, 3>{pixels[offset], pixels[offset + 1], pixels[offset + 2]};
    };
    CHECK(colourAt(136, 38) == std::array<int, 3>{255, 64, 0});    // vertex marker
    CHECK(colourAt(110, 54) == std::array<int, 3>{255, 242, 153}); // flat top edge of tile (3, 2)
}

TEST_CASE("generated world with the real KaM tileset has no cracks", "[render][gpu][kam]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    auto window = createWindowOrSkip();
    OffscreenTarget target(kViewport);
    REQUIRE(target.complete());

    const auto terrainKinds = kr::data::readTerrainKinds(KR_TERRAIN_KINDS_PATH);
    INFO(terrainKinds.error.toString());
    REQUIRE(terrainKinds.ok());
    const auto tileset = kr::data::readRxx(fs::path(kamDir) / "data" / "Sprites" / "Tileset.rxx",
                                           kr::data::RxxLayout::Standard);
    REQUIRE(tileset.ok());

    const Terrain terrain = kr::sim::generateTerrain({128, 128, 1});
    TerrainRenderer renderer =
        createRenderer(tileset.file.sprites, TerrainStyle(terrainKinds.table.baseTiles()));
    renderer.setTerrain(terrain.view(), 1);
    sweepCameras(target, renderer, terrain.width(), terrain.height());

    if (const char* dumpDir = std::getenv("KR_RENDER_DUMP_DIR"); dumpDir != nullptr) {
        const std::array<TerrainCamera, 4> shots{
            TerrainCamera{64.0F, 64.0F, 1}, TerrainCamera{64.0F, 64.0F, 2}, TerrainCamera{64.3F, 64.2F, 3},
            TerrainCamera{4.0F, 3.0F, 1}};
        for (std::size_t i = 0; i < shots.size(); ++i) {
            writeBmp(fs::path(dumpDir) / ("terrain_" + std::to_string(i) + ".bmp"),
                     target.render(renderer, shots[i]), kViewport);
        }
    }
}
