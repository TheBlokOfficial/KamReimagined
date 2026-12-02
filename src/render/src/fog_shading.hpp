#pragma once

#include <kr/render/terrain_renderer.hpp>

#include <string>

namespace kr::render {

    // GLSL shared by the terrain and the sprite fragment shaders: fogShade(colour, level) for a fog level in
    // 0..1 interpolated from the fog texture. Black at 0, the grey look (darkened, desaturated) at
    // kFogGreyLevel, the plain colour at 1; the level is interpolated before this map, never the colours.
    inline std::string fogShadingGlsl() {
        return "const float kFogGrey = " + std::to_string(static_cast<int>(kFogGreyLevel)) +
               ".0 / 255.0;\n"
               "const float kFogGreyBrightness = 0.6;\n"
               "const float kFogGreySaturation = 0.15;\n"
               "vec3 fogShade(vec3 colour, float level) {\n"
               "    float luma = dot(colour, vec3(0.299, 0.587, 0.114));\n"
               "    float above = clamp((level - kFogGrey) / (1.0 - kFogGrey), 0.0, 1.0);\n"
               "    float brightness = mix(kFogGreyBrightness * clamp(level / kFogGrey, 0.0, 1.0), 1.0, "
               "above);\n"
               "    float saturation = mix(kFogGreySaturation, 1.0, above);\n"
               "    return mix(vec3(luma), colour, saturation) * brightness;\n"
               "}\n";
    }

}
