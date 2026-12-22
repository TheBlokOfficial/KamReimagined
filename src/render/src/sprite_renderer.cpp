#include "fog_shading.hpp"
#include "gl_handles.hpp"
#include "gl_program.hpp"
#include "sprite_atlas_gl.hpp"

#include <kr/platform/gl.hpp>
#include <kr/render/sprite_renderer.hpp>

#include <algorithm>
#include <array>
#include <cassert>
#include <string>
#include <utility>

namespace kr::render {

    namespace {

        constexpr const char* kVersion = "#version 460 core\n";

        // The fog under a ground point (sprite pixels) of the fog texture: the same weights and per-texel
        // quantisation as the terrain (fogAt in terrain_shaders.hpp), so a sprite or a decal matches the
        // ground beside it. Black where unexplored. Needs kTileTexels, kSpritePixelsPerTile and fogAtPoint.
        constexpr const char* kFogAtGround = R"glsl(
vec2 fogAtGround(sampler2D fogTexture, vec2 ground) {
    ivec2 vertices = textureSize(fogTexture, 0);
    vec2 point = ground / kSpritePixelsPerTile;
    ivec2 tile = clamp(ivec2(floor(point)), ivec2(0), vertices - 2);
    vec2 local = clamp(point - vec2(tile), 0.0, 1.0) * kTileTexels;
    vec2 uv = clamp(floor(local) + 0.5, 0.5, kTileTexels - 0.5) / kTileTexels;
    vec2 nw = texelFetch(fogTexture, tile, 0).rg;
    vec2 ne = texelFetch(fogTexture, tile + ivec2(1, 0), 0).rg;
    vec2 sw = texelFetch(fogTexture, tile + ivec2(0, 1), 0).rg;
    vec2 se = texelFetch(fogTexture, tile + ivec2(1, 1), 0).rg;
    return fogAtPoint(vec4(nw.x, ne.x, sw.x, se.x), vec4(nw.y, ne.y, sw.y, se.y), uv);
}
)glsl";

