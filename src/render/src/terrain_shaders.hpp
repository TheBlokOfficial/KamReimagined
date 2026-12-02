#pragma once

// GLSL of the terrain pass. Kept beside the renderer as string literals: the shaders are small, tied to the
// renderer's uniform layout, and embedding them means the game ships no loose shader files.

namespace kr::render::shaders {

    // Every shader below starts with a preamble that the renderer builds from the C++ constants: the
    // `#version` line and `kTileTexels`, `kTexelsPerHeight` (terrain_renderer.hpp), so the drawn lift and the
    // picker's lift share one definition; `kTileInfoRowWords`, `kFirstGradientImage`, `kTileInfoOffsetShift`
    // (terrain_atlas.hpp); `kOverlayLayerMask`, `kOverlayRotationShift` (the overlay texel layout,
    // terrain_renderer.cpp).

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
layout(binding = 4) uniform usampler2D uOverlays;   // R16UI, W x H tiles: overlay picture, 0 = none
layout(binding = 5) uniform sampler2D uFog;         // RG8, (W + 1) x (H + 1) vertices: R fog level

uniform ivec2 uMapSize;    // in tiles
uniform ivec2 uFirstTile;   // top-left tile of the drawn range
uniform int uRangeWidth;    // tiles per drawn row
uniform vec2 uOrigin;       // screen pixel of map texel (0, 0), y down
uniform float uTexelScale;  // screen pixels per texel, any positive value (TerrainCamera::texelScale)
uniform vec2 uViewportSize; // pixels

out vec2 vLocal;      // tile-local texel coordinate, 0..32, map orientation
flat out vec4 vLight; // corner lights: top-left, top-right, bottom-left, bottom-right
flat out uvec4 vLook; // packed TileLook
flat out uint vOverlay;
flat out vec4 vFog;   // corner fog levels, same order as vLight; interpolated per texel in the fragment stage

// Two triangles split along the NW-SE diagonal, as in KaM Remake.
const ivec2 kCorners[6] = ivec2[](ivec2(0, 0), ivec2(1, 0), ivec2(1, 1), ivec2(0, 0), ivec2(1, 1), ivec2(0, 1));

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
    vec2 screen = uOrigin + texel * uTexelScale;
    gl_Position = vec4(screen.x / uViewportSize.x * 2.0 - 1.0, 1.0 - screen.y / uViewportSize.y * 2.0, 0.0, 1.0);

    vLocal = vec2(corner) * kTileTexels;
    vLight = vec4(lightAt(tile), lightAt(tile + ivec2(1, 0)), lightAt(tile + ivec2(0, 1)),
                  lightAt(tile + ivec2(1, 1)));
    vLook = texelFetch(uAppearance, tile, 0);
    vOverlay = texelFetch(uOverlays, tile, 0).r;
    vFog = vec4(texelFetch(uFog, tile, 0).r, texelFetch(uFog, tile + ivec2(1, 0), 0).r,
                texelFetch(uFog, tile + ivec2(0, 1), 0).r, texelFetch(uFog, tile + ivec2(1, 1), 0).r);
}
)glsl";

    // Composes the tile in one pass (ADR-0006, points 5-7): base tile, its animations, up to 3 masked
    // transition layers, the overlay (all averaged over the pixel's footprint where heights squeeze the
    // tile), then light.
    inline constexpr const char* kTerrainFragment = R"glsl(
layout(binding = 2) uniform sampler2DArray uTiles; // TileAtlas::layerTiles

uniform uint uKindTile[32];   // base tile id of every packed terrain kind (BASE_TERRAIN)
uniform uint uMaskLayer[20];  // texture layer of every mask image
uniform bool uMasksPresent;   // false: transition layers are skipped
uniform uint uTick;           // simulation tick, the global animation phase

in vec2 vLocal;
flat in vec4 vLight;
flat in uvec4 vLook;
flat in uint vOverlay;
flat in vec4 vFog;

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

