#pragma once

#include <kr/core/fixed.hpp>
#include <kr/core/random.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace kr::core {

    // How the lattice of a ValueNoise lies under the points. The default is along the axes from the
    // origin, which shows as rows and columns in whatever is cut from the field; turned, shifted and warped
    // it does not.
    struct NoiseLay {
        static constexpr std::int32_t kTurns = 8;

        std::int32_t turn = 0;    // 0: along the axes; 1..kTurns: rotated by one of as many angles
        std::int32_t offsetX = 0; // lattice points the lattice is shifted by, 0 or more
        std::int32_t offsetY = 0;
        std::int32_t warp = 0; // how far, in points, a second noise pushes each point aside at most
    };

    // One octave of value noise: random values 0..255 on a square lattice, smoothstep-interpolated between
    // them. Deterministic: a value depends on the key's seed, domain, salt and nonce, on the lay and on the
    // lattice point, never on the size asked for. The key's subject is ignored.
    class ValueNoise {
    public:
        // Covers the points 0..width - 1 by 0..height - 1, with lattice points `cellSize` apart.
        ValueNoise(RngKey key, std::int32_t cellSize, std::int32_t width, std::int32_t height,
                   const NoiseLay& lay = {})
            : m_turn(kRotations[static_cast<std::size_t>(lay.turn)]), m_cellSize(cellSize * m_turn.length),
              m_warp(lay.warp * m_turn.length) {
            m_firstX = floorDiv(-m_turn.sine * (height - 1) - m_warp, m_cellSize);
            m_firstY = floorDiv(-m_warp, m_cellSize);
            const std::int32_t lastX = floorDiv(m_turn.cosine * (width - 1) + m_warp, m_cellSize);
            const std::int32_t lastY =
                floorDiv(m_turn.sine * (width - 1) + m_turn.cosine * (height - 1) + m_warp, m_cellSize);
            m_latticeWidth = lastX - m_firstX + 2;
            const std::int32_t latticeHeight = lastY - m_firstY + 2;
            m_values.reserve(static_cast<std::size_t>(m_latticeWidth) *
                             static_cast<std::size_t>(latticeHeight));
            for (std::int32_t j = 0; j < latticeHeight; ++j) {
                for (std::int32_t i = 0; i < m_latticeWidth; ++i) {
                    // The subject packs the lattice coordinates, so values do not depend on the size.
                    const auto column = static_cast<std::uint32_t>(i + m_firstX + lay.offsetX) & 0xFFFFU;
                    const auto row = static_cast<std::uint32_t>(j + m_firstY + lay.offsetY) & 0xFFFFU;
                    key.subject = (row << 16U) | column;
                    RandomStream stream(key);
                    m_values.push_back(Fixed::fromInt(stream.below(256)));
                }
            }
            if (lay.warp > 0) {
                for (std::int32_t axis = 0; axis < 2; ++axis) {
                    RngKey aside = key;
                    aside.salt = static_cast<std::uint16_t>(key.salt ^ (0x2000U << axis));
                    const NoiseLay plain{.turn = 1 + (lay.turn + 2 + axis * 3) % NoiseLay::kTurns,
                                         .offsetX = lay.offsetX,
                                         .offsetY = lay.offsetY};
                    m_aside.emplace_back(aside, cellSize, width, height, plain);
                }
            }
        }

        // [0, 255] at Fixed resolution, for a point inside the covered area.
        [[nodiscard]] Fixed sample(std::int32_t x, std::int32_t y) const noexcept {
            std::int32_t u = m_turn.cosine * x - m_turn.sine * y;
            std::int32_t v = m_turn.sine * x + m_turn.cosine * y;
            if (m_warp > 0) {
                u += (m_aside[0].sample(x, y).toInt() - 128) * m_warp / 128;
                v += (m_aside[1].sample(x, y).toInt() - 128) * m_warp / 128;
            }
            const std::int32_t cx = floorDiv(u, m_cellSize);
            const std::int32_t cy = floorDiv(v, m_cellSize);
            const Fixed tx = smoothstep(Fixed::fromRatio(u - cx * m_cellSize, m_cellSize));
            const Fixed ty = smoothstep(Fixed::fromRatio(v - cy * m_cellSize, m_cellSize));
            const std::int32_t i = cx - m_firstX;
            const std::int32_t j = cy - m_firstY;
            const Fixed top = lerp(at(i, j), at(i + 1, j), tx);
            const Fixed bottom = lerp(at(i, j + 1), at(i + 1, j + 1), tx);
            return lerp(top, bottom, ty);
        }

    private:
        // A rotation by a right triangle of whole sides, so that turned points stay exact integers.
        struct Rotation {
            std::int32_t cosine;
            std::int32_t sine;
            std::int32_t length;
        };
        static constexpr std::array<Rotation, NoiseLay::kTurns + 1> kRotations{{{1, 0, 1},
                                                                                {4, 3, 5},
                                                                                {12, 5, 13},
                                                                                {8, 15, 17},
                                                                                {7, 24, 25},
                                                                                {3, 4, 5},
                                                                                {5, 12, 13},
                                                                                {15, 8, 17},
                                                                                {24, 7, 25}}};

        static std::int32_t floorDiv(std::int32_t value, std::int32_t by) noexcept {
            return value / by - (value % by < 0 ? 1 : 0);
        }
        static Fixed smoothstep(Fixed t) noexcept { return t * t * (Fixed::fromInt(3) - t * 2); }
        static Fixed lerp(Fixed a, Fixed b, Fixed t) noexcept { return a + (b - a) * t; }

        [[nodiscard]] Fixed at(std::int32_t i, std::int32_t j) const noexcept {
            return m_values[static_cast<std::size_t>(j) * static_cast<std::size_t>(m_latticeWidth) +
                            static_cast<std::size_t>(i)];
        }

        Rotation m_turn;
        std::int32_t m_cellSize; // in 1/m_turn.length of a point
        std::int32_t m_warp;     // the same
        std::int32_t m_firstX = 0;
        std::int32_t m_firstY = 0;
        std::int32_t m_latticeWidth = 0;
        std::vector<Fixed> m_values;
        std::vector<ValueNoise> m_aside; // empty without warp, else the push along u and along v
    };

}
