#include "gl_handles.hpp"
#include "gl_program.hpp"

#include <kr/platform/gl.hpp>
#include <kr/render/sprite_renderer.hpp>

#include <algorithm>
#include <array>
#include <string>
#include <utility>

namespace kr::render {

    namespace {

        constexpr const char* kVersion = "#version 460 core\n";

        // Vertices are pulled from gl_VertexID: six per instance, two triangles over the sprite's rectangle.
        constexpr const char* kSpriteVertex = R"glsl(
layout(std430, binding = 0) readonly buffer Instances { ivec4 uInstances[]; }; // SpriteInstance
// Per global slot: (x | y << 16, width | height << 16, page, 0), SpriteAtlasEntry.
layout(std430, binding = 1) readonly buffer Entries { uvec4 uEntries[]; };

uniform vec2 uOrigin;       // screen pixel of map vertex (0, 0) at height 0, y down
uniform float uPixelScale;  // screen pixels per sprite pixel
uniform vec2 uViewportSize; // pixels

out vec2 vTexel;            // atlas texel coordinate
flat out ivec4 vRect;       // atlas rectangle: x0, y0, x1 - 1, y1 - 1
flat out int vPage;
flat out int vTeam;         // 0: no team colour

const ivec2 kCorners[6] = ivec2[](ivec2(0, 0), ivec2(1, 0), ivec2(0, 1), ivec2(1, 0), ivec2(1, 1), ivec2(0, 1));

void main() {
    ivec4 instance = uInstances[gl_VertexID / 6];
    uint slot = uint(instance.z) & 0xFFFFFFu; // kSpriteSlotMask
    uvec4 entry = slot < uint(uEntries.length()) ? uEntries[slot] : uvec4(0u);
    ivec2 size = ivec2(entry.y & 0xFFFFu, entry.y >> 16);
    ivec2 atlas = ivec2(entry.x & 0xFFFFu, entry.x >> 16);
    ivec2 corner = kCorners[gl_VertexID % 6] * size;

    vec2 screen = uOrigin + vec2(instance.xy + corner) * uPixelScale;
    gl_Position = vec4(screen.x / uViewportSize.x * 2.0 - 1.0, 1.0 - screen.y / uViewportSize.y * 2.0, 0.0, 1.0);
    vTexel = vec2(atlas + corner);
    vRect = ivec4(atlas, atlas + max(size - 1, ivec2(0)));
    vPage = int(entry.z);
    vTeam = int(uint(instance.z) >> 24);
}
)glsl";