// Nearest texel at tile-local point `local`, no edge blend: lifted vertices sit at fractional texels, and any
// filtering there would smear the tile pixels. The clamp keeps the far edge (local 32) on the last texel.
vec4 tileTexel(uint layer, uint rotation, vec2 local) {
    vec2 uv = rotateLocal(local, int(rotation));
    ivec2 texel = clamp(ivec2(floor(uv)), ivec2(0), ivec2(31));
    return texelFetch(uTiles, ivec3(texel, int(layer)), 0);
}

// Tile texel centre of `local` in 0..1, map orientation: where corner alpha and light are evaluated.
vec2 texelCentre(vec2 local) {
    return clamp(floor(local) + 0.5, 0.5, 31.5) / 32.0;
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

// Every animation layer of the tile described by `info`, in order, alpha-over; no corner alpha. The layers
// are the tile's extra words in TileAtlas::tileInfo.
vec3 drawAnimations(vec3 colour, uint info, uint rotation, vec2 local) {
    uint at = info >> kTileInfoOffsetShift;
    for (uint j = 0u; j < animLayerCount(info); ++j) {
        uint header = tileInfoWord(at);
        uint frames = max(header & 0xFFu, 1u);
        uint frameCount = header >> 8u;
        if (frameCount > 0u) {
            vec4 frame = tileTexel(tileInfoWord(at + 1u + (uTick / frames) % frameCount), rotation, local);
            colour = mix(colour, frame.rgb, frame.a);
        }
        at += 1u + frameCount;
    }
    return colour;
}

// Whose animations the tile draws, as (tileInfo word, rotation): the base tile's, else those of the first
// layer whose kind's base tile has some (KaM Remake's VBO path), mirrored by animationSource() in C++.
uvec2 animationSource(uint baseTile, uint baseRotation) {
    uint info = tileInfo(baseTile);
    if (animLayerCount(info) != 0u) {
        return uvec2(info, baseRotation);
    }
    for (int i = 1; i < 4; ++i) {
        uint kind = vLook[i] & 31u;
        uint candidate = kind == 0u ? 0u : tileInfo(uKindTile[kind]);
        if (animLayerCount(candidate) != 0u) {
            return uvec2(candidate, (vLook[i] >> 10u) & 3u);
        }
    }
    return uvec2(0u, 0u);
}

// The unlit base tile colour at tile-local point `local`: base tile and its animations.
vec3 baseAt(vec2 local, uvec2 animation) {
    vec3 colour = tileTexel(baseLayer(vLook.x & 0x3FFu), (vLook.x >> 10u) & 3u, local).rgb;
    return drawAnimations(colour, animation.x, animation.y, local);
}

// Layer colour is its kind's base tile through the mask image, both turned by the layer's rotation. Pixel
// masks carry alpha in red, Gradient masks in alpha. KaM Remake ANDs a Gradient mask's colour into the tile
// when it bakes the transition sprite, but those masks are pure white (pinned by the real-data GPU test), so
// the tile colour is used as is. Kind 0 (Custom) is no layer.
vec3 drawLayers(vec3 colour, uint blending, vec2 local) {
    vec2 centre = texelCentre(local);
    for (int i = 1; i < 4; ++i) {
        uint layer = vLook[i];
        uint kind = layer & 31u;
        if (kind == 0u) {
            continue;
        }
        uint image = min((layer >> 5u) & 31u, 19u);
        uint rotation = (layer >> 10u) & 3u;
        vec3 tile = tileTexel(baseLayer(uKindTile[kind]), rotation, local).rgb;
        vec4 mask = tileTexel(uMaskLayer[image], rotation, local);
        float maskAlpha = image >= kFirstGradientImage ? mask.a : mask.r;
        colour = mix(colour, tile, maskAlpha * cornerAlpha(layer >> 12u, blending, centre));
    }
    return colour;
}

// The road or dig stage over the composed tile, nearest per texel, straight alpha from the tileset, before
// light (tile-overlays.md, sections 1.3, 1.4).
vec3 drawOverlay(vec3 colour, vec2 local) {
    if (vOverlay == 0u) {
        return colour;
    }
    vec4 texel = tileTexel(vOverlay & kOverlayLayerMask, (vOverlay >> kOverlayRotationShift) & 3u, local);
    return mix(colour, texel.rgb, texel.a);
}

// The unlit tile colour at tile-local point `local`: base tile, its animations, the transition layers, then
// the overlay. Water is sampled nearest like any other tile, as KaM Remake draws it.
vec3 composeAt(vec2 local, uvec2 animation) {
    vec3 colour = baseAt(local, animation);
    if (uMasksPresent) {
        colour = drawLayers(colour, vLook.x >> 12u, local);
    }
    return drawOverlay(colour, local);
}

// Samples per screen axis for a pixel whose footprint in the tile is the parallelogram spanned by `stepX`
// and `stepY` (texels per pixel). A footprint of at most one texel each way is nearest-sampled once, which
// keeps KaM's grainy texel-per-pixel look; a tile squeezed by its heights would skip texels, so its pixels
// average a grid of samples over the footprint.
const float kNearestFootprint = 1.0 + 1.0 / 32.0;
const int kMaxFootprintSamples = 3;

int footprintSamples(vec2 stepX, vec2 stepY) {
    vec2 extent = abs(stepX) + abs(stepY);
    float texels = max(extent.x, extent.y);
    return texels <= kNearestFootprint ? 1 : min(int(ceil(texels * 2.0)), kMaxFootprintSamples);
}

// Light quantised per tile texel (deviations #8): the bilinear corner light at the centre of the texel at
// `local`. Remake draws light with blend (DST_COLOR, ONE) and shadow with (ZERO, ONE_MINUS_SRC_COLOR); one
// pass in gamma space gives the same result.
float brightnessAt(vec2 local) {
    vec2 centre = texelCentre(local);
    float light = mix(mix(vLight.x, vLight.y, centre.x), mix(vLight.z, vLight.w, centre.x), centre.y);
    return light >= 0.0 ? 1.0 + lightCurve(light) : 1.0 - lightCurve(-light);
}

// Fog level quantised per tile texel like the light (deviations #8, #12): linear over the triangle the texel
// centre falls in. The quad's diagonal joins the two corners that differ least, so a lone odd corner gets its
// own triangle; a tie keeps the NW-SE diagonal.
// Returns (explored, visible), both interpolated with the same triangle weights: a corner is explored when
// its level is above 0 and visible at 255.
vec2 fogAt(vec2 local) {
    vec2 centre = texelCentre(local);
    float u = centre.x;
    float v = centre.y;
    vec4 w;
    if (abs(vFog.x - vFog.w) <= abs(vFog.y - vFog.z)) {
        w = u >= v ? vec4(1.0 - u, u - v, 0.0, v) : vec4(1.0 - v, 0.0, v - u, u);
    } else {
        w = u + v <= 1.0 ? vec4(1.0 - u - v, u, v, 0.0) : vec4(0.0, 1.0 - v, 1.0 - u, u + v - 1.0);
    }
    vec4 explored = vec4(greaterThan(vFog, vec4(0.0)));
    vec4 visible = vec4(greaterThanEqual(vFog, vec4(0.999)));
    return vec2(dot(w, explored), dot(w, visible));
}

// The unlit colour of a pixel sampled at tile-local point `local`, footprint `stepX`, `stepY`: the
// footprint's samples, each nearest.
vec3 footprintAt(vec2 local, vec2 stepX, vec2 stepY, uvec2 animation) {
    vec3 colour = vec3(0.0);
    int samples = footprintSamples(stepX, stepY);
    for (int j = 0; j < samples; ++j) {
        for (int i = 0; i < samples; ++i) {
            vec2 offset = stepX * ((float(i) + 0.5) / float(samples) - 0.5) +
                          stepY * ((float(j) + 0.5) / float(samples) - 0.5);
            colour += composeAt(local + offset, animation);
        }
    }
    return colour / float(samples * samples);
}

void main() {
    // vLocal is affine within a triangle, so its screen derivatives are the triangle's exact texel steps.
    vec2 stepX = dFdx(vLocal);
    vec2 stepY = dFdy(vLocal);
    uvec2 animation = animationSource(vLook.x & 0x3FFu, (vLook.x >> 10u) & 3u);
    vec3 colour = footprintAt(vLocal, stepX, stepY, animation);
    vec3 lit = clamp(colour * brightnessAt(vLocal), 0.0, 1.0);
    vec2 fog = fogAt(vLocal);
    oColour = vec4(fogShade(lit, fog.x, fog.y), 1.0);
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
uniform float uTexelScale;
uniform vec2 uViewportSize;

const ivec2 kOutline[4] = ivec2[](ivec2(0, 0), ivec2(1, 0), ivec2(1, 1), ivec2(0, 1));
const vec2 kDiamond[4] = vec2[](vec2(0.0, -1.0), vec2(1.0, 0.0), vec2(0.0, 1.0), vec2(-1.0, 0.0));
const float kMarkerRadius = 4.0; // pixels
// Part 2 is the thick outline: four edge quads of six vertices, corner order (along, side) per triangle.
const ivec2 kQuad[6] = ivec2[](ivec2(0, -1), ivec2(1, -1), ivec2(0, 1), ivec2(0, 1), ivec2(1, -1), ivec2(1, 1));

uniform float uLineWidth; // pixels, part 2 only

uniform vec4 uLine; // part 3: from and to in lifted texels

out float vCover; // signed pixel distance from the line axis, part 2 only
out float vAlong; // pixel distance from the line's start, part 3 only

vec2 cornerScreen(ivec2 vertex) {
    vec2 texel = vec2(vertex) * kTileTexels - vec2(0.0, float(texelFetch(uHeights, vertex, 0).r) * kTexelsPerHeight);
    return uOrigin + texel * uTexelScale;
}

void main() {
    vCover = 0.0;
    vAlong = 0.0;
    vec2 screen;
    if (uPart == 3) {
        vec2 from = uOrigin + uLine.xy * uTexelScale;
        vec2 to = uOrigin + uLine.zw * uTexelScale;
        screen = (gl_VertexID == 0 ? from : to) + vec2(0.5);
        vAlong = float(gl_VertexID) * length(to - from);
    } else if (uPart == 2) {
        // Wide GL lines do not exist in core profile: expand each edge in screen space, a half width past both
        // ends so the corners overlap and close, plus a pixel of soft edge (what GL_LINE_SMOOTH gives).
        int edge = gl_VertexID / 6;
        ivec2 quad = kQuad[gl_VertexID % 6];
        vec2 from = cornerScreen(uTile + kOutline[edge]);
        vec2 to = cornerScreen(uTile + kOutline[(edge + 1) % 4]);
        vec2 along = normalize(to - from);
        float half_ = uLineWidth * 0.5;
        float reach = half_ + 1.0;
        screen = (quad.x == 0 ? from - along * half_ : to + along * half_) + vec2(-along.y, along.x) * float(quad.y) * reach;
        vCover = float(quad.y) * reach;
    } else if (uPart == 0) {
        // Lines through pixel centres rasterise to exactly one pixel per step instead of flickering between two.
        screen = cornerScreen(uTile + kOutline[gl_VertexID]) + vec2(0.5);
    } else {
        screen = cornerScreen(uVertex) + kDiamond[gl_VertexID] * kMarkerRadius;
    }
    gl_Position = vec4(screen.x / uViewportSize.x * 2.0 - 1.0, 1.0 - screen.y / uViewportSize.y * 2.0, 0.0, 1.0);
}
)glsl";

    inline constexpr const char* kHighlightFragment = R"glsl(
uniform vec4 uColour;
uniform int uPart;
uniform float uLineWidth;

in float vCover;
in float vAlong;

out vec4 oColour;

void main() {
    if (uPart == 3 && mod(vAlong, 16.0) >= 8.0) {
        discard;
    }
    float cover = uPart == 2 ? clamp(uLineWidth * 0.5 + 0.5 - abs(vCover),0.0, 1.0) : 1.0;
    oColour = vec4(uColour.rgb, uColour.a * cover);
}
)glsl";

}