        // Vertices are pulled from gl_VertexID: six per instance, two triangles over the sprite's rectangle.
        constexpr const char* kSpriteVertex = R"glsl(
layout(std430, binding = 0) readonly buffer Instances { ivec4 uInstances[]; }; // SpriteInstance, two ivec4 each
// Per global slot: (x | y << 16, width | height << 16, page, 0), SpriteAtlasEntry.
layout(std430, binding = 1) readonly buffer Entries { uvec4 uEntries[]; };

uniform vec2 uOrigin;       // screen pixel of map vertex (0, 0) at height 0, y down
uniform float uPixelScale;  // screen pixels per sprite pixel
uniform vec2 uViewportSize; // pixels

out vec2 vTexel;            // atlas texel coordinate
flat out ivec4 vRect;       // atlas rectangle: x0, y0, x1 - 1, y1 - 1
flat out int vPage;
flat out int vTeam;         // 0: no team colour
flat out int vReveal;       // 65535: drawn whole, below: revealed by the body mask
flat out int vFogTile;      // SpriteInstance::reserved0: fogTileCode, fogFootCode (negative) or 0 = no fog
flat out int vFootSpan;     // SpriteInstance::reserved1: foot vertices x0 | x1 << 16
out vec2 vGround;           // sprite pixel of the ground under the vertex (the terrain lift added back)

const ivec2 kCorners[6] = ivec2[](ivec2(0, 0), ivec2(1, 0), ivec2(0, 1), ivec2(1, 0), ivec2(1, 1), ivec2(0, 1));

void main() {
    ivec4 instance = uInstances[2 * (gl_VertexID / 6)];
    ivec4 second = uInstances[2 * (gl_VertexID / 6) + 1];
    vReveal = second.x;
    vFogTile = second.y;
    vFootSpan = second.z;
    uint slot = uint(instance.z) & 0xFFFFFFu; // kSpriteSlotMask
    uvec4 entry = slot < uint(uEntries.length()) ? uEntries[slot] : uvec4(0u);
    ivec2 size = ivec2(entry.y & 0xFFFFu, entry.y >> 16);
    ivec2 atlas = ivec2(entry.x & 0xFFFFu, entry.x >> 16);
    ivec2 corner = kCorners[gl_VertexID % 6] * size;

    vGround = vec2(instance.xy + corner) + vec2(0.0, float(second.w)); // reserved2: the lift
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

layout(binding = 2) uniform sampler2D uFog; // TerrainRenderer::fogTexture(), RG8 per map vertex, bilinear

uniform int uTeamCount;
uniform bool uFogOn; // false: no fog texture bound, sprites are drawn as they are

in vec2 vTexel;
flat in ivec4 vRect;
flat in int vPage;
flat in int vTeam;
flat in int vReveal;
flat in int vFogTile;
flat in int vFootSpan;
in vec2 vGround;

out vec4 fragColour;

// (explored, visible) coverage of a pixel shaded per pixel: the fog of the ground under it (FogFoot::Ground).
vec2 fogPerPixel() {
    return fogAtGround(uFog, vGround);
}

void main() {
    ivec3 texel = ivec3(clamp(ivec2(floor(vTexel)), vRect.xy, vRect.zw), vPage);
    vec4 base = texelFetch(uAtlas, texel, 0);
    float mask = 0.0;
    vec3 team = vec3(0.0);
    if (vReveal < 65535) {
        // A house under construction: the pixel shows when mask / 255 > 1 - reveal / 65535, in integers.
        int maskByte = int(texelFetch(uMasks, texel, 0).r * 255.0 + 0.5);
        if (maskByte * 65535 <= (65535 - vReveal) * 255) {
            discard;
        }
    } else if (vTeam > 0 && vTeam <= uTeamCount) {
        mask = texelFetch(uMasks, texel, 0).r;
        team = unpackUnorm4x8(uTeamColours[vTeam - 1]).rgb;
    }
    vec3 tint = vec3(1.0);
    if (vReveal == 65537) { // about to be removed
        tint = vec3(1.0, 22.0 / 255.0, 22.0 / 255.0);
        team = tint;
    }
    vec3 colour = base.rgb * tint * base.a * (1.0 - mask) + team * mask;
    float fade = vReveal == 65536 ? 0.5 : 1.0; // 65536: a ghost
    if (uFogOn && vFogTile < 0) {
        vec2 fog = fogPerPixel();
        if (((vFogTile >> 29) & 3) == 1) {
            fade = clamp(fog.y, 0.0, 1.0);
        } else {
            colour = fogShade(colour, fog.x, fog.y);
        }
    } else if (uFogOn && vFogTile != 0) {
        // The fog of the sprite's ground tile: its centre is the middle of the four corner vertices.
        ivec2 tile = ivec2(vFogTile & 0xFFFF, vFogTile >> 16) - 1;
        // A vertex holds the highest level of its tiles, so the corners' maximum is the highest level
        // within one tile of the ground tile: a sprite never stands black next to explored ground, only
        // fully unexplored surroundings hide it.
        float nearest = max(max(texelFetch(uFog, tile, 0).r, texelFetch(uFog, tile + ivec2(1, 0), 0).r),
                            max(texelFetch(uFog, tile + ivec2(0, 1), 0).r, texelFetch(uFog, tile + ivec2(1, 1), 0).r));
        if (nearest == 0.0) {
            discard;
        }
        vec2 fog = texture(uFog, (vec2(tile) + 1.0) / vec2(textureSize(uFog, 0))).rg;
        // At least as explored as the nearest explored corner: 1 in steady state, rising with the explore fade.
        colour = fogShade(colour, max(fog.x, nearest), fog.y);
    }
    // The output is premultiplied, so a fade scales colour and alpha alike.
    fragColour = vec4(colour, 1.0 - (1.0 - base.a) * (1.0 - mask)) * fade;
}
)glsl";

