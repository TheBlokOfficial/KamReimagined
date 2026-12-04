#pragma once

#include <kr/render/terrain_renderer.hpp>
#include <kr/render/terrain_shading.hpp>

#include <string>

namespace kr::render {

    // GLSL shared by the terrain and the sprite fragment shaders. fogShade(colour, explored, visible) takes
    // the two coverages 0..1, each interpolated before this map, never the colours: explored fades black to
    // the result, visible fades the grey look (darkened, desaturated) to the plain colour. Visible always
    // lies inside explored, so visible against unexplored fades colour straight to black with no grey band.
    // The fog texture holds the two coverages per vertex (R explored, G visible, TerrainRenderer::setFog),
    // continuous while the fog animation runs, so every shade in between is reached.
    inline std::string fogShadingGlsl() {
        return "const float kFogGrey = " + std::to_string(static_cast<int>(kFogGreyLevel)) +
               ".0 / 255.0;\n"
               "const float kFogGreyBrightness = " +
               std::to_string(kFogGreyBrightness) +
               ";\n"
               "const float kFogGreySaturation = " +
               std::to_string(kFogGreySaturation) +
               ";\n"
               "vec3 fogShade(vec3 colour, float explored, float visible) {\n"
               "    float luma = dot(colour, vec3(0.299, 0.587, 0.114));\n"
               "    vec3 grey = mix(vec3(luma), colour, kFogGreySaturation) * kFogGreyBrightness;\n"
               "    float share = explored > 0.0 ? clamp(visible / explored, 0.0, 1.0) : 0.0;\n"
               "    return explored * mix(grey, colour, share);\n"
               "}\n"
               // The four vertex coverages of a tile (NW, NE, SW, SE) at the point uv (0..1) of the tile,
               // linear over the triangle uv falls in. The diagonal joins the two corners whose levels
               // (0, kFogGrey, 1 in steady states) differ least, so a lone odd corner gets its own triangle;
               // a tie keeps the NW-SE diagonal. Returns (explored, visible), both interpolated with the same
               // weights.
               "vec2 fogAtPoint(vec4 explored, vec4 visible, vec2 uv) {\n"
               "    vec4 corners = explored * kFogGrey + visible * (1.0 - kFogGrey);\n"
               "    float u = uv.x;\n"
               "    float v = uv.y;\n"
               "    vec4 w;\n"
               "    if (abs(corners.x - corners.w) <= abs(corners.y - corners.z)) {\n"
               "        w = u >= v ? vec4(1.0 - u, u - v, 0.0, v) : vec4(1.0 - v, 0.0, v - u, u);\n"
               "    } else {\n"
               "        w = u + v <= 1.0 ? vec4(1.0 - u - v, u, v, 0.0) : vec4(0.0, 1.0 - v, 1.0 - u, u + v "
               "- 1.0);\n"
               "    }\n"
               "    return vec2(dot(w, explored), dot(w, visible));\n"
               "}\n";
    }

}
