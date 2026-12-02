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
               "}\n";
    }

}
