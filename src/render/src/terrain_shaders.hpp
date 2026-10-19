#pragma once

// GLSL of the terrain pass. Kept beside the renderer as string literals: the shaders are small, tied to the
// renderer's uniform layout, and embedding them means the game ships no loose shader files.

namespace kr::render::shaders {

    // Every shader below starts with a preamble that the renderer builds from the C++ constants: the
    // `#version` line and `kTileTexels`, `kTexelsPerHeight` (terrain_renderer.hpp), so the drawn lift and the
    // picker's lift share one definition; `kTileInfoRowWords`, `kFirstGradientImage` (terrain_atlas.hpp).

    // Shared by both terrain stages, placed after the preamble: the per-tile-id table of TileAtlas::tileInfo
    // (water bit, animation layers), stored kTileInfoRowWords words per texture row.
    inline constexpr const char* kTileInfo = R"glsl(
layout(binding = 3) uniform usampler2D uTileInfo; // R32UI
uniform uint uBaseTileCount; // tile ids below it are their own texture layer and have a tileInfo word

uint tileInfoWord(uint index) {
    return texelFetch(uTileInfo, ivec2(int(index % kTileInfoRowWords), int(index / kTileInfoRowWords)), 0).r;
}

uint tileInfo(uint tileId) {
    return tileId < uBaseTileCount ? tileInfoWord(tileId) : 0u;
}

uint animLayerCount(uint info) {
    return (info >> 1u) & 7u;
}
)glsl";

    // One tile = 6 vertices (two triangles), pulled from gl_VertexID over the visible tile rectangle. Each
    // vertex's screen position comes only from its integer grid coordinate and its height texel, so the
    // corners shared by neighbouring tiles land on bit-identical positions and the mesh has no cracks.
    inline constexpr const char* kTerrainVertex = R"glsl(
layout(binding = 0) uniform usampler2D uHeights;    // R8UI, (W + 1) x (H + 1) vertices
layout(binding = 1) uniform usampler2D uAppearance; // RGBA16UI, W x H tiles: packTileLook()

uniform ivec2 uMapSize;     // in tiles
uniform ivec2 uFirstTile;   // top-left tile of the drawn range
uniform int uRangeWidth;    // tiles per drawn row
uniform vec2 uOrigin;       // screen pixel of map texel (0, 0), y down
uniform float uZoom;        // screen pixels per texel, a whole number
uniform vec2 uViewportSize; // pixels

out vec2 vLocal;      // tile-local texel coordinate, 0..32, map orientation
flat out vec4 vLight; // corner lights: top-left, top-right, bottom-left, bottom-right
flat out uvec4 vLook; // packed TileLook

const ivec2 kCorners[6] = ivec2[](ivec2(0, 0), ivec2(1, 0), ivec2(0, 1), ivec2(1, 0), ivec2(1, 1), ivec2(0, 1));

float heightAt(ivec2 vertex) {
    return float(texelFetch(uHeights, vertex, 0).r);
}

// ADR-0006, point 8: the vertex is the NW corner of `tile`, whose base tile decides.
bool isWater(ivec2 tile) {
    return (tileInfo(texelFetch(uAppearance, tile, 0).r & 0x3FFu) & 1u) != 0u;
}

// KaM Remake UpdateLighting: light comes from the lower left, so a vertex above the mean of its south and west
// neighbours is lit and one below it is shaded; the map border fades to black. Remake divides by 22 in its
// height units; ours are scaled by 17 / 10 (ADR-0004, point 10), so the divisor is 22 * 17 / 10 = 37.4.
// Water is lit more and slightly brighter overall; the border stays black.
float lightAt(ivec2 vertex) {
    if (vertex.x == 0 || vertex.y == 0 || vertex.x == uMapSize.x || vertex.y == uMapSize.y) {
        return -1.0;
    }
    float slope = heightAt(vertex) - (heightAt(vertex + ivec2(0, 1)) + heightAt(vertex - ivec2(1, 0))) * 0.5;
    float light = clamp(slope / 37.4, -1.0, 1.0);
    if (isWater(vertex)) {
        light = clamp(light * 1.3 + 0.1, -1.0, 1.0);
    }
    return light;
}

