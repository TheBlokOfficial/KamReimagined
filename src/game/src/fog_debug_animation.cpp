#include "fog_debug_animation.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace kr::game {

    namespace {

        constexpr float kNoiseSpread = 0.75F; // seconds the dissolve edge needs to cross the noise range
        constexpr float kNoiseFade = 0.25F;   // seconds one vertex takes once the edge reached it
        constexpr float kNoiseScale = 0.25F;  // noise cells per vertex
        constexpr float kNoiseDrift = 0.6F;   // noise cells per second

        float hash(std::int32_t x, std::int32_t y) {
            auto h = static_cast<std::uint32_t>(x) * 374761393U + static_cast<std::uint32_t>(y) * 668265263U;
            h = (h ^ (h >> 13)) * 1274126177U;
            return static_cast<float>((h ^ (h >> 16)) & 0xFFFFU) / 65535.0F;
        }

        // Value noise 0..1, smooth between lattice points.
        float valueNoise(float x, float y) {
            const float fx = std::floor(x);
            const float fy = std::floor(y);
            const auto ix = static_cast<std::int32_t>(fx);
            const auto iy = static_cast<std::int32_t>(fy);
            const float tx = (x - fx) * (x - fx) * (3.0F - 2.0F * (x - fx));
            const float ty = (y - fy) * (y - fy) * (3.0F - 2.0F * (y - fy));
            const float top = hash(ix, iy) + (hash(ix + 1, iy) - hash(ix, iy)) * tx;
            const float bottom = hash(ix, iy + 1) + (hash(ix + 1, iy + 1) - hash(ix, iy + 1)) * tx;
            return top + (bottom - top) * ty;
        }

        float fadeSeconds(FogVariant variant) {
            switch (variant) {
            case FogVariant::Fade100:
                return 0.1F;
            case FogVariant::Fade125:
                return 0.125F;
            case FogVariant::Fade250:
                return 0.25F;
            case FogVariant::Fade500:
                return 0.5F;
            case FogVariant::Fade1000:
                return 1.0F;
            default:
                return 0.0F;
            }
        }

        const char* variantName(FogVariant variant) {
            switch (variant) {
            case FogVariant::Instant:
                return "instant";
            case FogVariant::Fade100:
                return "fade 0.1 s";
            case FogVariant::Fade125:
                return "fade 0.125 s";
            case FogVariant::Fade250:
                return "fade 0.25 s";
            case FogVariant::Fade500:
                return "fade 0.5 s";
            case FogVariant::Fade1000:
                return "fade 1 s";
            case FogVariant::Noise:
                return "noise dissolve";
            case FogVariant::Count:
                break;
            }
            return "";
        }

    }

    bool FogAnimation::step(std::span<const std::uint8_t> target, std::int32_t vertexWidth,
                            std::int64_t nowNs, std::vector<std::uint8_t>& out) {
        const std::size_t count = target.size() / 2;
        const bool snap = m_vertices.size() != count;
        if (snap) {
            m_vertices.assign(count, {});
        }
        out.resize(count * 2);
        const float seconds = static_cast<float>(nowNs) * 1e-9F;
        bool moving = false;
        for (std::size_t i = 0; i < count; ++i) {
            Vertex& v = m_vertices[i];
            const std::uint8_t goal = target[i * 2];
            // Steady coverages of the level: any level above 0 is explored, only 255 is visible.
            const float goalExplored = goal > 0 ? 255.0F : 0.0F;
            const float goalVisible = goal == 255 ? 255.0F : 0.0F;
            if (snap) {
                v.explored = v.fromExplored = goalExplored;
                v.visible = v.fromVisible = goalVisible;
                v.target = goal;
            } else if (goal != v.target) {
                v.fromExplored = v.explored;
                v.fromVisible = v.visible;
                v.target = goal;
                v.transition = v.explored < 255.0F ? Explore : Grey;
                v.startNs = nowNs;
                const float x = static_cast<float>(i % static_cast<std::size_t>(vertexWidth));
                const float y = static_cast<float>(i / static_cast<std::size_t>(vertexWidth));
                v.delay = valueNoise(x * kNoiseScale + seconds * kNoiseDrift, y * kNoiseScale) * kNoiseSpread;
            }
            const float beforeExplored = v.explored;
            const float beforeVisible = v.visible;
            if (v.explored != goalExplored || v.visible != goalVisible) {
                const FogVariant variant = m_variant[v.transition];
                const float elapsed = static_cast<float>(nowNs - v.startNs) * 1e-9F;
                float t = 1.0F;
                if (variant == FogVariant::Noise) {
                    t = std::clamp((elapsed - v.delay) / kNoiseFade, 0.0F, 1.0F);
                } else if (variant != FogVariant::Instant) {
                    t = std::clamp(elapsed / fadeSeconds(variant), 0.0F, 1.0F);
                }
                if (t >= 1.0F) {
                    v.explored = goalExplored;
                    v.visible = goalVisible;
                } else {
                    v.explored = v.fromExplored + (goalExplored - v.fromExplored) * t;
                    v.visible = v.fromVisible + (goalVisible - v.fromVisible) * t;
                }
            }
            moving = moving || v.explored != beforeExplored || v.visible != beforeVisible;
            out[i * 2] = static_cast<std::uint8_t>(std::lround(v.explored));
            out[i * 2 + 1] = static_cast<std::uint8_t>(std::lround(v.visible));
        }
        return moving || snap;
    }

    void FogAnimation::cycle(Transition which) {
        m_variant[which] = static_cast<FogVariant>((static_cast<int>(m_variant[which]) + 1) %
                                                   static_cast<int>(FogVariant::Count));
    }

    std::string FogAnimation::panelText() const {
        return std::string("FOG [F10 explore: ") + variantName(m_variant[Explore]) +
               "] [F11 grey: " + variantName(m_variant[Grey]) + "]";
    }

}