        // Ground decals: the geometry of economy-plan-markup-geometry.md in tileset texels (32 per tile),
        // projected like the terrain (a vertex of height H sits H * kTexelsPerHeight higher). Twelve vertices
        // per decal, two quads; the edge shapes use the first and collapse the second.
        constexpr const char* kDecalVertex = R"glsl(
layout(binding = 1) uniform usampler2D uHeights;
layout(std430, binding = 0) readonly buffer Decals { ivec4 uDecals[]; }; // GroundDecal
layout(std430, binding = 1) readonly buffer Entries { uvec4 uEntries[]; };

uniform vec2 uOrigin;       // screen pixel of map vertex (0, 0) at height 0, y down
uniform float uTexelScale;  // screen pixels per tileset texel
uniform vec2 uViewportSize; // pixels

out vec2 vTexel;            // atlas texel coordinate
flat out ivec4 vRect;       // atlas rectangle: x0, y0, x1 - 1, y1 - 1
flat out int vPage;
out vec2 vGround;           // sprite pixel of the ground the vertex stands on, for the fog

const int kCornerOfVertex[6] = int[](0, 1, 2, 0, 2, 3);
const vec2 kCornerUv[4] = vec2[](vec2(1.0, 0.0), vec2(0.0, 0.0), vec2(0.0, 1.0), vec2(1.0, 1.0));
// Markup quads: the node of each corner as an offset from the tile, and its extra rise in tiles.
const ivec2 kMarkNode[8] = ivec2[](ivec2(0, 0), ivec2(0, 0), ivec2(1, 1), ivec2(1, 1),
                                   ivec2(0, 1), ivec2(0, 1), ivec2(1, 0), ivec2(1, 0));
const float kMarkRise[8] = float[](-0.10, 0.15, 0.25, 0.0, 0.0, 0.25, 0.15, -0.10);
const float kFenceDrop = 4.0; // height units a fence sits below the terrain
const float kFenceOverhang = 3.0 / kSpritePixelsPerTile; // tiles past each end of a horizontal edge

float heightAt(ivec2 node) {
    return float(texelFetch(uHeights, node, 0).r);
}

void main() {
    ivec4 decal = uDecals[gl_VertexID / 12];
    int quad = (gl_VertexID / 6) % 2;
    int corner = kCornerOfVertex[gl_VertexID % 6];
    int shape = decal.z;
    uint slot = uint(decal.w);
    uvec4 entry = slot < uint(uEntries.length()) ? uEntries[slot] : uvec4(0u);
    vec2 size = vec2(entry.y & 0xFFFFu, entry.y >> 16);
    if (size.x == 0.0 || (quad == 1 && shape != 0)) {
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0); // outside the clip volume: nothing is drawn
        return;
    }
    vec2 atlas = vec2(entry.x & 0xFFFFu, entry.x >> 16);
    ivec2 tile = decal.xy;
    float thickness = size.x / kSpritePixelsPerTile * kTileTexels; // texels
    vec2 texel;
    vec2 ground; // tiles, on the unlifted map
    vec2 uv = kCornerUv[corner] * size; // sprite pixels
    if (shape == 0) {
        int index = quad * 4 + corner;
        ivec2 node = tile + kMarkNode[index];
        texel = vec2(node) * kTileTexels - vec2(0.0, heightAt(node) * kTexelsPerHeight + kMarkRise[index] * kTileTexels);
        ground = vec2(node);
    } else if (shape <= 2) {
        int row = tile.y + (shape == 2 ? 1 : 0);
        bool farEnd = corner >= 2;
        ivec2 node = ivec2(tile.x + (farEnd ? 1 : 0), row);
        float x = float(tile.x) + (farEnd ? 1.0 + kFenceOverhang : -kFenceOverhang);
        float rise = (corner == 1 || corner == 2) ? thickness : 0.0;
        texel = vec2(x * kTileTexels, float(row) * kTileTexels - (heightAt(node) - kFenceDrop) * kTexelsPerHeight - rise);
        ground = vec2(x, float(row));
    } else {
        int column = tile.x + (shape == 4 ? 1 : 0);
        float left = shape == 4 ? float(tile.x + 1) - kFenceOverhang : float(tile.x) + kFenceOverhang - thickness / kTileTexels;
        float x = (left + ((corner == 1 || corner == 2) ? thickness / kTileTexels : 0.0)) * kTileTexels;
        float top = float(tile.y) * kTileTexels - heightAt(ivec2(column, tile.y)) * kTexelsPerHeight;
        float bottom = float(tile.y + 1) * kTileTexels - (heightAt(ivec2(column, tile.y + 1)) - kFenceDrop) * kTexelsPerHeight;
        bool low = corner >= 2;
        texel = vec2(x, low ? bottom : top);
        ground = vec2(x / kTileTexels, float(tile.y + (low ? 1 : 0)));
        // The texture is cropped to the edge's height at one texel per screen texel, not stretched.
        uv = vec2((corner == 1 || corner == 2) ? size.x : 0.0,
                  low ? round((bottom - top) / kTileTexels * kSpritePixelsPerTile) : 0.0);
    }
    vec2 screen = uOrigin + texel * uTexelScale;
    gl_Position = vec4(screen.x / uViewportSize.x * 2.0 - 1.0, 1.0 - screen.y / uViewportSize.y * 2.0, 0.0, 1.0);
    vTexel = atlas + uv;
    vRect = ivec4(atlas, atlas + max(size - 1.0, vec2(0.0)));
    vPage = int(entry.z);
    vGround = ground * kSpritePixelsPerTile;
}
)glsl";

        // Straight alpha: the blend function does the compositing.
        constexpr const char* kDecalFragment = R"glsl(
