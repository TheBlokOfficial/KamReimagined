#pragma once

#include <kr/render/terrain_renderer.hpp>

#include <algorithm>
#include <string>

namespace kr::render {

    // The terrain's light value and fog shade, defined once for the terrain shader (which gets the constants
    // through lightConstantsGlsl() and fogShadingGlsl()) and the minimap, so the two cannot drift. The main
    // view maps the light through its own multiplicative curve (deviation #8); the curve is not shared.

    // KaM Remake UpdateLighting: Remake divides the slope by 22 in its height units; ours are scaled by
    // 17 / 10 (ADR-0004, point 10), so the divisor is 22 * 17 / 10 = 37.4.
    inline constexpr float kLightDivisor = 37.4F;
    // Water is lit more and slightly brighter overall.
    inline constexpr float kWaterLightScale = 1.3F;
    inline constexpr float kWaterLightBias = 0.1F;
    // The map border fades to black.
    inline constexpr float kEdgeLight = -1.0F;

    // The grey look of explored but not visible ground: darkened and desaturated.
    inline constexpr float kFogGreyBrightness = 0.6F;
    inline constexpr float kFogGreySaturation = 0.5F;

    // Light of a vertex, -1..1: light comes from the lower left, so a vertex above the mean of its south and
    // west neighbours is lit and one below it is shaded. `height` and the two neighbours are in sim height
    // units; `edge` is a vertex on the map border.
    [[nodiscard]] constexpr float vertexLight(float height, float southHeight, float westHeight, bool edge,
                                              bool water) noexcept {
        if (edge) {
            return kEdgeLight;
        }
        const float slope = height - (southHeight + westHeight) * 0.5F;
        float light = std::clamp(slope / kLightDivisor, -1.0F, 1.0F);
        if (water) {
            light = std::clamp(light * kWaterLightScale + kWaterLightBias, -1.0F, 1.0F);
        }
        return light;
    }

    struct ShadeColour {
        float r = 0.0F;
        float g = 0.0F;
        float b = 0.0F;
    };

    // The GLSL fogShade in C++: `explored` fades black to the result, `visible` (within explored) fades the
    // grey look to the plain colour. Channels 0..1.
    [[nodiscard]] constexpr ShadeColour fogShade(ShadeColour colour, float explored, float visible) noexcept {
        const float luma = colour.r * 0.299F + colour.g * 0.587F + colour.b * 0.114F;
        const auto grey = [&](float channel) {
            return (luma + (channel - luma) * kFogGreySaturation) * kFogGreyBrightness;
        };
        const float share = explored > 0.0F ? std::clamp(visible / explored, 0.0F, 1.0F) : 0.0F;
        const auto shade = [&](float channel) {
            return explored * (grey(channel) + (channel - grey(channel)) * share);
        };
        return {shade(colour.r), shade(colour.g), shade(colour.b)};
    }

    // The light constants as GLSL declarations, for the shader preamble.
    inline std::string lightConstantsGlsl() {
        return "const float kLightDivisor = " + std::to_string(kLightDivisor) +
               ";\nconst float kWaterLightScale = " + std::to_string(kWaterLightScale) +
               ";\nconst float kWaterLightBias = " + std::to_string(kWaterLightBias) +
               ";\nconst float kEdgeLight = " + std::to_string(kEdgeLight) + ";\n";
    }

}
