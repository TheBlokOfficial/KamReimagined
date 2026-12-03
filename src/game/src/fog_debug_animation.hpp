#pragma once

// TEMPORARY (ADR-0029 S8): fog transition animation variants and their debug panel, for the owner to pick
// one combination. Once picked, delete this file pair, its use in GameSession (m_fogAnimation, updateFog) and
// MatchScreen (F9..F11), and keep the chosen variant as plain code. Render-only: the sim never sees it.

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace kr::game {

    enum class FogVariant : std::uint8_t { Instant, Fade250, Fade500, Fade1000, Noise };

    class FogAnimation {
    public:
        // The two separately animated transitions.
        enum Transition : std::size_t { Explore = 0, Grey = 1 };

        // Moves the shown levels toward `target` (R of the RG8 vertex buffer built by buildFogVertices).
        // Writes RG8 to `out`: R the animated level, G the per-vertex noise phase. Returns true when
        // a shown level changed, so the caller uploads only then.
        bool step(std::span<const std::uint8_t> target, std::int32_t vertexWidth, std::int64_t nowNs,
                  std::vector<std::uint8_t>& out);
        // Drops the state: the next step shows the target at once (hand change).
        void reset() { m_vertices.clear(); }

        void cycle(Transition which);
        void togglePanel() { m_panel = !m_panel; }
        [[nodiscard]] bool panelOpen() const noexcept { return m_panel; }
        [[nodiscard]] std::string panelText() const;

    private:
        struct Vertex {
            float shown = 0.0F;
            float from = 0.0F;
            std::uint8_t target = 0;
            std::int64_t startNs = 0;
            float delay = 0.0F; // seconds, noise dissolve
        };

        std::vector<Vertex> m_vertices;
        FogVariant m_variant[2] = {FogVariant::Fade500, FogVariant::Fade500};
        bool m_panel = false;
    };

}