void main() {
    int tileIndex = gl_VertexID / 6;
    ivec2 corner = kCorners[gl_VertexID % 6];
    ivec2 tile = uFirstTile + ivec2(tileIndex % uRangeWidth, tileIndex / uRangeWidth);
    ivec2 vertex = tile + corner;

    vec2 texel = vec2(vertex) * kTileTexels - vec2(0.0, heightAt(vertex) * kTexelsPerHeight);
    vec2 screen = uOrigin + texel * uZoom;
    gl_Position = vec4(screen.x / uViewportSize.x * 2.0 - 1.0, 1.0 - screen.y / uViewportSize.y * 2.0, 0.0, 1.0);

    vLocal = vec2(corner) * kTileTexels;
    vLight = vec4(lightAt(tile), lightAt(tile + ivec2(1, 0)), lightAt(tile + ivec2(0, 1)),
                  lightAt(tile + ivec2(1, 1)));
    vLook = texelFetch(uAppearance, tile, 0);
}
)glsl";

    // Composes the tile in one pass (ADR-0006, points 5-7): base tile, its animations, up to 3 masked
    // transition layers, then light.
    inline constexpr const char* kTerrainFragment = R"glsl(
layout(binding = 2) uniform sampler2DArray uTiles; // TileAtlas::layerTiles

uniform uint uKindTile[32];   // base tile id of every packed terrain kind (BASE_TERRAIN)
uniform uint uMaskLayer[20];  // texture layer of every mask image
uniform bool uMasksPresent;   // false: transition layers are skipped
uniform uint uTick;           // simulation tick, the global animation phase

in vec2 vLocal;
flat in vec4 vLight;
flat in uvec4 vLook;

out vec4 oColour;

// KaM Remake's light gradient G[i] = clamp(round(i * 1.0625 - 16), 0, 255), sampled nearest over 256 texels.
float lightCurve(float light) {
    float index = clamp(floor(light * 256.0), 0.0, 255.0);
    return clamp(round(index * 1.0625 - 16.0), 0.0, 255.0) / 255.0;
}

// Rotation r turns the tile image r quarter turns clockwise.
vec2 rotateLocal(vec2 p, int r) {
    if (r == 1) {
        return vec2(p.y, 32.0 - p.x);
    }
    if (r == 2) {
        return vec2(32.0 - p.x, 32.0 - p.y);
    }
    if (r == 3) {
        return vec2(32.0 - p.y, p.x);
    }
    return p;
}

// Nearest texel, no edge blend: lifted vertices sit at fractional texels, and any filtering there would smear
// the tile pixels. The clamp keeps the far edge (local 32) on the last texel.
vec4 tileTexel(uint layer, uint rotation) {
    vec2 uv = rotateLocal(vLocal, int(rotation));
    ivec2 texel = clamp(ivec2(floor(uv)), ivec2(0), ivec2(31));
    return texelFetch(uTiles, ivec3(texel, int(layer)), 0);
}

// Base tile ids past the uploaded ones show the last uploaded tile.
uint baseLayer(uint tileId) {
    return min(tileId, uBaseTileCount - 1u);
}

// ADR-0006, point 6: an owned corner (bit 0 NW, 1 NE, 2 SE, 3 SW) has alpha 1, the others
// 1 - blending / 15, interpolated linearly in the triangles NW-SW-SE and NW-SE-NE as KaM Remake draws them.
// `c` is the tile texel centre in 0..1, map orientation.
float cornerAlpha(uint corners, uint blending, vec2 c) {
    if (blending == 0u) {
        return 1.0;
    }
    float unowned = 1.0 - float(blending) / 15.0;
    float nw = (corners & 1u) != 0u ? 1.0 : unowned;
    float ne = (corners & 2u) != 0u ? 1.0 : unowned;
    float se = (corners & 4u) != 0u ? 1.0 : unowned;
    float sw = (corners & 8u) != 0u ? 1.0 : unowned;
    if (c.y >= c.x) {
        return nw * (1.0 - c.y) + sw * (c.y - c.x) + se * c.x;
    }
    return nw * (1.0 - c.x) + ne * (c.x - c.y) + se * c.y;
}

// Every animation layer of the tile described by `info`, in order, alpha-over; no corner alpha.
vec3 drawAnimations(vec3 colour, uint info, uint rotation) {
    uint at = info >> 4u;
    for (uint j = 0u; j < animLayerCount(info); ++j) {
        uint header = tileInfoWord(at);
        uint frames = max(header & 0xFFu, 1u);
        uint frameCount = header >> 8u;
        if (frameCount > 0u) {
            vec4 frame = tileTexel(tileInfoWord(at + 1u + (uTick / frames) % frameCount), rotation);
            colour = mix(colour, frame.rgb, frame.a);
        }
        at += 1u + frameCount;
    }
    return colour;
}

