#pragma once

#include <kr/render/terrain_renderer.hpp>

#include <string>

namespace kr::render {

    // GLSL shared by the terrain and the sprite fragment shaders. fogShade(colour, explored, visible) takes
    // the two coverages 0..1, each interpolated before this map, never the colours: explored fades black to
    // the result, visible fades the grey look (darkened, desaturated) to the plain colour. Visible always
    // lies inside explored, so visible against unexplored fades colour straight to black with no grey band.
    // fogShadeLevel(colour, level) is the same for a single per-tile level (0, kFogGreyLevel, 255
    // interpolated).
    inline std::string fogShadingGlsl() {
        return "const float kFogGrey = " + std::to_string(static_cast<int>(kFogGreyLevel)) +
               ".0 / 255.0;\n"
               "const float kFogGreyBrightness = 0.6;\n"
               "const float kFogGreySaturation = 0.5;\n"
               "vec3 fogShade(vec3 colour, float explored, float visible) {\n"
               "    float luma = dot(colour, vec3(0.299, 0.587, 0.114));\n"
               "    vec3 grey = mix(vec3(luma), colour, kFogGreySaturation) * kFogGreyBrightness;\n"
               "    float share = explored > 0.0 ? clamp(visible / explored, 0.0, 1.0) : 0.0;\n"
               "    return explored * mix(grey, colour, share);\n"
               "}\n"
               "vec3 fogShadeLevel(vec3 colour, float level) {\n"
               "    return fogShade(colour, clamp(level / kFogGrey, 0.0, 1.0),\n"
               "                    clamp((level - kFogGrey) / (1.0 - kFogGrey), 0.0, 1.0));\n"
               "}\n"
               // The four vertex levels of a tile (NW, NE, SW, SE) at the point uv (0..1) of the tile, linear
               // over the triangle uv falls in. The diagonal joins the two corners that differ least, so a
               // lone odd corner gets its own triangle; a tie keeps the NW-SE diagonal. Returns (explored,
               // visible), both interpolated with the same weights: a corner is explored above 0 and visible
               // at 255.
               "vec2 fogAtPoint(vec4 corners, vec2 uv) {\n"
               "    float u = uv.x;\n"
               "    float v = uv.y;\n"
               "    vec4 w;\n"
               "    if (abs(corners.x - corners.w) <= abs(corners.y - corners.z)) {\n"
               "        w = u >= v ? vec4(1.0 - u, u - v, 0.0, v) : vec4(1.0 - v, 0.0, v - u, u);\n"
               "    } else {\n"
               "        w = u + v <= 1.0 ? vec4(1.0 - u - v, u, v, 0.0) : vec4(0.0, 1.0 - v, 1.0 - u, u + v "
               "- 1.0);\n"
               "    }\n"
               "    vec4 explored = vec4(greaterThan(corners, vec4(0.0)));\n"
               "    vec4 visible = vec4(greaterThanEqual(corners, vec4(0.999)));\n"
               "    return vec2(dot(w, explored), dot(w, visible));\n"
               "}\n";
    }

}
