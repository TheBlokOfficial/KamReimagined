#pragma once

#include <kr/core/fixed.hpp>
#include <kr/core/random.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace kr::core {

    // One octave of value noise: random values 0..255 on a square lattice, smoothstep-interpolated between
    // them. Deterministic: a value depends on the key's seed, domain, salt and nonce and on the lattice
    // point, never on the size asked for. The key's subject is ignored.
    class ValueNoise {
    public:
        // Covers the points 0..width - 1 by 0..height - 1, with lattice points `cellSize` apart.
        ValueNoise(RngKey key, std::int32_t cellSize, std::int32_t width, std::int32_t height)
            : m_cellSize(cellSize), m_latticeWidth((width - 1) / cellSize + 2) {
            const std::int32_t latticeHeight = (height - 1) / cellSize + 2;
            m_values.reserve(static_cast<std::size_t>(m_latticeWidth) *
                             static_cast<std::size_t>(latticeHeight));
            for (std::int32_t j = 0; j < latticeHeight; ++j) {
                for (std::int32_t i = 0; i < m_latticeWidth; ++i) {
                    // The subject packs the lattice coordinates, so values do not depend on the size.
                    key.subject = (static_cast<std::uint32_t>(j) << 16U) | static_cast<std::uint32_t>(i);
                    RandomStream stream(key);
                    m_values.push_back(Fixed::fromInt(stream.below(256)));
                }
            }
        }

        // [0, 255] at Fixed resolution, for a point inside the covered area.
        [[nodiscard]] Fixed sample(std::int32_t x, std::int32_t y) const noexcept {
            const std::int32_t cx = x / m_cellSize;
            const std::int32_t cy = y / m_cellSize;
            const Fixed tx = smoothstep(Fixed::fromRatio(x % m_cellSize, m_cellSize));
            const Fixed ty = smoothstep(Fixed::fromRatio(y % m_cellSize, m_cellSize));
            const Fixed top = lerp(at(cx, cy), at(cx + 1, cy), tx);
            const Fixed bottom = lerp(at(cx, cy + 1), at(cx + 1, cy + 1), tx);
            return lerp(top, bottom, ty);
        }

    private:
        static Fixed smoothstep(Fixed t) noexcept { return t * t * (Fixed::fromInt(3) - t * 2); }
        static Fixed lerp(Fixed a, Fixed b, Fixed t) noexcept { return a + (b - a) * t; }

        [[nodiscard]] Fixed at(std::int32_t i, std::int32_t j) const noexcept {
            return m_values[static_cast<std::size_t>(j) * static_cast<std::size_t>(m_latticeWidth) +
                            static_cast<std::size_t>(i)];
        }

        std::int32_t m_cellSize;
        std::int32_t m_latticeWidth;
        std::vector<Fixed> m_values;
    };

}
