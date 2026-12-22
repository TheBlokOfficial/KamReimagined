#include "gl_handles.hpp"
#include "gl_program.hpp"
#include "sprite_atlas_gl.hpp"

#include <kr/platform/gl.hpp>
#include <kr/render/sprite_renderer.hpp>
#include <kr/render/ui_renderer.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace kr::render {

    namespace {

        constexpr const char* kVersion = "#version 460 core\n";

        // One triangle over the whole framebuffer that shows the offscreen UI texture, upscaled.
        constexpr const char* kCompositeVertex = R"glsl(
void main() {
    vec2 corner = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    gl_Position = vec4(corner * 2.0 - 1.0, 0.0, 1.0);
}
)glsl";

        // Sharp bilinear: every texel is `uScale` framebuffer pixels wide (>= 1), and the linear filter is
        // used only in a zone of one framebuffer pixel around each texel border; elsewhere the sample sits
        // on the texel centre. The texture is anchored at the framebuffer's top left (`uTop` is its height).
        constexpr const char* kCompositeFragment = R"glsl(
layout(binding = 0) uniform sampler2D uImage;
uniform float uScale;
uniform float uTop;
out vec4 oColour;
void main() {
    vec2 size = vec2(textureSize(uImage, 0));
    vec2 p = vec2(gl_FragCoord.x, uTop - gl_FragCoord.y) / uScale;
    if (p.x >= size.x || p.y >= size.y) {
        discard;
    }
    vec2 base = floor(p);
    vec2 f = p - base;
    vec2 toPrevious = clamp(f * uScale - 0.5, -0.5, 0.0);
    vec2 toNext = clamp((f - 1.0) * uScale + 0.5, 0.0, 0.5);
    vec2 uv = (base + 0.5 + toPrevious + toNext) / size;
    // The texture was drawn with the UI pass's own projection, so its row 0 holds the interface's bottom
    // while `p` counts rows from the top.
    oColour = texture(uImage, vec2(uv.x, 1.0 - uv.y));
}
)glsl";

        // Positions are screen pixels (y down), `aUv` atlas or page texels; the pieces of one quad share
        // everything but the position and uv, so they are flat.
        constexpr const char* kUiVertex = R"glsl(
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aUv;
layout(location = 2) in vec4 aColour;
layout(location = 3) in vec4 aTeam;  // rgb: team colour, a: 1 paints the team mask
layout(location = 4) in vec2 aAux;   // atlas page, mode
layout(location = 5) in vec4 aClip;  // sprites: the atlas entry's texels, x0 y0 x1 y1 (exclusive)

uniform vec2 uViewportSize;

out vec2 vUv;
flat out vec4 vColour;
flat out vec4 vTeam;
flat out int vPage;
flat out int vMode;
flat out vec4 vClip;

void main() {
    gl_Position = vec4(aPos.x / uViewportSize.x * 2.0 - 1.0, 1.0 - aPos.y / uViewportSize.y * 2.0, 0.0, 1.0);
    vUv = aUv;
    vColour = aColour;
    vTeam = aTeam;
    vPage = int(aAux.x);
    vMode = int(aAux.y);
    vClip = aClip;
}
)glsl";

        // Modes: 0 solid, 1 sprite, 2 glyph mask, 3 glyph multiply, 4 bevel edge, 5 sprite lightness, 6
        // dynamic image. The output is premultiplied (blend ONE, ONE_MINUS_SRC_ALPHA) except for modes 4 (rgb
        // is the multiplier of (DST_COLOR, ONE)) and 5 (added, blend ONE, ONE).
        constexpr const char* kUiFragment = R"glsl(
layout(binding = 0) uniform sampler2DArray uAtlas;
layout(binding = 1) uniform sampler2DArray uMasks;
layout(binding = 2) uniform sampler2D uFont;
layout(binding = 3) uniform sampler2D uImage;

in vec2 vUv;
flat in vec4 vColour;
flat in vec4 vTeam;
flat in int vPage;
flat in int vMode;
flat in vec4 vClip;

