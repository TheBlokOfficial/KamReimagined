#include "fog_shading.hpp"
#include "gl_handles.hpp"
#include "gl_program.hpp"
#include "terrain_shaders.hpp"

#include <kr/platform/gl.hpp>
#include <kr/render/terrain_picking.hpp>
#include <kr/render/terrain_renderer.hpp>
#include <kr/render/terrain_shading.hpp>
#include <kr/render/tile_outline.hpp>
#include <kr/render/tile_overlays.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <optional>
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

        // TileAtlas::tileInfo is stored in rows of this many words; any width works, this keeps the texture
        // within every GL_MAX_TEXTURE_SIZE.
        constexpr std::uint32_t kTileInfoRowWords = 1024;

        // A tile's overlay as one R16UI texel: 0 = none, else the drawn bit, the rotation and the texture
        // layer of its picture. The terrain shaders decode it.
        constexpr std::uint16_t kOverlayDrawnBit = 0x8000;
        constexpr unsigned kOverlayRotationShift = 13;
        constexpr std::uint32_t kOverlayLayerMask = (1U << kOverlayRotationShift) - 1;

        // Prepended to every shader source (terrain_shaders.hpp): the constants shared with C++.
        std::string shaderPreamble() {
            return "#version 460 core\nconst float kTileTexels = " + std::to_string(kTileTexels) +
                   ".0;\nconst float kTexelsPerHeight = " + std::to_string(kLiftTexelsPerHeightNum) +
                   ".0 / " + std::to_string(kLiftTexelsPerHeightDen) +
                   ".0;\nconst uint kTileInfoRowWords = " + std::to_string(kTileInfoRowWords) +
                   "u;\nconst uint kFirstGradientImage = " + std::to_string(kFirstGradientMaskImage) +
                   "u;\nconst uint kTileInfoOffsetShift = " + std::to_string(kTileInfoOffsetShift) +
                   "u;\nconst uint kOverlayLayerMask = " + std::to_string(kOverlayLayerMask) +
                   "u;\nconst uint kOverlayRotationShift = " + std::to_string(kOverlayRotationShift) +
                   "u;\n" + lightConstantsGlsl();
        }

        // The texel of every overlayEntries() picture; all 0 (nothing drawn) without overlay rules or for a
        // layer the texel cannot hold.
        std::array<std::uint16_t, kOverlayEntryCount> overlayTexels(const TileAtlas& atlas,
                                                                    const data::TileOverlayRules* rules) {
            std::array<std::uint16_t, kOverlayEntryCount> texels{};
            if (!atlas.overlaysPresent || rules == nullptr) {
                return texels;
            }
            const auto entries = overlayEntries(*rules);
            for (std::size_t entry = 0; entry < entries.size(); ++entry) {
                const std::uint32_t layer = atlas.overlayLayers[entry];
                if (layer <= kOverlayLayerMask) {
                    texels[entry] = static_cast<std::uint16_t>(
                        kOverlayDrawnBit | ((entries[entry].rotation & 3U) << kOverlayRotationShift) | layer);
                }
            }
            return texels;
        }

        enum TextureUnit : GLuint {
            kHeightsUnit = 0,
            kAppearanceUnit = 1,
            kTilesUnit = 2,
            kTileInfoUnit = 3,
            kOverlaysUnit = 4,
            kFogUnit = 5
        };

        // `filter` GL_LINEAR only for normalized formats.
        GlTexture createDataTexture(GLenum internalFormat, GLsizei width, GLsizei height,
                                    GLenum filter = GL_NEAREST) {
            GLuint name = 0;
            glCreateTextures(GL_TEXTURE_2D, 1, &name);
            GlTexture texture(name);
            glTextureStorage2D(name, 1, internalFormat, width, height);
            // Integer textures are incomplete with linear filtering, even when only read with texelFetch.
            glTextureParameteri(name, GL_TEXTURE_MIN_FILTER, static_cast<GLint>(filter));
            glTextureParameteri(name, GL_TEXTURE_MAG_FILTER, static_cast<GLint>(filter));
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
        const float pixelsPerTile = camera.pixelsPerTile;
        return {std::round(static_cast<float>(viewport.width) * 0.5F - camera.centreX * pixelsPerTile),
                std::round(static_cast<float>(viewport.height) * 0.5F - camera.centreY * pixelsPerTile)};
    }

    TileRect visibleTiles(const TerrainCamera& camera, Viewport viewport, std::int32_t mapWidth,
                          std::int32_t mapHeight) noexcept {
        if (!(camera.pixelsPerTile > 0.0F) || viewport.width <= 0 || viewport.height <= 0) {
            return {};
        }
        const ScreenPoint origin = terrainOrigin(camera, viewport);
        const float pixelsPerTile = camera.pixelsPerTile;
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
        GlVertexArray outlineVao; // one vec3 attribute: the outline mesh
        GlBuffer outlineVertices;
        GlTexture tiles;
        GlTexture heights;
        GlTexture appearance;
        GlTexture tileInfo;
        GlTexture overlays;
        GlTexture fog;

        GLint mapSizeLocation = -1;
        GLint firstTileLocation = -1;
        GLint rangeWidthLocation = -1;
        GLint originLocation = -1;
        GLint texelScaleLocation = -1;
        GLint viewportLocation = -1;
        GLint tickLocation = -1;

        struct HighlightLocations {
            GLint tile = -1;
            GLint vertex = -1;
            GLint part = -1;
            GLint origin = -1;
            GLint texelScale = -1;
            GLint viewport = -1;
            GLint colour = -1;
            GLint lineWidth = -1;
            GLint line = -1;
        };
        GlProgram highlightProgram;
        HighlightLocations highlight;

        std::size_t layerCount = 0;
        std::int32_t width = 0; // map size of the uploaded terrain, 0 before setTerrain()
        std::int32_t height = 0;
        std::vector<std::uint8_t> vertexHeights; // CPU copy of the heights texture, for the outline mesh
        std::uint64_t mapSeed = 0;
        data::SavedTerrainLook saved;
        std::vector<FieldGround> fieldGrounds;     // by ascending tile, applied over the tiles' looks
        std::optional<std::uint16_t> wineSoilTile; // applied under the field grounds
        std::vector<data::TileLook> looks;         // effective look of every tile
        std::vector<PackedTileLook> packed;       // looks as uploaded, so dirty rectangles can be re-uploaded
        TileRect previewRect{};                   // tiles whose appearance texels hold a preview
        std::vector<data::TileLook> previewLooks; // looks of the preview's tiles, the rest unused
        std::vector<PackedTileLook> previewPacked;                     // likewise, as uploaded
        std::array<std::uint16_t, kOverlayEntryCount> overlayTexels{}; // overlayTexels()
        std::vector<std::uint16_t> overlayPacked;                      // per tile, as uploaded

        explicit Impl(TerrainStyle terrainStyle) : style(std::move(terrainStyle)) {}

        void setUniforms(const TileAtlas& atlas) const {
            const GLuint name = program.get();
            glProgramUniform1ui(name, glGetUniformLocation(name, "uBaseTileCount"), atlas.baseTileCount);
            glProgramUniform1i(name, glGetUniformLocation(name, "uMasksPresent"), atlas.masksPresent ? 1 : 0);
            std::array<GLuint, kLookKindMask + 1> kindTiles{};
            for (std::size_t kind = 0; kind < kindTiles.size(); ++kind) {
                kindTiles[kind] = style.baseTile(static_cast<std::uint8_t>(kind));
            }
            glProgramUniform1uiv(name, glGetUniformLocation(name, "uKindTile"),
                                 static_cast<GLsizei>(kindTiles.size()), kindTiles.data());
            glProgramUniform1uiv(name, glGetUniformLocation(name, "uMaskLayer"),
                                 static_cast<GLsizei>(atlas.maskLayers.size()), atlas.maskLayers.data());
        }

        void uploadTiles(std::span<const data::RxxSprite> tileset, const TileAtlas& atlas) {
            GLuint name = 0;
            glCreateTextures(GL_TEXTURE_2D_ARRAY, 1, &name);
            tiles.reset(name);
            glTextureStorage3D(name, 1, GL_RGBA8, kTileTexels, kTileTexels,
                               static_cast<GLsizei>(atlas.layerTiles.size()));
            // Read with texelFetch; nearest also keeps any filtered access from blending tile pixels.
            glTextureParameteri(name, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTextureParameteri(name, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTextureParameteri(name, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTextureParameteri(name, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            // Storage starts undefined; layers without a usable sprite must still read as something defined.
            glClearTexImage(name, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
            for (std::size_t layer = 0; layer < atlas.layerTiles.size(); ++layer) {
                const std::size_t tileId = atlas.layerTiles[layer];
                if (tileId >= tileset.size()) {
                    continue;
                }
                const data::RxxSprite& sprite = tileset[tileId];
                if (!sprite.present || sprite.width != kTileTexels || sprite.height != kTileTexels ||
                    sprite.rgba.size() != kTileBytes) {
                    continue;
                }
                glTextureSubImage3D(name, 0, 0, 0, static_cast<GLint>(layer), kTileTexels, kTileTexels, 1,
                                    GL_RGBA, GL_UNSIGNED_BYTE, sprite.rgba.data());
            }
        }

        void uploadTileInfo(const TileAtlas& atlas) {
            const auto rows = static_cast<std::uint32_t>((atlas.tileInfo.size() + kTileInfoRowWords - 1) /
                                                         kTileInfoRowWords);
            std::vector<std::uint32_t> words(atlas.tileInfo);
            words.resize(std::size_t{rows} * kTileInfoRowWords, 0);
            tileInfo = createDataTexture(GL_R32UI, kTileInfoRowWords, static_cast<GLsizei>(rows));
            glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
            glTextureSubImage2D(tileInfo.get(), 0, 0, 0, kTileInfoRowWords, static_cast<GLsizei>(rows),
                                GL_RED_INTEGER, GL_UNSIGNED_INT, words.data());
        }

        void uploadHeights(const sim::TerrainView& view, const sim::VertexRect& rect) {
            const std::int32_t x0 = std::max(rect.x0, 0);
            const std::int32_t y0 = std::max(rect.y0, 0);
            const std::int32_t x1 = std::min(rect.x1, view.vertexWidth());
            const std::int32_t y1 = std::min(rect.y1, view.vertexHeight());
            if (x0 < x1 && y0 < y1) {
                const auto stride = static_cast<std::size_t>(view.vertexWidth());
                for (std::int32_t y = y0; y < y1; ++y) {
                    const auto row = static_cast<std::size_t>(y) * stride;
                    std::copy(view.heights.begin() +
                                  static_cast<std::ptrdiff_t>(row + static_cast<std::size_t>(x0)),
                              view.heights.begin() +
                                  static_cast<std::ptrdiff_t>(row + static_cast<std::size_t>(x1)),
                              vertexHeights.begin() +
                                  static_cast<std::ptrdiff_t>(row + static_cast<std::size_t>(x0)));
                }
                uploadRect(heights.get(), GL_RED_INTEGER, GL_UNSIGNED_BYTE, view.heights.data(),
                           view.vertexWidth(), x0, y0, x1, y1);
            }
        }

        // Computes the looks of the tiles in `rect`, which lies on the map, into `into` and uploads them.
        // `into` and `packedInto` hold one entry per tile of the map.
        void computeAndUpload(const sim::TerrainView& view, const TileRect& rect,
                              std::vector<data::TileLook>& into, std::vector<PackedTileLook>& packedInto) {
            computeTileLooks(view, style, saved, mapSeed, rect, into);
            if (wineSoilTile) {
                applyWineSoil(view, *wineSoilTile, rect, into);
            }
            applyFieldGrounds(view, fieldGrounds, rect, into);
            for (std::int32_t y = rect.y0; y < rect.y1; ++y) {
                for (std::int32_t x = rect.x0; x < rect.x1; ++x) {
                    const std::size_t index =
                        static_cast<std::size_t>(y) * static_cast<std::size_t>(view.width) +
                        static_cast<std::size_t>(x);
                    packedInto[index] = packTileLook(into[index]);
                }
            }
            uploadAppearance(packedInto, rect);
        }

        void uploadAppearance(const std::vector<PackedTileLook>& from, const TileRect& rect) const {
            uploadRect(appearance.get(), GL_RGBA_INTEGER, GL_UNSIGNED_SHORT, from.data(), width, rect.x0,
                       rect.y0, rect.x1, rect.y1);
        }

        void refreshAppearance(const sim::TerrainView& view, const TileRect& rect) {
            const TileRect clipped{std::max(rect.x0, 0), std::max(rect.y0, 0), std::min(rect.x1, view.width),
                                   std::min(rect.y1, view.height)};
            if (clipped.empty()) {
                return;
            }
            computeAndUpload(view, clipped, looks, packed);
            // A road's picture depends on its 4 neighbours, so the ring around the rectangle changes with it.
            refreshOverlays(view, {clipped.x0 - 1, clipped.y0 - 1, clipped.x1 + 1, clipped.y1 + 1});
        }

        void refreshOverlays(const sim::TerrainView& view, const TileRect& rect) {
            const TileRect clipped{std::max(rect.x0, 0), std::max(rect.y0, 0), std::min(rect.x1, view.width),
                                   std::min(rect.y1, view.height)};
            if (clipped.empty() || view.overlays.size() != overlayPacked.size()) {
                return;
            }
            for (std::int32_t y = clipped.y0; y < clipped.y1; ++y) {
                for (std::int32_t x = clipped.x0; x < clipped.x1; ++x) {
                    const std::optional<std::size_t> entry = overlayEntryAt(view, x, y);
                    overlayPacked[view.tileIndex(x, y)] = entry ? overlayTexels[*entry] : std::uint16_t{0};
                }
            }
            uploadRect(overlays.get(), GL_RED_INTEGER, GL_UNSIGNED_SHORT, overlayPacked.data(), view.width,
                       clipped.x0, clipped.y0, clipped.x1, clipped.y1);
        }
    };

    TerrainRendererCreateResult TerrainRenderer::create(std::span<const data::RxxSprite> tileset,
                                                        TerrainStyle style, const TerrainTileInputs& inputs) {
        TerrainRendererCreateResult result;
        if (tileset.empty()) {
            result.error = "the tileset has no sprites";
            return result;
        }
        if (!inputs.maskTiles.empty() && inputs.maskTiles.size() != data::kMaskImageCount) {
            result.error = "expected " + std::to_string(data::kMaskImageCount) + " mask image tiles, got " +
                           std::to_string(inputs.maskTiles.size());
            return result;
        }
        const TileAtlas atlas = buildTileAtlas(tileset.size(), style, inputs);
        GLint maxLayers = 0;
        glGetIntegerv(GL_MAX_ARRAY_TEXTURE_LAYERS, &maxLayers);
        if (atlas.layerTiles.size() > static_cast<std::size_t>(std::max(maxLayers, 0))) {
            result.error = "the terrain needs " + std::to_string(atlas.layerTiles.size()) +
                           " tileset sprites, the GPU holds at most " + std::to_string(maxLayers);
            return result;
        }

        auto impl = std::make_unique<Impl>(std::move(style));
        impl->layerCount = atlas.layerTiles.size();
        impl->overlayTexels = overlayTexels(atlas, inputs.overlays);
        const std::string preamble = shaderPreamble();
        const std::string fogShading = fogShadingGlsl();
        impl->program =
            linkProgram("terrain", {preamble.c_str(), shaders::kTileInfo, shaders::kTerrainVertex},
                        {preamble.c_str(), shaders::kTileInfo, fogShading.c_str(), shaders::kTerrainFragment},
                        result.error);
        if (impl->program.get() == 0) {
            return result;
        }
        impl->highlightProgram = linkProgram("highlight", {preamble.c_str(), shaders::kHighlightVertex},
                                             {preamble.c_str(), shaders::kHighlightFragment}, result.error);
        if (impl->highlightProgram.get() == 0) {
            return result;
        }
        const GLuint highlightProgram = impl->highlightProgram.get();
        impl->highlight = {glGetUniformLocation(highlightProgram, "uTile"),
                           glGetUniformLocation(highlightProgram, "uVertex"),
                           glGetUniformLocation(highlightProgram, "uPart"),
                           glGetUniformLocation(highlightProgram, "uOrigin"),
                           glGetUniformLocation(highlightProgram, "uTexelScale"),
                           glGetUniformLocation(highlightProgram, "uViewportSize"),
                           glGetUniformLocation(highlightProgram, "uColour"),
                           glGetUniformLocation(highlightProgram, "uLineWidth"),
                           glGetUniformLocation(highlightProgram, "uLine")};
        const GLuint program = impl->program.get();
        impl->mapSizeLocation = glGetUniformLocation(program, "uMapSize");
        impl->firstTileLocation = glGetUniformLocation(program, "uFirstTile");
        impl->rangeWidthLocation = glGetUniformLocation(program, "uRangeWidth");
        impl->originLocation = glGetUniformLocation(program, "uOrigin");
        impl->texelScaleLocation = glGetUniformLocation(program, "uTexelScale");
        impl->viewportLocation = glGetUniformLocation(program, "uViewportSize");
        impl->tickLocation = glGetUniformLocation(program, "uTick");
        impl->setUniforms(atlas);

        GLuint vao = 0;
        glCreateVertexArrays(1, &vao);
        impl->emptyVao.reset(vao);
        GLuint outlineName = 0;
        glCreateBuffers(1, &outlineName);
        impl->outlineVertices.reset(outlineName);
        glCreateVertexArrays(1, &outlineName);
        impl->outlineVao.reset(outlineName);
        glVertexArrayVertexBuffer(outlineName, 0, impl->outlineVertices.get(), 0, sizeof(OutlineVertex));
        glEnableVertexArrayAttrib(outlineName, 0);
        glVertexArrayAttribFormat(outlineName, 0, 3, GL_FLOAT, GL_FALSE, 0);
        glVertexArrayAttribBinding(outlineName, 0, 0);
        impl->uploadTiles(tileset, atlas);
        impl->uploadTileInfo(atlas);

        result.renderer.emplace(TerrainRenderer(std::move(impl)));
        return result;
    }

    TerrainRenderer::TerrainRenderer(std::unique_ptr<Impl> impl) noexcept : m_impl(std::move(impl)) {
    }
    TerrainRenderer::TerrainRenderer(TerrainRenderer&& other) noexcept = default;
    TerrainRenderer& TerrainRenderer::operator=(TerrainRenderer&& other) noexcept = default;
    TerrainRenderer::~TerrainRenderer() = default;

    std::span<const data::TileLook> TerrainRenderer::looks() const noexcept {
        return m_impl->looks;
    }

    std::size_t TerrainRenderer::tileLayerCount() const noexcept {
        return m_impl->layerCount;
    }

    std::uint32_t TerrainRenderer::heightsTexture() const noexcept {
        return m_impl->heights.get();
    }

    std::uint32_t TerrainRenderer::fogTexture() const noexcept {
        return m_impl->fog.get();
    }

    void TerrainRenderer::setFog(std::int32_t vertexWidth, std::int32_t vertexHeight,
                                 std::span<const std::uint8_t> rg) {
        const Impl& impl = *m_impl;
        if (impl.width == 0 || vertexWidth != impl.width + 1 || vertexHeight != impl.height + 1 ||
            rg.size() != static_cast<std::size_t>(vertexWidth) * static_cast<std::size_t>(vertexHeight) * 2) {
            return;
        }
        uploadRect(impl.fog.get(), GL_RG, GL_UNSIGNED_BYTE, rg.data(), vertexWidth, 0, 0, vertexWidth,
                   vertexHeight);
    }

    void TerrainRenderer::setTerrain(const sim::TerrainView& view, std::uint64_t mapSeed,
                                     data::SavedTerrainLook saved) {
        Impl& impl = *m_impl;
        impl.width = view.width;
        impl.height = view.height;
        impl.mapSeed = mapSeed;
        impl.saved = terrainLookFits(saved, view) ? std::move(saved) : data::SavedTerrainLook{};
        impl.heights = createDataTexture(GL_R8UI, view.vertexWidth(), view.vertexHeight());
        impl.vertexHeights.assign(
            static_cast<std::size_t>(view.vertexWidth()) * static_cast<std::size_t>(view.vertexHeight()), 0);
        impl.appearance = createDataTexture(GL_RGBA16UI, view.width, view.height);
        impl.overlays = createDataTexture(GL_R16UI, view.width, view.height);
        // Storage starts undefined, and refreshOverlays() may upload nothing: every tile must read as none.
        glClearTexImage(impl.overlays.get(), 0, GL_RED_INTEGER, GL_UNSIGNED_SHORT, nullptr);
        // No fog until setFog(): everything visible.
        impl.fog = createDataTexture(GL_RG8, view.vertexWidth(), view.vertexHeight(), GL_LINEAR);
        constexpr std::array<std::uint8_t, 2> kVisible{255, 255};
        glClearTexImage(impl.fog.get(), 0, GL_RG, GL_UNSIGNED_BYTE, kVisible.data());
        const std::size_t tileCount =
            static_cast<std::size_t>(view.width) * static_cast<std::size_t>(view.height);
        impl.looks.assign(tileCount, data::TileLook{});
        impl.packed.assign(tileCount, PackedTileLook{});
        impl.overlayPacked.assign(tileCount, 0);
        impl.previewRect = {}; // the new textures hold none
        impl.uploadHeights(view, {0, 0, view.vertexWidth(), view.vertexHeight()});
        impl.refreshAppearance(view, {0, 0, view.width, view.height});
    }

    void TerrainRenderer::setSavedLook(std::int32_t x, std::int32_t y, const data::TileLook& look) {
        Impl& impl = *m_impl;
        if (impl.saved.empty() || x < 0 || y < 0 || x >= impl.width || y >= impl.height) {
            return;
        }
        impl.saved.looks[static_cast<std::size_t>(y) * static_cast<std::size_t>(impl.width) +
                         static_cast<std::size_t>(x)] = look;
    }

    void TerrainRenderer::setFieldGrounds(std::vector<FieldGround> grounds) {
        m_impl->fieldGrounds = std::move(grounds);
    }

    void TerrainRenderer::setWineSoilTile(std::optional<std::uint16_t> tile) {
        m_impl->wineSoilTile = tile;
    }

    void TerrainRenderer::update(const sim::TerrainView& view, const sim::TerrainDirty& dirty) {
        Impl& impl = *m_impl;
        if (view.width != impl.width || view.height != impl.height) {
            setTerrain(view, impl.mapSeed); // a saved look of the old size no longer fits
            return;
        }
        if (dirty.empty()) {
            return;
        }
        clearPreview();
        // Light is derived in the shader from the height texture, so only the changed heights are uploaded;
        // the neighbours' light follows automatically.
        if (hasAny(dirty.mask, sim::TerrainDirtyMask::Height)) {
            impl.uploadHeights(view, dirty.rect);
        }
        // A vertex is a corner of the 4 tiles around it: tiles [x0 - 1, x1) x [y0 - 1, y1).
        // A field's ground replaces its tile's whole look, so a field change needs the tile's look again;
        // so does an overlay change, which may lay or lift the wine soil.
        if (hasAny(dirty.mask, sim::TerrainDirtyMask::Kind | sim::TerrainDirtyMask::Field |
                                   sim::TerrainDirtyMask::Deposit) ||
            (impl.wineSoilTile && hasAny(dirty.mask, sim::TerrainDirtyMask::Overlay))) {
            impl.refreshAppearance(view,
                                   {dirty.rect.x0 - 1, dirty.rect.y0 - 1, dirty.rect.x1, dirty.rect.y1});
        } else if (hasAny(dirty.mask, sim::TerrainDirtyMask::Overlay)) {
            // The appearance refresh above covers the overlays too; a road's picture depends on its 4
            // neighbours, so the ring around the tiles changes with them.
            impl.refreshOverlays(
                view, {dirty.rect.x0 - 2, dirty.rect.y0 - 2, dirty.rect.x1 + 1, dirty.rect.y1 + 1});
        }
    }

    void TerrainRenderer::setPreview(const sim::TerrainView& view, const sim::TerrainDirty& dirty) {
        clearPreview();
        Impl& impl = *m_impl;
        if (view.width != impl.width || view.height != impl.height || dirty.empty()) {
            return;
        }
        // A vertex is a corner of the 4 tiles around it.
        const TileRect rect{std::max(dirty.rect.x0 - 1, 0), std::max(dirty.rect.y0 - 1, 0),
                            std::min(dirty.rect.x1, impl.width), std::min(dirty.rect.y1, impl.height)};
        if (rect.empty()) {
            return;
        }
        impl.previewLooks.resize(impl.looks.size());
        impl.previewPacked.resize(impl.packed.size());
        impl.computeAndUpload(view, rect, impl.previewLooks, impl.previewPacked);
        impl.previewRect = rect;
    }

    void TerrainRenderer::clearPreview() {
        Impl& impl = *m_impl;
        if (!impl.previewRect.empty()) {
            impl.uploadAppearance(impl.packed, impl.previewRect);
            impl.previewRect = {};
        }
    }

    void TerrainRenderer::draw(const TerrainCamera& camera, Viewport viewport, std::uint32_t tick) const {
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
        glProgramUniform1f(program, impl.texelScaleLocation, camera.texelScale());
        glProgramUniform2f(program, impl.viewportLocation, static_cast<float>(viewport.width),
                           static_cast<float>(viewport.height));
        glProgramUniform1ui(program, impl.tickLocation, tick);

        glDisable(GL_BLEND);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glUseProgram(program);
        glBindVertexArray(impl.emptyVao.get());
        glBindTextureUnit(kHeightsUnit, impl.heights.get());
        glBindTextureUnit(kAppearanceUnit, impl.appearance.get());
        glBindTextureUnit(kTilesUnit, impl.tiles.get());
        glBindTextureUnit(kTileInfoUnit, impl.tileInfo.get());
        glBindTextureUnit(kOverlaysUnit, impl.overlays.get());
        glBindTextureUnit(kFogUnit, impl.fog.get());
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
        if (!tileOnMap || !vertexOnMap || !(camera.pixelsPerTile > 0.0F) || viewport.width <= 0 ||
            viewport.height <= 0) {
            return;
        }
        const ScreenPoint origin = terrainOrigin(camera, viewport);
        const GLuint program = impl.highlightProgram.get();
        const Impl::HighlightLocations& at = impl.highlight;
        glProgramUniform2i(program, at.tile, pick.tileX, pick.tileY);
        glProgramUniform2i(program, at.vertex, pick.vertexX, pick.vertexY);
        glProgramUniform2f(program, at.origin, origin.x, origin.y);
        glProgramUniform1f(program, at.texelScale, camera.texelScale());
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

    void TerrainRenderer::drawTileOutlines(const TerrainCamera& camera, Viewport viewport,
                                           std::span<const sim::TilePos> tiles,
                                           const std::array<float, 4>& colour) const {
        const Impl& impl = *m_impl;
        if (tiles.empty() || !(camera.pixelsPerTile > 0.0F) || viewport.width <= 0 || viewport.height <= 0) {
            return;
        }
        std::vector<sim::TilePos> onMap;
        onMap.reserve(tiles.size());
        for (const sim::TilePos tile : tiles) {
            if (tile.x >= 0 && tile.x < impl.width && tile.y >= 0 && tile.y < impl.height) {
                onMap.push_back(tile);
            }
        }
        if (onMap.empty()) {
            return;
        }
        const ScreenPoint origin = terrainOrigin(camera, viewport);
        const float scale = camera.texelScale();
        // Projected like kHighlightVertex's cornerScreen: a vertex of height H sits H * kTexelsPerHeight
        // texels higher.
        const auto corner = [&](std::int32_t vertexX, std::int32_t vertexY) {
            const auto height =
                static_cast<float>(impl.vertexHeights[static_cast<std::size_t>(vertexY) *
                                                          static_cast<std::size_t>(impl.width + 1) +
                                                      static_cast<std::size_t>(vertexX)]);
            const float lift = height * static_cast<float>(kLiftTexelsPerHeightNum) /
                               static_cast<float>(kLiftTexelsPerHeightDen);
            return OutlinePoint{origin.x + static_cast<float>(vertexX * kTileTexels) * scale,
                                origin.y + (static_cast<float>(vertexY * kTileTexels) - lift) * scale};
        };
        // KaM Remake draws these frames with glLineWidth(Zoom * 2); its Zoom is screen pixels per tile texel.
        const float lineWidth = 2.0F * scale;
        const std::vector<OutlineVertex> mesh = buildTileOutline(onMap, corner, lineWidth * 0.5F, true);
        if (mesh.empty()) {
            return;
        }
        // Orphaned every call: the shape changes with the cursor.
        glNamedBufferData(impl.outlineVertices.get(),
                          static_cast<GLsizeiptr>(mesh.size() * sizeof(OutlineVertex)), mesh.data(),
                          GL_STREAM_DRAW);

        const GLuint program = impl.highlightProgram.get();
        const Impl::HighlightLocations& at = impl.highlight;
        glProgramUniform2f(program, at.viewport, static_cast<float>(viewport.width),
                           static_cast<float>(viewport.height));
        glProgramUniform1i(program, at.part, 2);
        glProgramUniform4f(program, at.colour, colour[0], colour[1], colour[2], colour[3]);
        glProgramUniform1f(program, at.lineWidth, lineWidth);

        glUseProgram(program);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glBindVertexArray(impl.outlineVao.get());
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(mesh.size()));
        glDisable(GL_BLEND);
        glBindVertexArray(0);
        glUseProgram(0);
    }

    void TerrainRenderer::drawDashedLine(const TerrainCamera& camera, Viewport viewport,
                                         std::array<float, 2> from, std::array<float, 2> to,
                                         const std::array<float, 4>& colour) const {
        const Impl& impl = *m_impl;
        if (!(camera.pixelsPerTile > 0.0F) || viewport.width <= 0 || viewport.height <= 0) {
            return;
        }
        const ScreenPoint origin = terrainOrigin(camera, viewport);
        const GLuint program = impl.highlightProgram.get();
        const Impl::HighlightLocations& at = impl.highlight;
        glProgramUniform2f(program, at.origin, origin.x, origin.y);
        glProgramUniform1f(program, at.texelScale, camera.texelScale());
        glProgramUniform2f(program, at.viewport, static_cast<float>(viewport.width),
                           static_cast<float>(viewport.height));
        glProgramUniform1i(program, at.part, 3);
        glProgramUniform4f(program, at.line, from[0], from[1], to[0], to[1]);
        glProgramUniform4f(program, at.colour, colour[0], colour[1], colour[2], colour[3]);

        glUseProgram(program);
        glBindVertexArray(impl.emptyVao.get());
        glDrawArrays(GL_LINES, 0, 2);
        glBindVertexArray(0);
        glUseProgram(0);
    }

}
