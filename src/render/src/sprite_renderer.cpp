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
// Per archive slot: (x | y << 16, width | height << 16, page, 0), SpriteAtlasEntry.
layout(std430, binding = 1) readonly buffer Entries { uvec4 uEntries[]; };

uniform vec2 uOrigin;       // screen pixel of map vertex (0, 0) at height 0, y down
uniform float uPixelScale;  // screen pixels per sprite pixel
uniform vec2 uViewportSize; // pixels

out vec2 vTexel;            // atlas texel coordinate
flat out ivec4 vRect;       // atlas rectangle: x0, y0, x1 - 1, y1 - 1
flat out int vPage;

const ivec2 kCorners[6] = ivec2[](ivec2(0, 0), ivec2(1, 0), ivec2(0, 1), ivec2(1, 0), ivec2(1, 1), ivec2(0, 1));

void main() {
    ivec4 instance = uInstances[gl_VertexID / 6];
    uvec4 entry = uint(instance.z) < uint(uEntries.length()) ? uEntries[instance.z] : uvec4(0u);
    ivec2 size = ivec2(entry.y & 0xFFFFu, entry.y >> 16);
    ivec2 atlas = ivec2(entry.x & 0xFFFFu, entry.x >> 16);
    ivec2 corner = kCorners[gl_VertexID % 6] * size;

    vec2 screen = uOrigin + vec2(instance.xy + corner) * uPixelScale;
    gl_Position = vec4(screen.x / uViewportSize.x * 2.0 - 1.0, 1.0 - screen.y / uViewportSize.y * 2.0, 0.0, 1.0);
    vTexel = vec2(atlas + corner);
    vRect = ivec4(atlas, atlas + max(size - 1, ivec2(0)));
    vPage = int(entry.z);
}
)glsl";

        // Nearest texel by flooring; the clamp keeps an edge pixel from reading the neighbour in the page.
        constexpr const char* kSpriteFragment = R"glsl(
layout(binding = 0) uniform sampler2DArray uAtlas;

in vec2 vTexel;
flat in ivec4 vRect;
flat in int vPage;

out vec4 fragColour;

void main() {
    ivec2 texel = clamp(ivec2(floor(vTexel)), vRect.xy, vRect.zw);
    fragColour = texelFetch(uAtlas, ivec3(texel, vPage), 0);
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
        SpriteAtlasLayout layout{.pageSize = pageSize, .pageCount = 0, .entries = {}};
        layout.entries.resize(sprites.size());
        std::vector<std::size_t> order;
        for (std::size_t i = 0; i < sprites.size(); ++i) {
            const data::RxxSprite& sprite = sprites[i];
            if (sprite.present && sprite.width > 0 && sprite.height > 0 && sprite.width <= pageSize &&
                sprite.height <= pageSize &&
                sprite.rgba.size() == std::size_t{sprite.width} * sprite.height * 4) {
                order.push_back(i);
            }
        }
        // Tallest first keeps shelves full; the stable sort keeps the layout independent of the library.
        std::stable_sort(order.begin(), order.end(), [&sprites](std::size_t a, std::size_t b) {
            return sprites[a].height > sprites[b].height;
        });
        Shelf shelf;
        std::uint32_t page = 0;
        for (const std::size_t i : order) {
            const std::int32_t width = sprites[i].width;
            const std::int32_t height = sprites[i].height;
            if (shelf.x + width > pageSize) {
                shelf = {0, shelf.y + shelf.height + 1, 0};
            }
            if (shelf.y + height > pageSize) {
                ++page;
                shelf = {};
            }
            layout.entries[i] = {static_cast<std::uint16_t>(page), static_cast<std::uint16_t>(shelf.x),
                                 static_cast<std::uint16_t>(shelf.y), sprites[i].width, sprites[i].height};
            layout.pageCount = page + 1;
            shelf.x += width + 1;
            shelf.height = std::max(shelf.height, height);
        }
        return layout;
    }

    struct SpriteRenderer::Impl {
        GlProgram program;
        GlVertexArray emptyVao;
        GlTexture atlas;
        GlBuffer entries;
        GlBuffer instances;
        std::uint32_t pageCount = 0;
        GLint originLocation = -1;
        GLint pixelScaleLocation = -1;
        GLint viewportLocation = -1;

        void uploadAtlas(std::span<const data::RxxSprite> sprites, const SpriteAtlasLayout& layout) {
            GLuint name = 0;
            glCreateTextures(GL_TEXTURE_2D_ARRAY, 1, &name);
            atlas.reset(name);
            const auto layers = static_cast<GLsizei>(std::max(layout.pageCount, 1U));
            glTextureStorage3D(name, 1, GL_RGBA8, layout.pageSize, layout.pageSize, layers);
            glTextureParameteri(name, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTextureParameteri(name, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTextureParameteri(name, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTextureParameteri(name, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glClearTexImage(name, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            for (std::size_t i = 0; i < layout.entries.size(); ++i) {
                const SpriteAtlasEntry& entry = layout.entries[i];
                if (entry.width == 0) {
                    continue;
                }
                glTextureSubImage3D(name, 0, entry.x, entry.y, entry.page, entry.width, entry.height, 1,
                                    GL_RGBA, GL_UNSIGNED_BYTE, sprites[i].rgba.data());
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
            glCreateBuffers(1, &name);
            entries.reset(name);
            glNamedBufferStorage(name, static_cast<GLsizeiptr>(packed.size() * sizeof(packed[0])),
                                 packed.data(), 0);
            pageCount = layout.pageCount;
        }
    };

    SpriteRendererCreateResult SpriteRenderer::create(std::span<const data::RxxSprite> sprites,
                                                      std::int32_t pageSize) {
        SpriteRendererCreateResult result;
        GLint maxSize = 0;
        GLint maxLayers = 0;
        glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxSize);
        glGetIntegerv(GL_MAX_ARRAY_TEXTURE_LAYERS, &maxLayers);
        const SpriteAtlasLayout layout = packSprites(sprites, std::clamp(pageSize, 1, std::max(maxSize, 1)));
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
        GLuint name = 0;
        glCreateVertexArrays(1, &name);
        impl->emptyVao.reset(name);
        glCreateBuffers(1, &name);
        impl->instances.reset(name);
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
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glUseProgram(program);
        glBindVertexArray(impl.emptyVao.get());
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, impl.instances.get());
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, impl.entries.get());
        glBindTextureUnit(0, impl.atlas.get());
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(instances.size() * 6));
        glBindVertexArray(0);
        glUseProgram(0);
        glDisable(GL_BLEND);
    }

}
