#pragma once

// GLSL of the terrain pass. Kept beside the renderer as string literals: the shaders are small, tied to the
// renderer's uniform layout, and embedding them means the game ships no loose shader files.

namespace kr::render::shaders {

    // Every shader below starts with a preamble that the renderer builds from the C++ constants: the
    // `#version` line and `kTileTexels`, `kTexelsPerHeight` (terrain_renderer.hpp), so the drawn lift and the
    // picker's lift share one definition.

    // One tile = 6 vertices (two triangles), pulled from gl_VertexID over the visible tile rectangle. Each
    // vertex's screen position comes only from its integer grid coordinate and its height texel, so the
    // corners shared by neighbouring tiles land on bit-identical positions and the mesh has no cracks.
    inline constexpr const char* kTerrainVertex = R"glsl(
layout(binding = 0) uniform usampler2D uHeights;    // R8UI, (W + 1) x (H + 1) vertices
layout(binding = 1) uniform usampler2D uAppearance; // R16UI, W x H tiles: tile id | rotation << 14

uniform ivec2 uMapSize;     // in tiles
uniform ivec2 uFirstTile;   // top-left tile of the drawn range
uniform int uRangeWidth;    // tiles per drawn row
uniform vec2 uOrigin;       // screen pixel of map texel (0, 0), y down
uniform float uZoom;        // screen pixels per texel, a whole number
uniform vec2 uViewportSize; // pixels

out vec2 vLocal;      // tile-local texel coordinate, 0..32, map orientation
flat out vec4 vLight; // corner lights: top-left, top-right, bottom-left, bottom-right
flat out int vLayer;
flat out int vRotation;

const ivec2 kCorners[6] = ivec2[](ivec2(0, 0), ivec2(1, 0), ivec2(0, 1), ivec2(1, 0), ivec2(1, 1), ivec2(0, 1));

float heightAt(ivec2 vertex) {
    return float(texelFetch(uHeights, vertex, 0).r);
}

// KaM Remake UpdateLighting: light comes from the lower left, so a vertex above the mean of its south and west
// neighbours is lit and one below it is shaded; the map border fades to black. Remake divides by 22 in its
// height units; ours are scaled by 17 / 10 (ADR-0004, point 10), so the divisor is 22 * 17 / 10 = 37.4.
float lightAt(ivec2 vertex) {
    if (vertex.x == 0 || vertex.y == 0 || vertex.x == uMapSize.x || vertex.y == uMapSize.y) {
        return -1.0;
    }
    float slope = heightAt(vertex) - (heightAt(vertex + ivec2(0, 1)) + heightAt(vertex - ivec2(1, 0))) * 0.5;
    return clamp(slope / 37.4, -1.0, 1.0);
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
    uint appearance = texelFetch(uAppearance, tile, 0).r;
    vLayer = int(appearance & 0x3FFFu);
    vRotation = int(appearance >> 14u);
}
)glsl";

    inline constexpr const char* kTerrainFragment = R"glsl(
layout(binding = 2) uniform sampler2DArray uTiles; // one 32 x 32 layer per tile id

in vec2 vLocal;
flat in vec4 vLight;
flat in int vLayer;
flat in int vRotation;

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

void main() {
    // Nearest texel, no edge blend: lifted vertices sit at fractional texels, and any filtering there would
    // smear the tile pixels. The clamp keeps the far edge (local 32) on the last texel.
    vec2 uv = rotateLocal(vLocal, vRotation);
    ivec2 texel = clamp(ivec2(floor(uv)), ivec2(0), ivec2(31));
    vec3 colour = texelFetch(uTiles, ivec3(texel, vLayer), 0).rgb;

    // Light quantised per tile texel (deviations #8): the bilinear corner light at the texel centre.
    vec2 centre = clamp(floor(vLocal) + 0.5, 0.5, 31.5) / 32.0;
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
