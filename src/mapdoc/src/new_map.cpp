#include <kr/core/logger.hpp>
#include <kr/core/random.hpp>
#include <kr/mapdoc/brush.hpp>
#include <kr/mapdoc/display_world.hpp>
#include <kr/mapdoc/new_map.hpp>

#include <algorithm>
#include <cstddef>
#include <vector>

namespace kr::mapdoc {

    namespace {

        constexpr std::int64_t kOne = 1 << 16; // noise values are 0..kOne - 1

        // One random stream per use. None is 0, which is the salt of the tree brush's own draws.
        enum class Layer : std::uint16_t {
            HillBroad = 1,
            HillFine,
            GrassBroad,
            GrassFine,
            ForestBroad,
            ForestFine,
            TreeSeed,
        };

        // The highest hill, in terrain height units. With the cells below the ground rises by under a fifth
        // of what stops a house.
        constexpr std::int64_t kHillHeight = 64;
        constexpr std::int64_t kHillLevel = 28000; // noise below it leaves the ground flat

        // Far enough apart that no tile has both moss and pale grass, which have no transition between them.
        constexpr std::int32_t kMossLevel = 43000;
        constexpr std::int32_t kPaleLevel = 22500;

        constexpr std::int32_t kForestLevel = 40000;
        constexpr std::int32_t kForestRamp = 14000; // from the edge of a forest to its densest part
        constexpr std::int32_t kForestDensity = 60; // percent of tiles the tree brush picks
        constexpr std::int32_t kLoneTreeDensity = 1;

        core::RandomStream randomFor(std::uint64_t seed, Layer layer, std::uint32_t subject) {
            return core::RandomStream(
                {.seed = seed, .salt = static_cast<std::uint16_t>(layer), .subject = subject});
        }

        // Smoothly interpolated random values on a square lattice.
        class ValueNoise {
        public:
            ValueNoise(std::uint64_t seed, Layer layer, std::int32_t cell, std::int32_t width,
                       std::int32_t height)
                : m_cell(cell), m_stride(width / cell + 2) {
                const std::int32_t rows = height / cell + 2;
                m_values.reserve(static_cast<std::size_t>(m_stride) * static_cast<std::size_t>(rows));
                for (std::int32_t y = 0; y < rows; ++y) {
                    for (std::int32_t x = 0; x < m_stride; ++x) {
                        const auto subject = static_cast<std::uint32_t>((y << 16) | x);
                        m_values.push_back(randomFor(seed, layer, subject).below(kOne));
                    }
                }
            }

            // Precondition: 0 <= x <= width, 0 <= y <= height.
            [[nodiscard]] std::int32_t at(std::int32_t x, std::int32_t y) const noexcept {
                const std::int64_t sx = smooth(x % m_cell);
                const std::int64_t sy = smooth(y % m_cell);
                const auto first = static_cast<std::size_t>((y / m_cell) * m_stride + x / m_cell);
                const auto below = first + static_cast<std::size_t>(m_stride);
                const std::int64_t top = mix(m_values[first], m_values[first + 1], sx);
                const std::int64_t bottom = mix(m_values[below], m_values[below + 1], sx);
                return static_cast<std::int32_t>(mix(top, bottom, sy));
            }

        private:
            [[nodiscard]] std::int64_t smooth(std::int32_t step) const noexcept {
                const std::int64_t f = step * kOne / m_cell;
                return (f * f * (3 * kOne - 2 * f)) >> 32;
            }

            [[nodiscard]] static std::int64_t mix(std::int64_t a, std::int64_t b, std::int64_t t) noexcept {
                return a + (((b - a) * t) >> 16);
            }

            std::int32_t m_cell;
            std::int32_t m_stride;
            std::vector<std::int32_t> m_values;
        };

        // Broad shapes with ragged edges: three parts of a coarse noise to one of a fine one.
        class Field {
        public:
            Field(std::uint64_t seed, Layer broad, std::int32_t broadCell, Layer fine, std::int32_t fineCell,
                  std::int32_t width, std::int32_t height)
                : m_broad(seed, broad, broadCell, width, height),
                  m_fine(seed, fine, fineCell, width, height) {}

            [[nodiscard]] std::int32_t at(std::int32_t x, std::int32_t y) const noexcept {
                return (3 * m_broad.at(x, y) + m_fine.at(x, y)) / 4;
            }

        private:
            ValueNoise m_broad;
            ValueNoise m_fine;
        };

        void addVariety(Stroke& stroke, const sim::World& display, std::int32_t width, std::int32_t height,
                        std::uint64_t seed) {
            const Field hills(seed, Layer::HillBroad, 28, Layer::HillFine, 10, width, height);
            const Field grass(seed, Layer::GrassBroad, 14, Layer::GrassFine, 5, width, height);
            const Field forest(seed, Layer::ForestBroad, 14, Layer::ForestFine, 5, width, height);
            constexpr BrushArea kOnePlace{.radius = 0};

            for (std::int32_t y = 0; y <= height; ++y) {
                for (std::int32_t x = 0; x <= width; ++x) {
                    const std::int64_t above = std::max<std::int64_t>(hills.at(x, y) - kHillLevel, 0);
                    const auto level = static_cast<std::uint8_t>(above * kHillHeight / (kOne - kHillLevel));
                    if (level != 0) {
                        paint(stroke, display, HeightBrush{.mode = HeightMode::Constant, .level = level},
                              kOnePlace, {x, y}, 0, false);
                    }
                    const std::int32_t kind = grass.at(x, y);
                    if (kind > kMossLevel) {
                        paint(stroke, display, KindBrush{sim::TerrainKind::Moss}, kOnePlace, {x, y}, 0,
                              false);
                    } else if (kind < kPaleLevel) {
                        paint(stroke, display, KindBrush{sim::TerrainKind::PaleGrass}, kOnePlace, {x, y}, 0,
                              false);
                    }
                }
            }

            // On a strip one tile wide a single tree would cut the map in two. On a wider one the brush's
            // spacing leaves every tree a free ring of neighbours to walk round it.
            if (width < 2 || height < 2) {
                return;
            }
            const std::uint32_t treeSeed = randomFor(seed, Layer::TreeSeed, 0).nextU32();
            // After the ground, which decides what may grow where.
            for (std::int32_t y = 0; y < height; ++y) {
                for (std::int32_t x = 0; x < width; ++x) {
                    const std::int32_t wooded = std::clamp(forest.at(x, y) - kForestLevel, 0, kForestRamp);
                    const std::int32_t density =
                        std::max(wooded * kForestDensity / kForestRamp, kLoneTreeDensity);
                    paint(stroke, display,
                          TreeBrush{.densityPercent = static_cast<std::uint8_t>(density), .seed = treeSeed},
                          kOnePlace, {x, y}, 0, false);
                }
            }
        }

    }

    EditorDocument newMap(const NewMap& spec, const EditRules& rules) {
        EditorDocument flat = EditorDocument::flat(spec.width, spec.height, rules);
        if (!spec.varietySeed) {
            return flat;
        }
        // The brushes ask a world about houses, units and fields. A new map has none, so it has nothing to
        // report either.
        core::Logger silent(core::LogLevel::Error, {});
        const DisplayWorld display(flat.data(), rules.sim, silent);
        Stroke& stroke = flat.beginStroke();
        addVariety(stroke, display.world(), spec.width, spec.height, *spec.varietySeed);
        (void)stroke.takeChange(); // empties the terrain's write journals before the copy
        // A document of its own, so that the painting is where the map starts and not a step to undo.
        return EditorDocument(content::MapDocument(flat.data()), rules);
    }

}