// The base tile's animations, else those of the first layer whose kind's base tile has some (KaM Remake's
// VBO path), mirrored by animationSource() in C++.
vec3 drawAnimationSource(vec3 colour, uint baseTile, uint baseRotation) {
    uint info = tileInfo(baseTile);
    uint rotation = baseRotation;
    if (animLayerCount(info) == 0u) {
        for (int i = 1; i < 4; ++i) {
            uint kind = vLook[i] & 31u;
            uint candidate = kind == 0u ? 0u : tileInfo(uKindTile[kind]);
            if (animLayerCount(candidate) != 0u) {
                info = candidate;
                rotation = (vLook[i] >> 10u) & 3u;
                break;
            }
        }
    }
    return drawAnimations(colour, info, rotation);
}

// Layer colour is its kind's base tile through the mask image, both turned by the layer's rotation. Pixel
// masks carry alpha in red, Gradient masks in alpha. KaM Remake ANDs a Gradient mask's colour into the tile
// when it bakes the transition sprite, but those masks are pure white (pinned by the real-data GPU test), so
// the tile colour is used as is. Kind 0 (Custom) is no layer.
vec3 drawLayers(vec3 colour, uint blending, vec2 centre) {
    for (int i = 1; i < 4; ++i) {
        uint layer = vLook[i];
        uint kind = layer & 31u;
        if (kind == 0u) {
            continue;
        }
        uint image = min((layer >> 5u) & 31u, 19u);
        uint rotation = (layer >> 10u) & 3u;
        vec4 tile = tileTexel(baseLayer(uKindTile[kind]), rotation);
        vec4 mask = tileTexel(uMaskLayer[image], rotation);
        float maskAlpha = image >= kFirstGradientImage ? mask.a : mask.r;
        colour = mix(colour, tile.rgb, maskAlpha * cornerAlpha(layer >> 12u, blending, centre));
    }
    return colour;
}

void main() {
    uint baseTile = vLook.x & 0x3FFu;
    uint baseRotation = (vLook.x >> 10u) & 3u;
    uint blending = vLook.x >> 12u;
    vec2 centre = clamp(floor(vLocal) + 0.5, 0.5, 31.5) / 32.0;

    vec3 colour = tileTexel(baseLayer(baseTile), baseRotation).rgb;
    colour = drawAnimationSource(colour, baseTile, baseRotation);
    if (uMasksPresent) {
        colour = drawLayers(colour, blending, centre);
    }

    // Light quantised per tile texel (deviations #8): the bilinear corner light at the texel centre.
    float light = mix(mix(vLight.x, vLight.y, centre.x), mix(vLight.z, vLight.w, centre.x), centre.y);
    // Remake draws light with blend (DST_COLOR, ONE) and shadow with (ZERO, ONE_MINUS_SRC_COLOR); one pass in
    // gamma space gives the same result.
    float brightness = light >= 0.0 ? 1.0 + lightCurve(light) : 1.0 - lightCurve(-light);
    oColour = vec4(clamp(colour * brightness, 0.0, 1.0), 1.0);
}
)glsl";

    // Hover highlight, drawn after the terrain: part 0 is the hovered tile's outline (a line loop over its
    // four corners), part 1 a small diamond on the selected vertex (a triangle fan). Corners are projected
    // exactly like kTerrainVertex, so the outline sits on the drawn heights.
    inline constexpr const char* kHighlightVertex = R"glsl(
layout(binding = 0) uniform usampler2D uHeights;

uniform ivec2 uTile;
uniform ivec2 uVertex;
uniform int uPart;
uniform vec2 uOrigin;
uniform float uZoom;
uniform vec2 uViewportSize;

const ivec2 kOutline[4] = ivec2[](ivec2(0, 0), ivec2(1, 0), ivec2(1, 1), ivec2(0, 1));
const vec2 kDiamond[4] = vec2[](vec2(0.0, -1.0), vec2(1.0, 0.0), vec2(0.0, 1.0), vec2(-1.0, 0.0));
const float kMarkerRadius = 4.0; // pixels

void main() {
    ivec2 vertex = uPart == 0 ? uTile + kOutline[gl_VertexID] : uVertex;
    vec2 texel = vec2(vertex) * kTileTexels - vec2(0.0, float(texelFetch(uHeights, vertex, 0).r) * kTexelsPerHeight);
    vec2 screen = uOrigin + texel * uZoom;
    // Lines through pixel centres rasterise to exactly one pixel per step instead of flickering between two.
    screen += uPart == 0 ? vec2(0.5) : kDiamond[gl_VertexID] * kMarkerRadius;
    gl_Position = vec4(screen.x / uViewportSize.x * 2.0 - 1.0, 1.0 - screen.y / uViewportSize.y * 2.0, 0.0, 1.0);
}
)glsl";

    inline constexpr const char* kHighlightFragment = R"glsl(
uniform vec4 uColour;

out vec4 oColour;

void main() {
    oColour = uColour;
}
)glsl";

}
