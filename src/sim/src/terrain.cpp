#include <kr/core/state_hasher.hpp>
#include <kr/sim/terrain.hpp>

#include <algorithm>

namespace kr::sim {

    namespace {

        std::int32_t clampEdge(std::int32_t edge) noexcept {
            assert(edge >= 1 && edge <= Terrain::kMaxEdge && "Terrain: map edge out of range");
            return std::clamp(edge, std::int32_t{1}, Terrain::kMaxEdge);
        }

    }

    Terrain::Terrain(std::int32_t width, std::int32_t height)
        : m_width(clampEdge(width)), m_height(clampEdge(height)),
          m_heights(static_cast<std::size_t>(vertexWidth()) * static_cast<std::size_t>(vertexHeight()), 0),
          m_kinds(m_heights.size(), static_cast<std::uint8_t>(TerrainKind::Grass)) {
    }

    void Terrain::setVertexHeight(std::int32_t x, std::int32_t y, std::uint8_t height) noexcept {
        assert(height <= kMaxHeight && "Terrain: height out of range");
        m_heights[vertexIndex(x, y)] = std::min(height, kMaxHeight);
    }

    void Terrain::setVertexKind(std::int32_t x, std::int32_t y, TerrainKind kind) noexcept {
        m_kinds[vertexIndex(x, y)] = static_cast<std::uint8_t>(kind);
    }

    void Terrain::hashState(core::StateHasher& hasher) const noexcept {
        // Dimensions first, so two maps with the same byte count but a different shape never collide
        // trivially.
        hasher.add(m_width);
        hasher.add(m_height);
        hasher.addBytes(std::as_bytes(std::span{m_heights}));
        hasher.addBytes(std::as_bytes(std::span{m_kinds}));
    }

}
