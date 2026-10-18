#include "gl_handles.hpp"
#include "terrain_shaders.hpp"

#include <kr/platform/gl.hpp>
#include <kr/render/terrain_picking.hpp>
#include <kr/render/terrain_renderer.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace kr::render {

    namespace {

        constexpr std::size_t kTileBytes = std::size_t{kTileTexels} * kTileTexels * 4;

        // Rows below the screen that the highest vertex can lift into view, rounded up.
        constexpr std::int32_t kLiftDenPerTile = kLiftTexelsPerHeightDen * kTileTexels;
        constexpr std::int32_t kMaxLiftTiles =
            (std::int32_t{sim::Terrain::kMaxHeight} * kLiftTexelsPerHeightNum + kLiftDenPerTile - 1) /
            kLiftDenPerTile;

        // Prepended to every shader source (terrain_shaders.hpp): the constants shared with C++.
        std::string shaderPreamble() {
            return "#version 460 core\nconst float kTileTexels = " + std::to_string(kTileTexels) +
                   ".0;\nconst float kTexelsPerHeight = " + std::to_string(kLiftTexelsPerHeightNum) +
                   ".0 / " + std::to_string(kLiftTexelsPerHeightDen) + ".0;\n";
        }

        enum TextureUnit : GLuint { kHeightsUnit = 0, kAppearanceUnit = 1, kTilesUnit = 2 };

        std::string shaderLog(GLuint shader) {
            GLint length = 0;
            glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
            std::string log(static_cast<std::size_t>(std::max(length, 1)), '\0');
            glGetShaderInfoLog(shader, length, nullptr, log.data());
            return log;
        }

        std::string programLog(GLuint program) {
            GLint length = 0;
            glGetProgramiv(program, GL_INFO_LOG_LENGTH, &length);
            std::string log(static_cast<std::size_t>(std::max(length, 1)), '\0');
            glGetProgramInfoLog(program, length, nullptr, log.data());
            return log;
        }

        GlShader compileShader(GLenum type, const char* source, std::string& error) {
            GlShader shader(glCreateShader(type));
            const std::string preamble = shaderPreamble();
            const std::array<const char*, 2> sources{preamble.c_str(), source};
            glShaderSource(shader.get(), static_cast<GLsizei>(sources.size()), sources.data(), nullptr);
            glCompileShader(shader.get());
            GLint status = GL_FALSE;
            glGetShaderiv(shader.get(), GL_COMPILE_STATUS, &status);
            if (status != GL_TRUE) {
                error = std::string(type == GL_VERTEX_SHADER ? "vertex" : "fragment") +
                        " shader failed to compile: " + shaderLog(shader.get());
                return {};
            }
            return shader;
        }

        GlProgram linkProgram(const char* name, const char* vertexSource, const char* fragmentSource,
                              std::string& error) {
            const GlShader vertex = compileShader(GL_VERTEX_SHADER, vertexSource, error);
            if (vertex.get() == 0) {
                return {};
            }
            const GlShader fragment = compileShader(GL_FRAGMENT_SHADER, fragmentSource, error);
            if (fragment.get() == 0) {
                return {};
            }
            GlProgram program(glCreateProgram());
            glAttachShader(program.get(), vertex.get());
            glAttachShader(program.get(), fragment.get());
            glLinkProgram(program.get());
            GLint status = GL_FALSE;
            glGetProgramiv(program.get(), GL_LINK_STATUS, &status);
            if (status != GL_TRUE) {
                error = std::string(name) + " program failed to link: " + programLog(program.get());
                return {};
            }
            return program;
        }

        GlTexture createDataTexture(GLenum internalFormat, GLsizei width, GLsizei height) {
            GLuint name = 0;
            glCreateTextures(GL_TEXTURE_2D, 1, &name);
            GlTexture texture(name);
            glTextureStorage2D(name, 1, internalFormat, width, height);
            // Integer textures are incomplete with linear filtering, even when only read with texelFetch.
            glTextureParameteri(name, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTextureParameteri(name, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTextureParameteri(name, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTextureParameteri(name, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            return texture;
        }

        // Uploads the sub-rectangle [x0, x1) x [y0, y1) of a row-major array `rowLength` elements wide.
        template <typename T>
        void uploadRect(GLuint texture, GLenum format, GLenum type, const T* data, std::int32_t rowLength,
                        std::int32_t x0, std::int32_t y0, std::int32_t x1, std::int32_t y1) {
            const std::size_t offset = static_cast<std::size_t>(y0) * static_cast<std::size_t>(rowLength) +
                                       static_cast<std::size_t>(x0);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            glPixelStorei(GL_UNPACK_ROW_LENGTH, rowLength);
            glTextureSubImage2D(texture, 0, x0, y0, x1 - x0, y1 - y0, format, type, data + offset);
            glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        }

        std::int32_t floorToInt(float value) noexcept {
            return static_cast<std::int32_t>(std::floor(value));
        }

        std::int32_t ceilToInt(float value) noexcept {
            return static_cast<std::int32_t>(std::ceil(value));
        }

    }

    ScreenPoint terrainOrigin(const TerrainCamera& camera, Viewport viewport) noexcept {
        const auto pixelsPerTile = static_cast<float>(kTileTexels * camera.zoom);
        // The zoom is whole, so a whole-pixel origin puts every texel edge on a pixel edge.
        return {std::round(static_cast<float>(viewport.width) * 0.5F - camera.centreX * pixelsPerTile),
                std::round(static_cast<float>(viewport.height) * 0.5F - camera.centreY * pixelsPerTile)};
    }

    TileRect visibleTiles(const TerrainCamera& camera, Viewport viewport, std::int32_t mapWidth,
                          std::int32_t mapHeight) noexcept {
        if (camera.zoom <= 0 || viewport.width <= 0 || viewport.height <= 0) {
            return {};
        }
        const ScreenPoint origin = terrainOrigin(camera, viewport);
        const auto pixelsPerTile = static_cast<float>(kTileTexels * camera.zoom);
        const float left = -origin.x / pixelsPerTile;
        const float top = -origin.y / pixelsPerTile;
        const float right = left + static_cast<float>(viewport.width) / pixelsPerTile;
        const float bottom = top + static_cast<float>(viewport.height) / pixelsPerTile;
        return TileRect{
            std::clamp(floorToInt(left), 0, mapWidth),
            std::clamp(floorToInt(top), 0, mapHeight),
            std::clamp(ceilToInt(right), 0, mapWidth),
            std::clamp(ceilToInt(bottom) + kMaxLiftTiles, 0, mapHeight),
        };
    }

    struct TerrainRenderer::Impl {
        TerrainStyle style;
        GlProgram program;
        GlVertexArray emptyVao;
        GlTexture tiles;
        GlTexture heights;
        GlTexture appearance;

        GLint mapSizeLocation = -1;
        GLint firstTileLocation = -1;
        GLint rangeWidthLocation = -1;
        GLint originLocation = -1;
        GLint zoomLocation = -1;
        GLint viewportLocation = -1;

        struct HighlightLocations {
            GLint tile = -1;
            GLint vertex = -1;
            GLint part = -1;
            GLint origin = -1;
            GLint zoom = -1;
            GLint viewport = -1;
            GLint colour = -1;
        };
        GlProgram highlightProgram;
        HighlightLocations highlight;

        std::size_t layerCount = 0;
        std::int32_t width = 0; // map size of the uploaded terrain, 0 before setTerrain()
        std::int32_t height = 0;
        std::uint64_t mapSeed = 0;
        std::vector<std::uint16_t> appearances; // CPU copy, so dirty rectangles can be re-uploaded from it

        explicit Impl(TerrainStyle terrainStyle) : style(std::move(terrainStyle)) {}

        void uploadHeights(const sim::TerrainView& view, const sim::VertexRect& rect) const {
            const std::int32_t x0 = std::max(rect.x0, 0);
            const std::int32_t y0 = std::max(rect.y0, 0);
            const std::int32_t x1 = std::min(rect.x1, view.vertexWidth());
            const std::int32_t y1 = std::min(rect.y1, view.vertexHeight());
            if (x0 < x1 && y0 < y1) {
                uploadRect(heights.get(), GL_RED_INTEGER, GL_UNSIGNED_BYTE, view.heights.data(),
                           view.vertexWidth(), x0, y0, x1, y1);
            }
        }

        void refreshAppearance(const sim::TerrainView& view, const TileRect& rect) {
            const TileRect clipped{std::max(rect.x0, 0), std::max(rect.y0, 0), std::min(rect.x1, view.width),
                                   std::min(rect.y1, view.height)};
            if (clipped.empty()) {
                return;
            }
            computeAppearances(view, style, mapSeed, clipped, appearances);
            uploadRect(appearance.get(), GL_RED_INTEGER, GL_UNSIGNED_SHORT, appearances.data(), view.width,
                       clipped.x0, clipped.y0, clipped.x1, clipped.y1);
        }
    };

    TerrainRendererCreateResult TerrainRenderer::create(std::span<const data::RxxSprite> tileset,
                                                        TerrainStyle style) {
        TerrainRendererCreateResult result;
        if (tileset.empty()) {
            result.error = "the tileset has no sprites";
            return result;
        }
        GLint maxLayers = 0;
        glGetIntegerv(GL_MAX_ARRAY_TEXTURE_LAYERS, &maxLayers);
        const std::size_t layerCount =
            std::min({tileset.size(), static_cast<std::size_t>(std::max(maxLayers, 1)),
                      std::size_t{kAppearanceTileIdMask} + 1U});
        tileset = tileset.first(layerCount);

        auto impl = std::make_unique<Impl>(std::move(style));
        impl->layerCount = layerCount;
        impl->program =
            linkProgram("terrain", shaders::kTerrainVertex, shaders::kTerrainFragment, result.error);
        if (impl->program.get() == 0) {
            return result;
        }
        impl->highlightProgram =
            linkProgram("highlight", shaders::kHighlightVertex, shaders::kHighlightFragment, result.error);
        if (impl->highlightProgram.get() == 0) {
            return result;
        }
        const GLuint highlightProgram = impl->highlightProgram.get();
        impl->highlight = {glGetUniformLocation(highlightProgram, "uTile"),
                           glGetUniformLocation(highlightProgram, "uVertex"),
                           glGetUniformLocation(highlightProgram, "uPart"),
                           glGetUniformLocation(highlightProgram, "uOrigin"),
                           glGetUniformLocation(highlightProgram, "uZoom"),
                           glGetUniformLocation(highlightProgram, "uViewportSize"),
                           glGetUniformLocation(highlightProgram, "uColour")};
        const GLuint program = impl->program.get();
        impl->mapSizeLocation = glGetUniformLocation(program, "uMapSize");
        impl->firstTileLocation = glGetUniformLocation(program, "uFirstTile");
        impl->rangeWidthLocation = glGetUniformLocation(program, "uRangeWidth");
        impl->originLocation = glGetUniformLocation(program, "uOrigin");
        impl->zoomLocation = glGetUniformLocation(program, "uZoom");
        impl->viewportLocation = glGetUniformLocation(program, "uViewportSize");

        GLuint vao = 0;
        glCreateVertexArrays(1, &vao);
        impl->emptyVao.reset(vao);

        GLuint tiles = 0;
        glCreateTextures(GL_TEXTURE_2D_ARRAY, 1, &tiles);
        impl->tiles.reset(tiles);
        glTextureStorage3D(tiles, 1, GL_RGBA8, kTileTexels, kTileTexels,
                           static_cast<GLsizei>(tileset.size()));
        // Read with texelFetch; nearest also keeps any filtered access from blending tile pixels.
        glTextureParameteri(tiles, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTextureParameteri(tiles, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTextureParameteri(tiles, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTextureParameteri(tiles, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        // Storage starts undefined; layers without a usable sprite must still read as something defined.
        glClearTexImage(tiles, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        for (std::size_t layer = 0; layer < tileset.size(); ++layer) {
            const data::RxxSprite& sprite = tileset[layer];
            if (!sprite.present || sprite.width != kTileTexels || sprite.height != kTileTexels ||
                sprite.rgba.size() != kTileBytes) {
                continue;
            }
            glTextureSubImage3D(tiles, 0, 0, 0, static_cast<GLint>(layer), kTileTexels, kTileTexels, 1,
                                GL_RGBA, GL_UNSIGNED_BYTE, sprite.rgba.data());
        }

        result.renderer.emplace(TerrainRenderer(std::move(impl)));
        return result;
    }

    TerrainRenderer::TerrainRenderer(std::unique_ptr<Impl> impl) noexcept : m_impl(std::move(impl)) {
    }
    TerrainRenderer::TerrainRenderer(TerrainRenderer&& other) noexcept = default;
    TerrainRenderer& TerrainRenderer::operator=(TerrainRenderer&& other) noexcept = default;
    TerrainRenderer::~TerrainRenderer() = default;

    std::size_t TerrainRenderer::tileLayerCount() const noexcept {
        return m_impl->layerCount;
    }

    void TerrainRenderer::setTerrain(const sim::TerrainView& view, std::uint64_t mapSeed) {
        Impl& impl = *m_impl;
        impl.width = view.width;
        impl.height = view.height;
        impl.mapSeed = mapSeed;
        impl.heights = createDataTexture(GL_R8UI, view.vertexWidth(), view.vertexHeight());
        impl.appearance = createDataTexture(GL_R16UI, view.width, view.height);
        impl.appearances.assign(static_cast<std::size_t>(view.width) * static_cast<std::size_t>(view.height),
                                0);
        impl.uploadHeights(view, {0, 0, view.vertexWidth(), view.vertexHeight()});
        impl.refreshAppearance(view, {0, 0, view.width, view.height});
    }

    void TerrainRenderer::update(const sim::TerrainView& view, const sim::TerrainDirty& dirty) {
        Impl& impl = *m_impl;
        if (view.width != impl.width || view.height != impl.height) {
            setTerrain(view, impl.mapSeed);
            return;
        }
        if (dirty.empty()) {
            return;
        }
        // Light is derived in the shader from the height texture, so only the changed heights are uploaded;
        // the neighbours' light follows automatically.
        if (hasAny(dirty.mask, sim::TerrainDirtyMask::Height)) {
            impl.uploadHeights(view, dirty.rect);
        }
        // A vertex is a corner of the 4 tiles around it: tiles [x0 - 1, x1) x [y0 - 1, y1).
        if (hasAny(dirty.mask, sim::TerrainDirtyMask::Kind)) {
            impl.refreshAppearance(view,
                                   {dirty.rect.x0 - 1, dirty.rect.y0 - 1, dirty.rect.x1, dirty.rect.y1});
        }
    }

    void TerrainRenderer::draw(const TerrainCamera& camera, Viewport viewport) const {
        const Impl& impl = *m_impl;
        if (impl.width == 0 || impl.height == 0) {
            return;
        }
        const TileRect range = visibleTiles(camera, viewport, impl.width, impl.height);
        if (range.empty()) {
            return;
        }
        const ScreenPoint origin = terrainOrigin(camera, viewport);
        const GLuint program = impl.program.get();
        glProgramUniform2i(program, impl.mapSizeLocation, impl.width, impl.height);
        glProgramUniform2i(program, impl.firstTileLocation, range.x0, range.y0);
        glProgramUniform1i(program, impl.rangeWidthLocation, range.x1 - range.x0);
        glProgramUniform2f(program, impl.originLocation, origin.x, origin.y);
        glProgramUniform1f(program, impl.zoomLocation, static_cast<float>(camera.zoom));
        glProgramUniform2f(program, impl.viewportLocation, static_cast<float>(viewport.width),
                           static_cast<float>(viewport.height));

        glDisable(GL_BLEND);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glUseProgram(program);
        glBindVertexArray(impl.emptyVao.get());
        glBindTextureUnit(kHeightsUnit, impl.heights.get());
        glBindTextureUnit(kAppearanceUnit, impl.appearance.get());
        glBindTextureUnit(kTilesUnit, impl.tiles.get());
        const GLsizei tileCount = (range.x1 - range.x0) * (range.y1 - range.y0);
        glDrawArrays(GL_TRIANGLES, 0, 6 * tileCount);
        glBindVertexArray(0);
        glUseProgram(0);
    }

    void TerrainRenderer::drawHighlight(const TerrainCamera& camera, Viewport viewport,
                                        const TerrainPick& pick) const {
        const Impl& impl = *m_impl;
        const bool tileOnMap =
            pick.tileX >= 0 && pick.tileX < impl.width && pick.tileY >= 0 && pick.tileY < impl.height;
        const bool vertexOnMap = pick.vertexX >= 0 && pick.vertexX <= impl.width && pick.vertexY >= 0 &&
                                 pick.vertexY <= impl.height;
        if (!tileOnMap || !vertexOnMap || viewport.width <= 0 || viewport.height <= 0) {
            return;
        }
        const ScreenPoint origin = terrainOrigin(camera, viewport);
        const GLuint program = impl.highlightProgram.get();
        const Impl::HighlightLocations& at = impl.highlight;
        glProgramUniform2i(program, at.tile, pick.tileX, pick.tileY);
        glProgramUniform2i(program, at.vertex, pick.vertexX, pick.vertexY);
        glProgramUniform2f(program, at.origin, origin.x, origin.y);
        glProgramUniform1f(program, at.zoom, static_cast<float>(camera.zoom));
        glProgramUniform2f(program, at.viewport, static_cast<float>(viewport.width),
                           static_cast<float>(viewport.height));

        glUseProgram(program);
        glBindVertexArray(impl.emptyVao.get());
        glBindTextureUnit(kHeightsUnit, impl.heights.get());
        glProgramUniform1i(program, at.part, 0);
        glProgramUniform4f(program, at.colour, 1.0F, 0.95F, 0.6F, 1.0F);
        glDrawArrays(GL_LINE_LOOP, 0, 4);
        glProgramUniform1i(program, at.part, 1);
        glProgramUniform4f(program, at.colour, 1.0F, 0.25F, 0.0F, 1.0F);
        glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
        glBindVertexArray(0);
        glUseProgram(0);
    }

}