layout(binding = 0) uniform sampler2DArray uAtlas;
layout(binding = 2) uniform sampler2D uFog; // TerrainRenderer::fogTexture(), RG8 per map vertex, bilinear

uniform bool uFogOn; // false: no fog texture bound, decals are drawn as they are

in vec2 vTexel;
flat in ivec4 vRect;
flat in int vPage;
in vec2 vGround;

out vec4 fragColour;

void main() {
    ivec3 texel = ivec3(clamp(ivec2(floor(vTexel)), vRect.xy, vRect.zw), vPage);
    fragColour = texelFetch(uAtlas, texel, 0);
    if (uFogOn) {
        // Per pixel, the fog of the ground under it like the terrain: a tile-wide shade would leave a fence
        // lit where its tile's darker corners already fade the ground to black.
        vec2 fog = fogAtGround(uFog, vGround);
        fragColour.rgb = fogShade(fragColour.rgb, fog.x, fog.y);
    }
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

    }

    std::vector<data::Rgb8> withSelectionColors(std::span<const data::Rgb8> playerColors) {
        assert(playerColors.size() <= kMaxSelectionPlayers &&
               "too many player colours for the selection colours");
        std::vector<data::Rgb8> table(playerColors.begin(), playerColors.end());
        table.push_back(kSelectedFlagLight);
        table.push_back(kSelectedFlagDark);
        return table;
    }

    std::vector<SpriteGeometry> spriteGeometry(std::span<const data::RxxSprite> sprites) {
        std::vector<SpriteGeometry> geometry(sprites.size());
        for (std::size_t i = 0; i < sprites.size(); ++i) {
            const data::RxxSprite& sprite = sprites[i];
            if (sprite.present) {
                geometry[i] = {sprite.width, sprite.height, sprite.pivotX, sprite.pivotY, sprite.bodyBounds};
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
        GlProgram decalProgram;
        GlBuffer decals;
        GLint decalOriginLocation = -1;
        GLint decalTexelScaleLocation = -1;
        GLint decalViewportLocation = -1;
        GLint decalFogOnLocation = -1;
        std::vector<std::uint32_t> archiveBases;
        std::uint32_t pageCount = 0;
        GLint originLocation = -1;
        GLint pixelScaleLocation = -1;
        GLint viewportLocation = -1;
        GLint teamCountLocation = -1;
        GLint fogOnLocation = -1;

        void uploadAtlas(const std::vector<const data::RxxSprite*>& sprites,
                         const SpriteAtlasLayout& layout) {
            SpriteAtlasTextures textures = uploadSpritePages(sprites, layout);
            atlas = std::move(textures.atlas);
            masks = std::move(textures.masks);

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
        const std::string fogShading = fogShadingGlsl();
        const std::string spriteConstants =
            "const float kTileTexels = " + std::to_string(kTileTexels) +
            ".0;\nconst float kSpritePixelsPerTile = " + std::to_string(kSpritePixelsPerTile) + ".0;\n";
        impl->program = linkProgram(
            "sprite", {kVersion, kSpriteVertex},
            {kVersion, spriteConstants.c_str(), fogShading.c_str(), kFogAtGround, kSpriteFragment},
            result.error);
        if (impl->program.get() == 0) {
            return result;
        }
        const GLuint program = impl->program.get();
        impl->originLocation = glGetUniformLocation(program, "uOrigin");
        impl->pixelScaleLocation = glGetUniformLocation(program, "uPixelScale");
        impl->viewportLocation = glGetUniformLocation(program, "uViewportSize");
        impl->teamCountLocation = glGetUniformLocation(program, "uTeamCount");
        impl->fogOnLocation = glGetUniformLocation(program, "uFogOn");
        const std::string decalConstants =
            "const float kTileTexels = " + std::to_string(kTileTexels) +
            ".0;\nconst float kTexelsPerHeight = " + std::to_string(kLiftTexelsPerHeightNum) + ".0 / " +
            std::to_string(kLiftTexelsPerHeightDen) +
            ".0;\nconst float kSpritePixelsPerTile = " + std::to_string(kSpritePixelsPerTile) + ".0;\n";
        impl->decalProgram =
            linkProgram("decal", {kVersion, decalConstants.c_str(), kDecalVertex},
                        {kVersion, spriteConstants.c_str(), fogShading.c_str(), kFogAtGround, kDecalFragment},
                        result.error);
        if (impl->decalProgram.get() == 0) {
            return result;
        }
        const GLuint decalProgram = impl->decalProgram.get();
        impl->decalOriginLocation = glGetUniformLocation(decalProgram, "uOrigin");
        impl->decalTexelScaleLocation = glGetUniformLocation(decalProgram, "uTexelScale");
        impl->decalViewportLocation = glGetUniformLocation(decalProgram, "uViewportSize");
        impl->decalFogOnLocation = glGetUniformLocation(decalProgram, "uFogOn");
        GLuint name = 0;
        glCreateVertexArrays(1, &name);
        impl->emptyVao.reset(name);
        glCreateBuffers(1, &name);
        impl->decals.reset(name);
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
                              Viewport viewport, std::uint32_t fogTexture) const {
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
        glProgramUniform1i(program, impl.fogOnLocation, fogTexture != 0 ? 1 : 0);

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
        if (fogTexture != 0) {
            glBindTextureUnit(2, fogTexture);
        }
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(instances.size() * 6));
        glBindVertexArray(0);
        glUseProgram(0);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); // the state this pass left before premultiplying
        glDisable(GL_BLEND);
    }

    void SpriteRenderer::drawDecals(std::span<const GroundDecal> decals, std::uint32_t heightsTexture,
                                    const TerrainCamera& camera, Viewport viewport,
                                    std::uint32_t fogTexture) const {
        const Impl& impl = *m_impl;
        if (decals.empty() || heightsTexture == 0 || !(camera.pixelsPerTile > 0.0F) || viewport.width <= 0 ||
            viewport.height <= 0) {
            return;
        }
        glNamedBufferData(impl.decals.get(), static_cast<GLsizeiptr>(decals.size_bytes()), decals.data(),
                          GL_STREAM_DRAW);
        const ScreenPoint origin = terrainOrigin(camera, viewport);
        const GLuint program = impl.decalProgram.get();
        glProgramUniform2f(program, impl.decalOriginLocation, origin.x, origin.y);
        glProgramUniform1f(program, impl.decalTexelScaleLocation, camera.texelScale());
        glProgramUniform2f(program, impl.decalViewportLocation, static_cast<float>(viewport.width),
                           static_cast<float>(viewport.height));
        glProgramUniform1i(program, impl.decalFogOnLocation, fogTexture != 0 ? 1 : 0);

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glUseProgram(program);
        glBindVertexArray(impl.emptyVao.get());
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, impl.decals.get());
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, impl.entries.get());
        glBindTextureUnit(0, impl.atlas.get());
        glBindTextureUnit(1, heightsTexture);
        if (fogTexture != 0) {
            glBindTextureUnit(2, fogTexture);
        }
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(decals.size() * 12));
        glBindVertexArray(0);
        glUseProgram(0);
        glDisable(GL_BLEND);
    }

}