        // Nearest texel by flooring; the clamp keeps an edge pixel from reading the neighbour in the page.
        // The output is premultiplied: the base sprite, then the team colour through the mask over it.
        constexpr const char* kSpriteFragment = R"glsl(
layout(binding = 0) uniform sampler2DArray uAtlas;
layout(binding = 1) uniform sampler2DArray uMasks;
layout(std430, binding = 2) readonly buffer TeamColours { uint uTeamColours[]; }; // RGBA8, team k at k - 1

uniform int uTeamCount;

in vec2 vTexel;
flat in ivec4 vRect;
flat in int vPage;
flat in int vTeam;

out vec4 fragColour;

void main() {
    ivec3 texel = ivec3(clamp(ivec2(floor(vTexel)), vRect.xy, vRect.zw), vPage);
    vec4 base = texelFetch(uAtlas, texel, 0);
    float mask = 0.0;
    vec3 team = vec3(0.0);
    if (vTeam > 0 && vTeam <= uTeamCount) {
        mask = texelFetch(uMasks, texel, 0).r;
        team = unpackUnorm4x8(uTeamColours[vTeam - 1]).rgb;
    }
    fragColour = vec4(base.rgb * base.a * (1.0 - mask) + team * mask, 1.0 - (1.0 - base.a) * (1.0 - mask));
}
)glsl";

        struct Shelf {
            std::int32_t x = 0;
            std::int32_t y = 0;
            std::int32_t height = 0;
        };

        std::array<std::uint32_t, 4> packEntry(const SpriteAtlasEntry& entry) noexcept {
            return {std::uint32_t{entry.x} | (std::uint32_t{entry.y} << 16U),
                    std::uint32_t{entry.width} | (std::uint32_t{entry.height} << 16U), entry.page, 0};
        }

        // The archives' sprites by global slot.
        std::vector<const data::RxxSprite*>
        flatten(std::span<const std::span<const data::RxxSprite>> archives) {
            std::vector<const data::RxxSprite*> sprites;
            for (const std::span<const data::RxxSprite> archive : archives) {
                for (const data::RxxSprite& sprite : archive) {
                    sprites.push_back(&sprite);
                }
            }
            return sprites;
        }

        SpriteAtlasLayout packFlat(const std::vector<const data::RxxSprite*>& sprites,
                                   std::int32_t pageSize) {
            SpriteAtlasLayout layout{.pageSize = pageSize, .pageCount = 0, .entries = {}};
            layout.entries.resize(sprites.size());
            std::vector<std::size_t> order;
            for (std::size_t i = 0; i < sprites.size(); ++i) {
                const data::RxxSprite& sprite = *sprites[i];
                if (sprite.present && sprite.width > 0 && sprite.height > 0 && sprite.width <= pageSize &&
                    sprite.height <= pageSize &&
                    sprite.rgba.size() == std::size_t{sprite.width} * sprite.height * 4) {
                    order.push_back(i);
                }
            }
            // Tallest first keeps shelves full; the stable sort keeps the layout independent of the library.
            std::stable_sort(order.begin(), order.end(), [&sprites](std::size_t a, std::size_t b) {
                return sprites[a]->height > sprites[b]->height;
            });
            Shelf shelf;
            std::uint32_t page = 0;
            for (const std::size_t i : order) {
                const std::int32_t width = sprites[i]->width;
                const std::int32_t height = sprites[i]->height;
                if (shelf.x + width > pageSize) {
                    shelf = {0, shelf.y + shelf.height + 1, 0};
                }
                if (shelf.y + height > pageSize) {
                    ++page;
                    shelf = {};
                }
                layout.entries[i] = {static_cast<std::uint16_t>(page), static_cast<std::uint16_t>(shelf.x),
                                     static_cast<std::uint16_t>(shelf.y), sprites[i]->width,
                                     sprites[i]->height};
                layout.pageCount = page + 1;
                shelf.x += width + 1;
                shelf.height = std::max(shelf.height, height);
            }
            return layout;
        }

        GLuint createPages(GLenum format, std::int32_t pageSize, std::uint32_t pageCount) {
            GLuint name = 0;
            glCreateTextures(GL_TEXTURE_2D_ARRAY, 1, &name);
            glTextureStorage3D(name, 1, format, pageSize, pageSize,
                               static_cast<GLsizei>(std::max(pageCount, 1U)));
            glTextureParameteri(name, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTextureParameteri(name, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTextureParameteri(name, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTextureParameteri(name, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glClearTexImage(name, 0, format == GL_R8 ? GL_RED : GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            return name;
        }

    }

    std::vector<SpriteGeometry> spriteGeometry(std::span<const data::RxxSprite> sprites) {
        std::vector<SpriteGeometry> geometry(sprites.size());
        for (std::size_t i = 0; i < sprites.size(); ++i) {
            const data::RxxSprite& sprite = sprites[i];
            if (sprite.present) {
                geometry[i] = {sprite.width, sprite.height, sprite.pivotX, sprite.pivotY};
            }
        }
        return geometry;
    }

    SpriteAtlasLayout packSprites(std::span<const data::RxxSprite> sprites, std::int32_t pageSize) {
        const std::array<std::span<const data::RxxSprite>, 1> archives{sprites};
        return packSprites(archives, pageSize);
    }

    SpriteAtlasLayout packSprites(std::span<const std::span<const data::RxxSprite>> archives,
                                  std::int32_t pageSize) {
        return packFlat(flatten(archives), pageSize);
    }

    std::vector<std::uint32_t>
    spriteArchiveBases(std::span<const std::span<const data::RxxSprite>> archives) {
        std::vector<std::uint32_t> bases;
        bases.reserve(archives.size());
        std::uint32_t base = 0;
        for (const std::span<const data::RxxSprite> archive : archives) {
            bases.push_back(base);
            base += static_cast<std::uint32_t>(archive.size());
        }
        return bases;
    }

    struct SpriteRenderer::Impl {
        GlProgram program;
        GlVertexArray emptyVao;
        GlTexture atlas;
        GlTexture masks; // team masks, same pages as `atlas`; 0 where a sprite has none
        GlBuffer entries;
        GlBuffer instances;
        GlBuffer teamColours;
        std::vector<std::uint32_t> archiveBases;
        std::uint32_t pageCount = 0;
        GLint originLocation = -1;
        GLint pixelScaleLocation = -1;
        GLint viewportLocation = -1;
        GLint teamCountLocation = -1;

        void uploadAtlas(const std::vector<const data::RxxSprite*>& sprites,
                         const SpriteAtlasLayout& layout) {
            atlas.reset(createPages(GL_RGBA8, layout.pageSize, layout.pageCount));
            masks.reset(createPages(GL_R8, layout.pageSize, layout.pageCount));
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            for (std::size_t i = 0; i < layout.entries.size(); ++i) {
                const SpriteAtlasEntry& entry = layout.entries[i];
                if (entry.width == 0) {
                    continue;
                }
                const data::RxxSprite& sprite = *sprites[i];
                glTextureSubImage3D(atlas.get(), 0, entry.x, entry.y, entry.page, entry.width, entry.height,
                                    1, GL_RGBA, GL_UNSIGNED_BYTE, sprite.rgba.data());
                if (sprite.hasTeamMask && sprite.teamMask.size() == std::size_t{entry.width} * entry.height) {
                    glTextureSubImage3D(masks.get(), 0, entry.x, entry.y, entry.page, entry.width,
                                        entry.height, 1, GL_RED, GL_UNSIGNED_BYTE, sprite.teamMask.data());
                }
            }
            glPixelStorei(GL_UNPACK_ALIGNMENT, 4);

            std::vector<std::array<std::uint32_t, 4>> packed;
            packed.reserve(std::max<std::size_t>(layout.entries.size(), 1));
            for (const SpriteAtlasEntry& entry : layout.entries) {
                packed.push_back(packEntry(entry));
            }
            if (packed.empty()) {
                packed.push_back({}); // a zero-sized buffer cannot be bound
            }
            GLuint name = 0;
            glCreateBuffers(1, &name);
            entries.reset(name);
            glNamedBufferStorage(name, static_cast<GLsizeiptr>(packed.size() * sizeof(packed[0])),
                                 packed.data(), 0);
            pageCount = layout.pageCount;
        }
    };

    SpriteRendererCreateResult SpriteRenderer::create(std::span<const data::RxxSprite> sprites,
                                                      std::int32_t pageSize) {
        const std::array<std::span<const data::RxxSprite>, 1> archives{sprites};
        return create(archives, pageSize);
    }

    SpriteRendererCreateResult
    SpriteRenderer::create(std::span<const std::span<const data::RxxSprite>> archives,
                           std::int32_t pageSize) {
        SpriteRendererCreateResult result;
        const std::vector<const data::RxxSprite*> sprites = flatten(archives);
        if (sprites.size() > kMaxSprites) {
            result.error = "the archives hold " + std::to_string(sprites.size()) + " sprites, at most " +
                           std::to_string(kMaxSprites) + " fit an instance";
            return result;
        }
        GLint maxSize = 0;
        GLint maxLayers = 0;
        glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxSize);
        glGetIntegerv(GL_MAX_ARRAY_TEXTURE_LAYERS, &maxLayers);
        const SpriteAtlasLayout layout = packFlat(sprites, std::clamp(pageSize, 1, std::max(maxSize, 1)));
        if (layout.pageCount > static_cast<std::uint32_t>(std::max(maxLayers, 0))) {
            result.error = "the sprites need " + std::to_string(layout.pageCount) +
                           " atlas pages, the GPU holds at most " + std::to_string(maxLayers);
            return result;
        }
        auto impl = std::make_unique<Impl>();
        impl->program =
            linkProgram("sprite", {kVersion, kSpriteVertex}, {kVersion, kSpriteFragment}, result.error);
        if (impl->program.get() == 0) {
            return result;
        }
        const GLuint program = impl->program.get();
        impl->originLocation = glGetUniformLocation(program, "uOrigin");
        impl->pixelScaleLocation = glGetUniformLocation(program, "uPixelScale");
        impl->viewportLocation = glGetUniformLocation(program, "uViewportSize");
        impl->teamCountLocation = glGetUniformLocation(program, "uTeamCount");
        GLuint name = 0;
        glCreateVertexArrays(1, &name);
        impl->emptyVao.reset(name);
        glCreateBuffers(1, &name);
        impl->instances.reset(name);
        glCreateBuffers(1, &name);
        impl->teamColours.reset(name);
        const std::uint32_t noColour = 0;
        glNamedBufferData(name, sizeof(noColour), &noColour,
                          GL_DYNAMIC_DRAW); // bindable before setTeamColors
        glProgramUniform1i(program, impl->teamCountLocation, 0);
        impl->archiveBases = spriteArchiveBases(archives);
        impl->uploadAtlas(sprites, layout);
        result.renderer.emplace(SpriteRenderer(std::move(impl)));
        return result;
    }

    SpriteRenderer::SpriteRenderer(std::unique_ptr<Impl> impl) noexcept : m_impl(std::move(impl)) {
    }
    SpriteRenderer::SpriteRenderer(SpriteRenderer&& other) noexcept = default;
    SpriteRenderer& SpriteRenderer::operator=(SpriteRenderer&& other) noexcept = default;
    SpriteRenderer::~SpriteRenderer() = default;

    std::uint32_t SpriteRenderer::pageCount() const noexcept {
        return m_impl->pageCount;
    }

    std::size_t SpriteRenderer::archiveCount() const noexcept {
        return m_impl->archiveBases.size();
    }

    std::uint32_t SpriteRenderer::archiveBase(std::size_t archive) const noexcept {
        return m_impl->archiveBases[archive];
    }

    void SpriteRenderer::setTeamColors(std::span<const data::Rgb8> colors) {
        Impl& impl = *m_impl;
        const std::size_t count = std::min<std::size_t>(colors.size(), 255); // team indices are 8 bits
        std::vector<std::uint32_t> packed(std::max<std::size_t>(count, 1), 0);
        for (std::size_t i = 0; i < count; ++i) {
            packed[i] = std::uint32_t{colors[i].r} | (std::uint32_t{colors[i].g} << 8U) |
                        (std::uint32_t{colors[i].b} << 16U) | (0xFFU << 24U);
        }
        glNamedBufferData(impl.teamColours.get(), static_cast<GLsizeiptr>(packed.size() * sizeof(packed[0])),
                          packed.data(), GL_DYNAMIC_DRAW);
        glProgramUniform1i(impl.program.get(), impl.teamCountLocation, static_cast<GLint>(count));
    }

    void SpriteRenderer::draw(std::span<const SpriteInstance> instances, const TerrainCamera& camera,
                              Viewport viewport) const {
        const Impl& impl = *m_impl;
        if (instances.empty() || !(camera.pixelsPerTile > 0.0F) || viewport.width <= 0 ||
            viewport.height <= 0) {
            return;
        }
        // Orphaned every frame: the list changes with the view and the animation tick.
        glNamedBufferData(impl.instances.get(), static_cast<GLsizeiptr>(instances.size_bytes()),
                          instances.data(), GL_STREAM_DRAW);
        const ScreenPoint origin = terrainOrigin(camera, viewport);
        const GLuint program = impl.program.get();
        glProgramUniform2f(program, impl.originLocation, origin.x, origin.y);
        glProgramUniform1f(program, impl.pixelScaleLocation,
                           camera.pixelsPerTile / static_cast<float>(kSpritePixelsPerTile));
        glProgramUniform2f(program, impl.viewportLocation, static_cast<float>(viewport.width),
                           static_cast<float>(viewport.height));

        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA); // the fragment shader premultiplies
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glUseProgram(program);
        glBindVertexArray(impl.emptyVao.get());
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, impl.instances.get());
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, impl.entries.get());
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 2, impl.teamColours.get());
        glBindTextureUnit(0, impl.atlas.get());
        glBindTextureUnit(1, impl.masks.get());
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(instances.size() * 6));
        glBindVertexArray(0);
        glUseProgram(0);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); // the state this pass left before premultiplying
        glDisable(GL_BLEND);
    }

}
