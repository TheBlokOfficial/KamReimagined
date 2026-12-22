#include <kr/core/fixed.hpp>
#include <kr/core/random.hpp>
#include <kr/sim/rng_domain.hpp>
#include <kr/sim/terrain_generator.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace kr::sim {

    namespace {

        using core::Fixed;

        constexpr std::int32_t kLatticeRange = 256; // lattice values are 0..255

        struct Octave {
            std::int32_t cellSize; // lattice spacing in vertices
            std::int32_t weight;
        };

        // The landscape is built from four independent channels, each a sum of value-noise octaves:
        // - elevation: broad lowlands and highlands, a few per 128x128 map,
        // - ridge: folded noise whose crease lines become ridges on the highlands,
        // - detail: the hills that make up most of the visible relief,
        // - rock: pushes vertices towards Stone, so outcrops also appear below the mountain tops.
        constexpr std::array kElevationOctaves{Octave{24, 3}, Octave{12, 1}};
        constexpr std::array kRidgeOctaves{Octave{32, 3}, Octave{16, 1}};
        constexpr std::array kDetailOctaves{Octave{8, 3}, Octave{4, 1}};
        constexpr std::array kRockOctaves{Octave{12, 2}, Octave{6, 1}};

        // Salt = channel << 8 | octave index, so every (channel, octave) pair draws from its own lattice.
        constexpr std::uint16_t kElevationChannel = 0;
        constexpr std::uint16_t kRockChannel = 1;
        constexpr std::uint16_t kRidgeChannel = 2;
        constexpr std::uint16_t kDetailChannel = 3;

        // A sum of octaves clusters around the middle; stretching around the midpoint brings back the
        // extremes (and clamps the flattest lowlands to zero elevation).
        constexpr std::int32_t kElevationStretchNum = 6;
        constexpr std::int32_t kElevationStretchDen = 5;

        // Height mix in percent of the range: the elevation sets the region, hills grow taller on high
        // ground and ridges only appear there. kBaseHillPercent gives the valleys rolling hills. The
        // negative shift lowers the mix so lowland (buildable land) outnumbers highland. Tuned on the
        // default 128x128 map (seed 1) for several separate hills, about a quarter of the vertices above
        // half height, half below 80, and nearly all grass tiles under Remake's walkable corner spread.
        constexpr std::int32_t kElevationPercent = 50;
        constexpr std::int32_t kBaseHillPercent = 36;
        constexpr std::int32_t kHighHillPercent = 50;
        constexpr std::int32_t kRidgePercent = 25;
        constexpr std::int32_t kMixShiftPercent = -17;

        // The mix is stretched around its midpoint and passed through smoothstep: valley floors and
        // plateaus flatten out and the slopes between them steepen, which is what makes the vertex
        // lighting visible.
        constexpr std::int32_t kMixStretchNum = 7;
        constexpr std::int32_t kMixStretchDen = 5;

        // Stone comes from two rules. Mountains: height + rock bias reaches kStoneLevel, so the high ground
        // is Stone where the rock channel agrees. Outcrops: strong rock noise anywhere above the valley
        // floor, which also gives low-relief maps some stone. Tuned on 128x128 maps for about 10-25% of the
        // vertices in Stone (the share follows how much high ground a seed has). Heights are 0..255.
        constexpr std::int32_t kStoneLevel = 230;
        constexpr std::int32_t kRockBiasNum = 17; // rock bias = (rock - 128) * num / den height units
        constexpr std::int32_t kRockBiasDen = 10;
        constexpr std::int32_t kOutcropMinHeight = 51;
        constexpr std::int32_t kOutcropRock = 172;

        Fixed smoothstep(Fixed t) noexcept {
            return t * t * (Fixed::fromInt(3) - t * 2);
        }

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

        // Noise sample [0, 255] -> [0, 1].
        Fixed toUnit(Fixed noise) noexcept {
            return noise / (kLatticeRange - 1);
        }

        Fixed clampUnit(Fixed v) noexcept {
            return std::clamp(v, Fixed{}, Fixed::fromInt(1));
        }

        Fixed stretchUnit(Fixed unit, std::int32_t num, std::int32_t den) noexcept {
            const Fixed half = Fixed::fromRatio(1, 2);
            return clampUnit(half + (unit - half) * num / den);
        }

        // 1 on the crease where the noise crosses its midpoint, falling off to 0 on both sides; squared so
        // the ridge is a narrow line rather than a broad bump.
        Fixed ridgeShape(Fixed unit) noexcept {
            const Fixed offset = unit * 2 - Fixed::fromInt(1);
            const Fixed folded = Fixed::fromInt(1) - (offset < Fixed{} ? -offset : offset);
            return folded * folded;
        }

        struct LandscapeNoise {
            FractalNoise<kElevationOctaves.size()> elevation;
            FractalNoise<kRidgeOctaves.size()> ridge;
            FractalNoise<kDetailOctaves.size()> detail;
        };

        std::uint8_t heightAt(const LandscapeNoise& noise, std::int32_t x, std::int32_t y) noexcept {
            const Fixed elevation =
                stretchUnit(toUnit(noise.elevation.sample(x, y)), kElevationStretchNum, kElevationStretchDen);
            const Fixed ridge = ridgeShape(toUnit(noise.ridge.sample(x, y)));
            const Fixed detail = toUnit(noise.detail.sample(x, y));
            const Fixed hillPercent = Fixed::fromInt(kBaseHillPercent) + elevation * kHighHillPercent;
            const Fixed percent = elevation * kElevationPercent + detail * hillPercent +
                                  elevation * ridge * kRidgePercent + Fixed::fromInt(kMixShiftPercent);
            const Fixed shaped = smoothstep(stretchUnit(percent / 100, kMixStretchNum, kMixStretchDen));
            const std::int32_t height = (shaped * Terrain::kMaxHeight).toInt();
            return static_cast<std::uint8_t>(
                std::clamp(height, std::int32_t{0}, std::int32_t{Terrain::kMaxHeight}));
        }

        TerrainKind kindAt(std::uint8_t height, Fixed rockNoise) noexcept {
            const std::int32_t bias = (rockNoise.toInt() - kLatticeRange / 2) * kRockBiasNum / kRockBiasDen;
            const bool mountain = height + bias >= kStoneLevel;
            const bool outcrop = height >= kOutcropMinHeight && rockNoise.toInt() >= kOutcropRock;
            return mountain || outcrop ? TerrainKind::Stone : TerrainKind::Grass;
        }

    }

    Terrain generateTerrain(const TerrainGenParams& params) {
        Terrain terrain(params.width, params.height);
        const std::int32_t vw = terrain.vertexWidth();
        const std::int32_t vh = terrain.vertexHeight();
        const LandscapeNoise landscape{
            .elevation = FractalNoise(kElevationOctaves, params.seed, kElevationChannel, vw, vh),
            .ridge = FractalNoise(kRidgeOctaves, params.seed, kRidgeChannel, vw, vh),
            .detail = FractalNoise(kDetailOctaves, params.seed, kDetailChannel, vw, vh),
        };
        const FractalNoise rockNoise(kRockOctaves, params.seed, kRockChannel, vw, vh);

        for (std::int32_t y = 0; y < vh; ++y) {
            for (std::int32_t x = 0; x < vw; ++x) {
                const std::uint8_t height = heightAt(landscape, x, y);
                terrain.setVertexHeight(x, y, height);
                terrain.setVertexKind(x, y, kindAt(height, rockNoise.sample(x, y)));
            }
        }
        // The mountains are part of the surface noise, so there is no separate ground to keep under them.
        terrain.resetGround();
        return terrain;
    }

}
