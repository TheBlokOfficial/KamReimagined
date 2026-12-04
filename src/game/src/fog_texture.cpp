#include <kr/game/fog_texture.hpp>
#include <kr/render/terrain_renderer.hpp>

#include <algorithm>
#include <cstddef>

namespace kr::game {

    void buildFogVertices(const sim::FogState& fog, std::uint8_t hand, std::int32_t width,
                          std::int32_t height, FogBuffers& out) {
        const auto w = static_cast<std::size_t>(std::max(width, 0));
        const auto h = static_cast<std::size_t>(std::max(height, 0));
        const std::size_t vertexW = w + 1;
        out.visibleTiles.assign(w * h, 0);
        out.exploredTiles.assign(w * h, 0);
        out.vertices.assign(vertexW * (h + 1) * 2, 0);
        // Tile levels first, then each vertex takes the minimum of its on-map tiles, so a corner is lit only
        // where plans are accepted (a tile is explored when any of its corners is revealed). A vertex at 255
        // is exactly sim::allTilesAtVertex over isVisible (FogState::isVertexLit), the rule houses are seen
        // by.
        std::vector<std::uint8_t> levels(w * h, 0);
        for (std::int32_t y = 0; y < height; ++y) {
            for (std::int32_t x = 0; x < width; ++x) {
                const std::size_t index = static_cast<std::size_t>(y) * w + static_cast<std::size_t>(x);
                if (fog.isVisible(hand, {x, y})) {
                    levels[index] = 255;
                    out.visibleTiles[index] = 1;
                    out.exploredTiles[index] = 1;
                } else if (fog.isExplored(hand, {x, y})) {
                    levels[index] = render::kFogGreyLevel;
                    out.exploredTiles[index] = 1;
                }
            }
        }
        for (std::size_t vy = 0; vy <= h; ++vy) {
            for (std::size_t vx = 0; vx <= w; ++vx) {
                std::uint8_t level = 255;
                for (std::size_t ty = vy == 0 ? 0 : vy - 1; ty <= vy && ty < h; ++ty) {
                    for (std::size_t tx = vx == 0 ? 0 : vx - 1; tx <= vx && tx < w; ++tx) {
                        level = std::min(level, levels[ty * w + tx]);
                    }
                }
                out.vertices[(vy * vertexW + vx) * 2] = level;
            }
        }
    }

}