out vec4 fragColour;

void main() {
    ivec2 texel = ivec2(floor(vUv));
    if (vMode == 1 || vMode == 5) {
        // A scaled or offset sprite must not sample the neighbours on its atlas page.
        texel = clamp(texel, ivec2(vClip.xy), ivec2(vClip.zw) - 1);
    }
    if (vMode == 0) {
        fragColour = vec4(vColour.rgb * vColour.a, vColour.a);
    } else if (vMode == 4) {
        fragColour = vec4(vColour.rgb, 1.0);
    } else if (vMode == 1 || vMode == 5) {
        vec4 base = texelFetch(uAtlas, ivec3(texel, vPage), 0);
        if (vMode == 5) {
            fragColour = vec4(base.rgb * base.a * vColour.rgb, 0.0);
        } else {
            float mask = vTeam.a > 0.0 ? texelFetch(uMasks, ivec3(texel, vPage), 0).r : 0.0;
            fragColour = vec4(base.rgb * base.a * (1.0 - mask) * vColour.rgb + vTeam.rgb * mask,
                              1.0 - (1.0 - base.a) * (1.0 - mask));
        }
    } else if (vMode == 6) {
        vec4 image = texelFetch(uImage, texel, 0);
        fragColour = vec4(image.rgb * image.a, image.a);
    } else {
        vec4 glyph = texelFetch(uFont, texel, 0);
        if (vMode == 2) {
            float alpha = glyph.a * vColour.a;
            fragColour = vec4(vColour.rgb * alpha, alpha);
        } else {
            vec4 colour = glyph * vColour;
            fragColour = vec4(colour.rgb * colour.a, colour.a);
        }
    }
}
)glsl";

        enum Mode : int {
            kSolid = 0,
            kSpriteMode = 1,
            kGlyphMask = 2,
            kGlyphMultiply = 3,
            kBevelEdge = 4,
            kSpriteLight = 5,
            kImage = 6,
        };

        struct Vertex {
            float x, y;
            float u, v;
            float r, g, b, a;
            float teamR, teamG, teamB, teamOn;
            float page, mode;
            float clipX0, clipY0, clipX1, clipY1;
        };
        static_assert(sizeof(Vertex) == 18 * sizeof(float), "the vertex attributes assume tight packing");

        // A disabled image draws with a third of its brightness (gui-widgets.md 2).
        constexpr float kDisabledBase = 0.33F;
        constexpr float kDisabledTeam = 1.0F / 3.0F;

        enum class RunBlend : std::uint8_t { Premultiplied, Bevel, Additive };

        struct ScreenRect {
            std::int32_t x = 0;
            std::int32_t y = 0;
            std::int32_t width = 0;
            std::int32_t height = 0;

            friend bool operator==(const ScreenRect&, const ScreenRect&) = default;
        };

        // Consecutive vertices drawn with the same state.
        struct Run {
            std::size_t first = 0;
            std::size_t count = 0;
            RunBlend blend = RunBlend::Premultiplied;
            std::optional<std::uint32_t> fontPage;
            std::optional<ScreenRect> scissor;
        };

        struct FontPage {
            GlTexture texture;
            std::int32_t width = 0; // 0: not usable
            std::int32_t height = 0;
        };

        struct ImageSize {
            std::int32_t width = 0; // 0: no image
            std::int32_t height = 0;
        };

        ScreenRect intersect(const ScreenRect& a, const ScreenRect& b) {
            const std::int32_t x0 = std::max(a.x, b.x);
            const std::int32_t y0 = std::max(a.y, b.y);
            const std::int32_t x1 = std::min(a.x + a.width, b.x + b.width);
            const std::int32_t y1 = std::min(a.y + a.height, b.y + b.height);
            return {x0, y0, std::max(0, x1 - x0), std::max(0, y1 - y0)};
        }

        // Turns a draw list into vertices and runs, in framebuffer pixels.
        class Batch {
        public:
            // `vertices` and `runs` are the caller's, kept between frames; cleared here.
            Batch(const SpriteAtlasLayout& layout, const std::vector<FontPage>& fonts, ImageSize image,
                  std::vector<Vertex>& vertexBuffer, std::vector<Run>& runBuffer)
                : vertices(vertexBuffer), runs(runBuffer), m_layout(layout), m_fonts(fonts), m_image(image) {
                vertices.clear();
                runs.clear();
            }

            std::vector<Vertex>& vertices;
            std::vector<Run>& runs;

            void add(const UiCommand& command) {
                std::visit([this](const auto& c) { emit(c); }, command);
            }

        private:
            using Corners = std::array<std::array<float, 2>, 4>;

            void emit(const UiRect& rect) {
                if (rect.width <= 0 || rect.height <= 0) {
                    return;
                }
                solid(rect.blend, rect.color, rect.x, rect.y, rect.x + rect.width, rect.y + rect.height);
            }

            void emit(const UiLine& line) {
                const std::int32_t x0 = std::min(line.x0, line.x1);
                const std::int32_t y0 = std::min(line.y0, line.y1);
                // One pixel thick.
                if (line.y0 == line.y1) {
                    solid(line.blend, line.color, x0, y0, std::max(line.x0, line.x1), y0 + 1);
                } else if (line.x0 == line.x1) {
                    solid(line.blend, line.color, x0, y0, x0 + 1, std::max(line.y0, line.y1));
                }
            }

            void emit(const UiQuad& quad) {
                Corners at{};
                for (std::size_t i = 0; i < 4; ++i) {
                    at[i] = {static_cast<float>(quad.corners[i].x), static_cast<float>(quad.corners[i].y)};
                }
                const bool bevel = quad.blend == UiBlend::Bevel;
                triangles(bevel ? RunBlend::Bevel : RunBlend::Premultiplied, std::nullopt,
                          bevel ? kBevelEdge : kSolid, at, {}, quad.color, {}, 0);
            }

            void emit(const UiSprite& sprite) {
                if (sprite.sprite >= m_layout.entries.size() || m_layout.entries[sprite.sprite].width == 0) {
                    return;
                }
                const SpriteAtlasEntry& entry = m_layout.entries[sprite.sprite];
                const float base = sprite.enabled ? 1.0F : kDisabledBase;
                std::array<float, 4> team{};
                if (sprite.teamColor) {
                    const float scale = (sprite.enabled ? 1.0F : kDisabledTeam) / 255.0F;
                    team = {sprite.teamColor->r * scale, sprite.teamColor->g * scale,
                            sprite.teamColor->b * scale, 1.0F};
                }
                tiles(sprite, entry, RunBlend::Premultiplied, kSpriteMode, {base, base, base, 1.0F}, team);
                if (sprite.lightness > 0.0F) {
                    const float light = sprite.lightness;
                    tiles(sprite, entry, RunBlend::Additive, kSpriteLight, {light, light, light, 1.0F}, {});
                }
            }

            void emit(const UiGlyph& glyph) {
                if (glyph.page >= m_fonts.size() || glyph.srcWidth <= 0 || glyph.srcHeight <= 0) {
                    return;
                }
                const FontPage& page = m_fonts[glyph.page];
                if (glyph.srcX < 0 || glyph.srcY < 0 || glyph.srcX + glyph.srcWidth > page.width ||
                    glyph.srcY + glyph.srcHeight > page.height) {
                    return;
                }
                textured(RunBlend::Premultiplied, glyph.page,
                         glyph.mode == UiGlyphMode::Mask ? kGlyphMask : kGlyphMultiply, glyph.x, glyph.y,
                         glyph.srcWidth, glyph.srcHeight,
                         {static_cast<float>(glyph.srcX), static_cast<float>(glyph.srcY),
                          static_cast<float>(glyph.srcX + glyph.srcWidth),
                          static_cast<float>(glyph.srcY + glyph.srcHeight)},
                         0, glyph.color, {});
            }

            void emit(const UiImage& image) {
                if (m_image.width <= 0 || image.width <= 0 || image.height <= 0) {
                    return;
                }
                textured(RunBlend::Premultiplied, std::nullopt, kImage, image.x, image.y, image.width,
                         image.height,
                         {0.0F, 0.0F, static_cast<float>(m_image.width), static_cast<float>(m_image.height)},
                         0, {1.0F, 1.0F, 1.0F, 1.0F}, {});
            }

            void emit(const UiPushScissor& push) {
                m_scissorStack.push_back(m_scissor);
                ScreenRect rect{push.x, push.y, std::max(0, push.width), std::max(0, push.height)};
                m_scissor = m_scissor ? intersect(*m_scissor, rect) : rect;
            }

            void emit(const UiPopScissor&) {
                if (!m_scissorStack.empty()) {
                    m_scissor = m_scissorStack.back();
                    m_scissorStack.pop_back();
                }
            }

            // A solid rectangle in framebuffer pixels.
            void solid(UiBlend blend, const UiColor& color, std::int32_t x0, std::int32_t y0, std::int32_t x1,
                       std::int32_t y1) {
                const auto left = static_cast<float>(x0);
                const auto top = static_cast<float>(y0);
                const auto right = static_cast<float>(x1);
                const auto bottom = static_cast<float>(y1);
                const bool bevel = blend == UiBlend::Bevel;
                triangles(bevel ? RunBlend::Bevel : RunBlend::Premultiplied, std::nullopt,
                          bevel ? kBevelEdge : kSolid,
                          {{{left, top}, {right, top}, {right, bottom}, {left, bottom}}}, {}, color, {}, 0);
            }

            // A sprite of the atlas, once or repeated over its rectangle.
            void tiles(const UiSprite& sprite, const SpriteAtlasEntry& entry, RunBlend blend, Mode mode,
                       const UiColor& color, const std::array<float, 4>& team) {
                const auto entryClip = std::array<float, 4>{
                    static_cast<float>(entry.x), static_cast<float>(entry.y),
                    static_cast<float>(entry.x + entry.width), static_cast<float>(entry.y + entry.height)};
                if (!sprite.tiled) {
                    // The source rectangle in atlas texels; the destination defaults to its size.
                    const UiTexelRect source = sprite.source.value_or(UiTexelRect{
                        0.0F, 0.0F, static_cast<float>(entry.width), static_cast<float>(entry.height)});
                    const std::int32_t width =
                        sprite.drawWidth > 0
                            ? sprite.drawWidth
                            : static_cast<std::int32_t>(std::lround(std::abs(source.u1 - source.u0)));
                    const std::int32_t height =
                        sprite.drawHeight > 0
                            ? sprite.drawHeight
                            : static_cast<std::int32_t>(std::lround(std::abs(source.v1 - source.v0)));
                    if (width <= 0 || height <= 0) {
                        return;
                    }
                    const auto ox = static_cast<float>(entry.x);
                    const auto oy = static_cast<float>(entry.y);
                    textured(blend, std::nullopt, mode, sprite.x, sprite.y, width, height,
                             {ox + source.u0, oy + source.v0, ox + source.u1, oy + source.v1}, entry.page,
                             color, team, entryClip);
                    return;
                }
                for (std::int32_t y = sprite.y; y < sprite.y + sprite.height; y += entry.height) {
                    for (std::int32_t x = sprite.x; x < sprite.x + sprite.width; x += entry.width) {
                        const std::int32_t width =
                            std::min<std::int32_t>(entry.width, sprite.x + sprite.width - x);
                        const std::int32_t height =
                            std::min<std::int32_t>(entry.height, sprite.y + sprite.height - y);
                        textured(blend, std::nullopt, mode, x, y, width, height,
                                 {entryClip[0], entryClip[1], entryClip[0] + static_cast<float>(width),
                                  entryClip[1] + static_cast<float>(height)},
                                 entry.page, color, team, entryClip);
                    }
                }
            }

            // A width x height rectangle with its top-left corner at (x, y) showing the texel
            // rectangle `src`; `clip` is the texel rectangle sprite sampling stays inside.
            void textured(RunBlend blend, std::optional<std::uint32_t> fontPage, Mode mode, std::int32_t x,
                          std::int32_t y, std::int32_t width, std::int32_t height, const UiTexelRect& src,
                          std::uint32_t page, const UiColor& color, const std::array<float, 4>& team,
                          const std::array<float, 4>& clip = {}) {
                const auto fx = static_cast<float>(x);
                const auto fy = static_cast<float>(y);
                const auto right = static_cast<float>(x + width);
                const auto bottom = static_cast<float>(y + height);
                const Corners at{{{fx, fy}, {right, fy}, {right, bottom}, {fx, bottom}}};
                const Corners uv{{{src.u0, src.v0}, {src.u1, src.v0}, {src.u1, src.v1}, {src.u0, src.v1}}};
                triangles(blend, fontPage, mode, at, uv, color, team, page, clip);
            }

            // Two triangles over the corners (0, 1, 2) and (0, 2, 3).
            void triangles(RunBlend blend, std::optional<std::uint32_t> fontPage, Mode mode,
                           const Corners& at, const Corners& uv, const UiColor& color,
                           const std::array<float, 4>& team, std::uint32_t page,
                           const std::array<float, 4>& clip = {}) {
                beginRun(blend, fontPage);
                for (const std::size_t i : {0U, 1U, 2U, 0U, 2U, 3U}) {
                    vertices.push_back({at[i][0], at[i][1], uv[i][0], uv[i][1], color.r, color.g, color.b,
                                        color.a, team[0], team[1], team[2], team[3], static_cast<float>(page),
                                        static_cast<float>(mode), clip[0], clip[1], clip[2], clip[3]});
                }
                runs.back().count += 6;
            }

            void beginRun(RunBlend blend, std::optional<std::uint32_t> fontPage) {
                if (!runs.empty()) {
                    Run& last = runs.back();
                    if (last.blend == blend && last.scissor == m_scissor &&
                        (!fontPage || !last.fontPage || last.fontPage == fontPage)) {
                        if (fontPage) {
                            last.fontPage = fontPage;
                        }
                        return;
                    }
                }
                runs.push_back({vertices.size(), 0, blend, fontPage, m_scissor});
            }

            const SpriteAtlasLayout& m_layout;
            const std::vector<FontPage>& m_fonts;
            ImageSize m_image;
            std::optional<ScreenRect> m_scissor;
            std::vector<std::optional<ScreenRect>> m_scissorStack;
        };

    }

    struct UiRenderer::Impl {
        GlProgram program;
        GlVertexArray vao;
        GlBuffer vertices;
        SpriteAtlasTextures atlas;
        SpriteAtlasLayout layout;
        std::optional<UiAtlasMap> map;
        std::vector<FontPage> fonts;
        GlTexture image;
        ImageSize imageSize;
        GLint viewportLocation = -1;
        // The offscreen target of a scale that is not a whole multiple of 100 and the pass that filters it
        // onto the framebuffer.
        GlProgram compositeProgram;
        GLint compositeScaleLocation = -1;
        GLint compositeTopLocation = -1;
        GlVertexArray emptyVao;
        GlTexture offscreen;
        GlFramebuffer offscreenFrame;
        std::int32_t offscreenWidth = 0;
        std::int32_t offscreenHeight = 0;
        // The frame's batch, kept so a frame allocates nothing once the buffers have grown.
        std::vector<Vertex> batchVertices;
        std::vector<Run> batchRuns;
    };

    UiRendererCreateResult UiRenderer::create(std::span<const data::RxxSprite> gui,
                                              std::span<const data::RxxSprite> houses,
                                              std::span<const data::RxxSprite> guiMain,
                                              std::span<const data::RxxSprite> campaignImages,
                                              std::span<const data::RxxSprite> pictures,
                                              std::int32_t pageSize) {
        UiRendererCreateResult result;
        const std::vector<data::RxxSprite> flags = uiFlagSprites(houses);
        const std::array<std::span<const data::RxxSprite>, 5> archives{gui, flags, guiMain, campaignImages,
                                                                       pictures};
        std::vector<const data::RxxSprite*> sprites;
        for (const std::span<const data::RxxSprite> archive : archives) {
            for (const data::RxxSprite& sprite : archive) {
                sprites.push_back(&sprite);
            }
        }
        GLint maxSize = 0;
        GLint maxLayers = 0;
        glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxSize);
        glGetIntegerv(GL_MAX_ARRAY_TEXTURE_LAYERS, &maxLayers);
        SpriteAtlasLayout layout = packSprites(archives, std::clamp(pageSize, 1, std::max(maxSize, 1)));
        if (layout.pageCount > static_cast<std::uint32_t>(std::max(maxLayers, 0))) {
            result.error = "the UI sprites need " + std::to_string(layout.pageCount) +
                           " atlas pages, the GPU holds at most " + std::to_string(maxLayers);
            return result;
        }
        auto impl = std::make_unique<Impl>();
        impl->program = linkProgram("ui", {kVersion, kUiVertex}, {kVersion, kUiFragment}, result.error);
        if (impl->program.get() == 0) {
            return result;
        }
        impl->viewportLocation = glGetUniformLocation(impl->program.get(), "uViewportSize");
        impl->compositeProgram = linkProgram("ui composite", {kVersion, kCompositeVertex},
                                             {kVersion, kCompositeFragment}, result.error);
        if (impl->compositeProgram.get() == 0) {
            return result;
        }
        impl->compositeScaleLocation = glGetUniformLocation(impl->compositeProgram.get(), "uScale");
        impl->compositeTopLocation = glGetUniformLocation(impl->compositeProgram.get(), "uTop");
        GLuint emptyName = 0;
        glCreateVertexArrays(1, &emptyName);
        impl->emptyVao.reset(emptyName);

        GLuint name = 0;
        glCreateBuffers(1, &name);
        impl->vertices.reset(name);
        glCreateVertexArrays(1, &name);
        impl->vao.reset(name);
        glVertexArrayVertexBuffer(name, 0, impl->vertices.get(), 0, sizeof(Vertex));
        // Position, uv, colour, team, the page / mode pair and the sprite clip, in the order of Vertex.
        constexpr std::array<GLint, 6> sizes{2, 2, 4, 4, 2, 4};
        GLuint offset = 0;
        for (GLuint i = 0; i < sizes.size(); ++i) {
            glEnableVertexArrayAttrib(name, i);
            glVertexArrayAttribFormat(name, i, sizes[i], GL_FLOAT, GL_FALSE, offset);
            glVertexArrayAttribBinding(name, i, 0);
            offset += static_cast<GLuint>(sizes[i] * sizeof(float));
        }

        impl->atlas = uploadSpritePages(sprites, layout);
        impl->layout = std::move(layout);
        impl->map.emplace(gui.size(), guiMain.size(), campaignImages.size(), pictures.size());
        result.renderer.emplace(UiRenderer(std::move(impl)));
        return result;
    }

    UiRenderer::UiRenderer(std::unique_ptr<Impl> impl) noexcept : m_impl(std::move(impl)) {
    }
    UiRenderer::UiRenderer(UiRenderer&& other) noexcept = default;
    UiRenderer& UiRenderer::operator=(UiRenderer&& other) noexcept = default;
    UiRenderer::~UiRenderer() = default;

    void UiRenderer::setPicture(std::size_t index, const data::RxxSprite& sprite) {
        const UiSpriteId slot = m_impl->map->picture(index);
        if (slot >= m_impl->layout.entries.size()) {
            return;
        }
        const SpriteAtlasEntry& entry = m_impl->layout.entries[slot];
        if (entry.width == 0 || sprite.width != entry.width || sprite.height != entry.height ||
            sprite.rgba.size() != std::size_t{entry.width} * entry.height * 4) {
            return;
        }
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTextureSubImage3D(m_impl->atlas.atlas.get(), 0, entry.x, entry.y, entry.page, entry.width,
                            entry.height, 1, GL_RGBA, GL_UNSIGNED_BYTE, sprite.rgba.data());
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    }

    const UiAtlasMap& UiRenderer::atlas() const noexcept {
        return *m_impl->map;
    }

    void UiRenderer::setFontPages(std::span<const UiFontPageImage> pages) {
        m_impl->fonts.clear();
        m_impl->fonts.resize(pages.size());
        for (std::size_t i = 0; i < pages.size(); ++i) {
            const UiFontPageImage& image = pages[i];
            if (image.width <= 0 || image.height <= 0 ||
                image.rgba.size() != std::size_t{static_cast<std::size_t>(image.width)} *
                                         static_cast<std::size_t>(image.height) * 4) {
                continue;
            }
            GLuint name = 0;
            glCreateTextures(GL_TEXTURE_2D, 1, &name);
            glTextureStorage2D(name, 1, GL_RGBA8, image.width, image.height);
            glTextureParameteri(name, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTextureParameteri(name, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            glTextureSubImage2D(name, 0, 0, 0, image.width, image.height, GL_RGBA, GL_UNSIGNED_BYTE,
                                image.rgba.data());
            glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
            m_impl->fonts[i].texture.reset(name);
            m_impl->fonts[i].width = image.width;
            m_impl->fonts[i].height = image.height;
        }
    }

    void UiRenderer::setDynamicImage(std::int32_t width, std::int32_t height,
                                     std::span<const std::uint8_t> rgba) {
        Impl& impl = *m_impl;
        if (width <= 0 || height <= 0 ||
            rgba.size() != static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4) {
            impl.image.reset(0);
            impl.imageSize = {};
            return;
        }
        if (impl.imageSize.width != width || impl.imageSize.height != height) {
            GLuint name = 0;
            glCreateTextures(GL_TEXTURE_2D, 1, &name);
            glTextureStorage2D(name, 1, GL_RGBA8, width, height);
            glTextureParameteri(name, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTextureParameteri(name, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            impl.image.reset(name);
            impl.imageSize = {width, height};
        }
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTextureSubImage2D(impl.image.get(), 0, 0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    }

    void UiRenderer::draw(const UiDrawList& list, Viewport framebuffer, std::int32_t percent) const {
        Impl& impl = *m_impl;
        if (list.commands().empty() || framebuffer.width <= 0 || framebuffer.height <= 0) {
            return;
        }
        Batch batch(impl.layout, impl.fonts, impl.imageSize, impl.batchVertices, impl.batchRuns);
        for (const UiCommand& command : list.commands()) {
            batch.add(command);
        }
        if (batch.vertices.empty()) {
            return;
        }
        // Orphaned every frame: the list changes with the interface state.
        glNamedBufferData(impl.vertices.get(),
                          static_cast<GLsizeiptr>(batch.vertices.size() * sizeof(Vertex)),
                          batch.vertices.data(), GL_STREAM_DRAW);

        // The commands are in logical pixels, `framebuffer * 100 / percent` of them. A whole multiple of 100
        // draws each as a block of `scale` pixels straight into the framebuffer; any other scale draws them
        // one to one into an offscreen texture that the sharp-bilinear pass upscales.
        const std::int32_t clampedPercent = std::max(percent, 100);
        const std::int32_t logicalWidth = framebuffer.width * 100 / clampedPercent;
        const std::int32_t logicalHeight = framebuffer.height * 100 / clampedPercent;
        const bool offscreen = clampedPercent % 100 != 0;
        const std::int32_t scale = offscreen ? 1 : clampedPercent / 100;
        const std::int32_t targetWidth = logicalWidth * scale;
        const std::int32_t targetHeight = logicalHeight * scale;
        // Direct drawing is anchored at the framebuffer's top left (GL's origin is the bottom left).
        const std::int32_t targetBottom = offscreen ? 0 : framebuffer.height - targetHeight;
        glDisable(GL_SCISSOR_TEST);
        // The composite goes back onto whatever framebuffer the caller had bound, not always the window's.
        GLint callerFramebuffer = 0;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &callerFramebuffer);
        if (offscreen) {
            if (impl.offscreenWidth != targetWidth || impl.offscreenHeight != targetHeight) {
                GLuint name = 0;
                glCreateTextures(GL_TEXTURE_2D, 1, &name);
                glTextureStorage2D(name, 1, GL_RGBA8, targetWidth, targetHeight);
                glTextureParameteri(name, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                glTextureParameteri(name, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTextureParameteri(name, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTextureParameteri(name, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                impl.offscreen.reset(name);
                if (impl.offscreenFrame.get() == 0) {
                    glCreateFramebuffers(1, &name);
                    impl.offscreenFrame.reset(name);
                }
                glNamedFramebufferTexture(impl.offscreenFrame.get(), GL_COLOR_ATTACHMENT0,
                                          impl.offscreen.get(), 0);
                impl.offscreenWidth = targetWidth;
                impl.offscreenHeight = targetHeight;
            }
            glBindFramebuffer(GL_FRAMEBUFFER, impl.offscreenFrame.get());
            glClearColor(0.0F, 0.0F, 0.0F, 0.0F);
            glClear(GL_COLOR_BUFFER_BIT);
        }
        glViewport(0, targetBottom, targetWidth, targetHeight);
        glEnable(GL_BLEND);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glUseProgram(impl.program.get());
        glProgramUniform2f(impl.program.get(), impl.viewportLocation, static_cast<float>(logicalWidth),
                           static_cast<float>(logicalHeight));
        glBindVertexArray(impl.vao.get());
        glBindTextureUnit(0, impl.atlas.atlas.get());
        glBindTextureUnit(1, impl.atlas.masks.get());
        glBindTextureUnit(3, impl.image.get());
        for (const Run& run : batch.runs) {
            switch (run.blend) {
            case RunBlend::Premultiplied:
                glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
                break;
            case RunBlend::Bevel:
                glBlendFunc(GL_DST_COLOR, GL_ONE);
                break;
            case RunBlend::Additive:
                glBlendFunc(GL_ONE, GL_ONE);
                break;
            }
            if (run.scissor) {
                glEnable(GL_SCISSOR_TEST);
                glScissor(run.scissor->x * scale,
                          targetBottom + targetHeight - (run.scissor->y + run.scissor->height) * scale,
                          run.scissor->width * scale, run.scissor->height * scale);
            } else {
                glDisable(GL_SCISSOR_TEST);
            }
            if (run.fontPage) {
                glBindTextureUnit(2, impl.fonts[*run.fontPage].texture.get());
            }
            glDrawArrays(GL_TRIANGLES, static_cast<GLint>(run.first), static_cast<GLsizei>(run.count));
        }
        glDisable(GL_SCISSOR_TEST);
        if (offscreen) {
            glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(callerFramebuffer));
            glViewport(0, 0, framebuffer.width, framebuffer.height);
            glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA); // the texture holds premultiplied colour
            glUseProgram(impl.compositeProgram.get());
            glProgramUniform1f(impl.compositeProgram.get(), impl.compositeScaleLocation,
                               static_cast<float>(clampedPercent) / 100.0F);
            glProgramUniform1f(impl.compositeProgram.get(), impl.compositeTopLocation,
                               static_cast<float>(framebuffer.height));
            glBindVertexArray(impl.emptyVao.get());
            glBindTextureUnit(0, impl.offscreen.get());
            glDrawArrays(GL_TRIANGLES, 0, 3);
        }
        glBindVertexArray(0);
        glUseProgram(0);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); // the state the passes before this one left
        glDisable(GL_BLEND);
    }

}
