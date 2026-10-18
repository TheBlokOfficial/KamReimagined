#include <kr/core/fixed.hpp>
#include <kr/core/random.hpp>
#include <kr/sim/rng_domain.hpp>
#include <kr/sim/terrain_generator.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <vector>

namespace kr::sim {

    namespace {

        using core::Fixed;

        constexpr std::int32_t kLatticeRange = 256; // lattice values are 0..255

        struct Octave {
            std::int32_t cellSize; // lattice spacing in vertices
            std::int32_t weight;
        };

        // Large cells dominate, so slopes stay gentle; the small ones only roughen the surface a little.
        constexpr std::array kHeightOctaves{Octave{32, 8}, Octave{16, 4}, Octave{8, 2}, Octave{4, 1}};
        constexpr std::array kRockOctaves{Octave{8, 2}, Octave{4, 1}};

        // Salt = channel << 8 | octave index, so every (channel, octave) pair draws from its own lattice.
        constexpr std::uint16_t kHeightChannel = 0;
        constexpr std::uint16_t kRockChannel = 1;

        // A sum of octaves clusters around the middle; stretching around the midpoint brings back lowlands
        // and hilltops.
        constexpr std::int32_t kHeightMid = Terrain::kMaxHeight / 2;
        constexpr std::int32_t kStretchNum = 3;
        constexpr std::int32_t kStretchDen = 2;

        // Thresholds tuned by eye on 128x128 maps: a few mountain tops and some rocky patches, Grass
        // everywhere else.
        constexpr std::int32_t kStoneHeight = 78; // vertex height at which high ground turns to Stone
        constexpr std::int32_t kRockPatchLevel =
            200; // rock channel value (0..255) above which a patch is Stone

        // One octave of value noise: random values on a square lattice, smoothstep-interpolated between them.
        class ValueNoise {
        public:
            ValueNoise(std::uint64_t seed, std::uint16_t salt, std::int32_t cellSize,
                       std::int32_t vertexWidth, std::int32_t vertexHeight)
                : m_cellSize(cellSize), m_latticeWidth((vertexWidth - 1) / cellSize + 2),
                  m_latticeHeight((vertexHeight - 1) / cellSize + 2) {
                m_values.reserve(static_cast<std::size_t>(m_latticeWidth) *
                                 static_cast<std::size_t>(m_latticeHeight));
                for (std::int32_t j = 0; j < m_latticeHeight; ++j) {
                    for (std::int32_t i = 0; i < m_latticeWidth; ++i) {
                        m_values.push_back(latticeValue(seed, salt, i, j));
                    }
                }
            }

            // [0, 255] at Fixed resolution.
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
            // The subject packs the lattice coordinates instead of a row-major index, so values do not depend
            // on map size.
            static Fixed latticeValue(std::uint64_t seed, std::uint16_t salt, std::int32_t i,
                                      std::int32_t j) noexcept {
                core::RandomStream stream(core::RngKey{
                    .seed = seed,
                    .domain = static_cast<std::uint16_t>(RngDomain::MapGen),
                    .salt = salt,
                    .subject = (static_cast<std::uint32_t>(j) << 16U) | static_cast<std::uint32_t>(i),
                    .nonce = 0,
                });
                return Fixed::fromInt(stream.below(kLatticeRange));
            }

            static Fixed smoothstep(Fixed t) noexcept { return t * t * (Fixed::fromInt(3) - t * 2); }

            static Fixed lerp(Fixed a, Fixed b, Fixed t) noexcept { return a + (b - a) * t; }

            [[nodiscard]] Fixed at(std::int32_t i, std::int32_t j) const noexcept {
                return m_values[static_cast<std::size_t>(j) * static_cast<std::size_t>(m_latticeWidth) +
                                static_cast<std::size_t>(i)];
            }

            std::int32_t m_cellSize;
            std::int32_t m_latticeWidth;
            std::int32_t m_latticeHeight;
            std::vector<Fixed> m_values;
        };

        // Weighted sum of octaves, normalised back to [0, 255] at Fixed resolution.
        template <std::size_t N> class FractalNoise {
        public:
            FractalNoise(const std::array<Octave, N>& octaves, std::uint64_t seed, std::uint16_t channel,
                         std::int32_t vertexWidth, std::int32_t vertexHeight) {
                for (std::size_t o = 0; o < N; ++o) {
                    const auto salt = static_cast<std::uint16_t>((channel << 8U) | o);
                    m_layers.emplace_back(
                        ValueNoise(seed, salt, octaves[o].cellSize, vertexWidth, vertexHeight),
                        octaves[o].weight);
                    m_totalWeight += octaves[o].weight;
                }
            }

            [[nodiscard]] Fixed sample(std::int32_t x, std::int32_t y) const noexcept {
                Fixed sum;
                for (const auto& [noise, weight] : m_layers) {
                    sum += noise.sample(x, y) * weight;
                }
                return sum / m_totalWeight;
            }

        private:
            std::vector<std::pair<ValueNoise, std::int32_t>> m_layers;
            std::int32_t m_totalWeight = 0;
        };

        std::uint8_t heightFromNoise(Fixed noise) noexcept {
            const std::int32_t linear = (noise * Terrain::kMaxHeight).toInt() / (kLatticeRange - 1);
            const std::int32_t stretched = kHeightMid + (linear - kHeightMid) * kStretchNum / kStretchDen;
            return static_cast<std::uint8_t>(
                std::clamp(stretched, std::int32_t{0}, std::int32_t{Terrain::kMaxHeight}));
        }

    }

    Terrain generateTerrain(const TerrainGenParams& params) {
        Terrain terrain(params.width, params.height);
        const std::int32_t vw = terrain.vertexWidth();
        const std::int32_t vh = terrain.vertexHeight();
        const FractalNoise heightNoise(kHeightOctaves, params.seed, kHeightChannel, vw, vh);
        const FractalNoise rockNoise(kRockOctaves, params.seed, kRockChannel, vw, vh);

        for (std::int32_t y = 0; y < vh; ++y) {
            for (std::int32_t x = 0; x < vw; ++x) {
                const std::uint8_t height = heightFromNoise(heightNoise.sample(x, y));
                terrain.setVertexHeight(x, y, height);
                const bool rocky =
                    height >= kStoneHeight || rockNoise.sample(x, y).toInt() >= kRockPatchLevel;
                terrain.setVertexKind(x, y, rocky ? TerrainKind::Stone : TerrainKind::Grass);
            }
        }
        return terrain;
    }

}
