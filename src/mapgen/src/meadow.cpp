// Heights here are in the units of the original maps (0..100), and lengths in tiles. All arithmetic is
// double with + - * / and sqrt alone, which round the same on every machine, so that one seed is one map
// everywhere. Draws are taken one statement at a time, because the order in which the arguments of a call
// are evaluated differs between compilers.

#include "meadow.hpp"

#include "calm_ground.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <tuple>
#include <utility>

namespace kr::mapgen {

    namespace {

        // RngKey::salt of the meadow's parts.
        enum class Salt : std::uint16_t { Swells = 1, Folds = 2, Roughness = 3, Patch = 4, CalmPrice = 5 };

        constexpr double kBaseLevel = 36.0;

        // Share of each strength that is left on calm ground.
        constexpr double kCalmSwells = 0.4;
        constexpr double kCalmFolds = 0.5;
        constexpr double kCalmRoughness = 0.7;

        constexpr double kFoldSpacing = 4.8;
        constexpr double kFoldMedianLength = 9.5;
        constexpr double kFoldSpread = 0.45;
        // Makes the folds, at strength 1, as strong overall as strokes of one size and mean height 1.
        constexpr double kFoldGain = 0.62;

        constexpr double kPatchWavelength = 26.0;
        constexpr double kPatchSaturation = 1.5; // standard deviations of the noise at the limits

        constexpr double kPriceWavelength = 10.0;
        constexpr double kPriceRange = 20.0;

        constexpr double kMaxStep = 17.0; // height between neighbours; diagonals get 1.3 times as much
        constexpr std::int32_t kStepSweeps = 12;

        class Draws {
        public:
            Draws(const ElementInput& in, Salt salt) : m_stream(keyOf(in, salt)) {}

            double between(double low, double high) {
                return low + (high - low) * (m_stream.nextU32() * (1.0 / 4294967296.0));
            }

            // Mean 0, standard deviation 1.
            double normal() {
                double sum = -6.0;
                for (int i = 0; i < 12; ++i) {
                    sum += between(0.0, 1.0);
                }
                return sum;
            }

            // A unit vector of any direction.
            std::pair<double, double> direction() {
                for (;;) {
                    const double x = between(-1.0, 1.0);
                    const double y = between(-1.0, 1.0);
                    const double square = x * x + y * y;
                    if (square <= 1.0 && square > 0.01) {
                        const double length = std::sqrt(square);
                        return {x / length, y / length};
                    }
                }
            }

        private:
            static core::RngKey keyOf(const ElementInput& in, Salt salt) {
                core::RngKey key = in.random;
                key.salt = static_cast<std::uint16_t>(salt);
                return key;
            }

            core::RandomStream m_stream;
        };

        // A square of values, row-major.
        struct Field {
            std::int32_t edge;
            std::vector<double> values;

            explicit Field(std::int32_t side, double value = 0.0)
                : edge(side), values(static_cast<std::size_t>(side) * static_cast<std::size_t>(side), value) {
            }

            double& at(std::int32_t x, std::int32_t y) {
                return values[static_cast<std::size_t>(y) * static_cast<std::size_t>(edge) +
                              static_cast<std::size_t>(x)];
            }
        };

        // Brings the values to mean 0 and standard deviation 1.
        void normalise(Field& field) {
            const auto count = static_cast<double>(field.values.size());
            double mean = 0.0;
            for (const double v : field.values) {
                mean += v / count;
            }
            double square = 0.0;
            for (const double v : field.values) {
                square += (v - mean) * (v - mean) / count;
            }
            for (double& v : field.values) {
                v = (v - mean) / std::sqrt(square);
            }
        }

        // Smooth noise of mean 0 and standard deviation about 1: a cubic B-spline over random values
        // `wavelength` apart.
        Field smoothNoise(Draws& draws, std::int32_t edge, double wavelength) {
            const auto points = static_cast<std::int32_t>(edge / wavelength) + 5;
            Field lattice(points);
            for (double& v : lattice.values) {
                v = draws.normal();
            }
            const auto spline = [](double a, double b, double c, double d, double t) {
                const double s = 1.0 - t;
                return (a * s * s * s + b * (3.0 * t * t * t - 6.0 * t * t + 4.0) +
                        c * (-3.0 * t * t * t + 3.0 * t * t + 3.0 * t + 1.0) + d * t * t * t) /
                       6.0;
            };
            Field noise(edge);
            for (std::int32_t y = 0; y < edge; ++y) {
                const double fy = y / wavelength;
                const auto iy = static_cast<std::int32_t>(fy);
                for (std::int32_t x = 0; x < edge; ++x) {
                    const double fx = x / wavelength;
                    const auto ix = static_cast<std::int32_t>(fx);
                    double rows[4];
                    for (std::int32_t j = 0; j < 4; ++j) {
                        rows[j] = spline(lattice.at(ix, iy + j), lattice.at(ix + 1, iy + j),
                                         lattice.at(ix + 2, iy + j), lattice.at(ix + 3, iy + j), fx - ix);
                    }
                    noise.at(x, y) = 2.0 * spline(rows[0], rows[1], rows[2], rows[3], fy - iy);
                }
            }
            return noise;
        }

        // Points at least `spacing` apart, as many as fit, over the square and `margin` around it, in
        // random order.
        std::vector<std::pair<double, double>> scattered(Draws& draws, std::int32_t edge, double spacing,
                                                         double margin) {
            const double span = edge + 2.0 * margin;
            const auto cells = static_cast<std::int32_t>(span / spacing) + 1;
            std::vector<std::vector<std::pair<double, double>>> grid(static_cast<std::size_t>(cells) *
                                                                     static_cast<std::size_t>(cells));
            std::vector<std::pair<double, double>> points;
            const auto attempts = static_cast<std::int32_t>(span * span / (spacing * spacing) * 12.0);
            for (std::int32_t n = 0; n < attempts; ++n) {
                const double x = draws.between(-margin, edge + margin);
                const double y = draws.between(-margin, edge + margin);
                const auto cx = static_cast<std::int32_t>((x + margin) / spacing);
                const auto cy = static_cast<std::int32_t>((y + margin) / spacing);
                bool free = true;
                for (std::int32_t j = std::max(cy - 1, 0); free && j <= std::min(cy + 1, cells - 1); ++j) {
                    for (std::int32_t i = std::max(cx - 1, 0); free && i <= std::min(cx + 1, cells - 1);
                         ++i) {
                        for (const auto& [a, b] : grid[static_cast<std::size_t>(j * cells + i)]) {
                            free = free && (x - a) * (x - a) + (y - b) * (y - b) >= spacing * spacing;
                        }
                    }
                }
                if (free) {
                    grid[static_cast<std::size_t>(cy * cells + cx)].emplace_back(x, y);
                    points.emplace_back(x, y);
                }
            }
            return points;
        }

        // Adds an ellipse-shaped rise (or hollow, with a negative height) whose long axis points along
        // (ax, ay), a unit vector.
        void stamp(Field& field, double cx, double cy, double halfLong, double halfShort, double ax,
                   double ay, double height) {
            const auto first = [&](double c) { return std::max(0, static_cast<std::int32_t>(c - halfLong)); };
            const auto end = [&](double c) {
                return std::min(field.edge, static_cast<std::int32_t>(c + halfLong) + 2);
            };
            for (std::int32_t y = first(cy); y < end(cy); ++y) {
                for (std::int32_t x = first(cx); x < end(cx); ++x) {
                    const double u = ((x - cx) * ax + (y - cy) * ay) / halfLong;
                    const double v = ((y - cy) * ax - (x - cx) * ay) / halfShort;
                    const double d = u * u + v * v;
                    if (d < 1.0) {
                        field.at(x, y) += height * (1.0 - d) * (1.0 - d);
                    }
                }
            }
        }

        // Broad swells, mean 0 and standard deviation 1.
        Field swellField(Draws& draws, std::int32_t edge) {
            Field field(edge);
            for (const auto& [x, y] : scattered(draws, edge, 11.0, 20.0)) {
                const double radius = draws.between(11.0, 19.0);
                const double across = radius * draws.between(0.65, 1.0);
                const auto [ax, ay] = draws.direction();
                const double height = draws.between(-1.0, 1.0);
                stamp(field, x, y, radius, across, ax, ay, height);
            }
            normalise(field);
            return field;
        }

        // Raised and lowered strokes of widely spread size: many small, a few large.
        Field foldField(Draws& draws, std::int32_t edge) {
            Field field(edge);
            for (const auto& [x, y] : scattered(draws, edge, kFoldSpacing, 8.0)) {
                // A rational stand-in for exp(spread * z): the median length stays, the tail is long.
                const double half = kFoldSpread / 2.0 * std::clamp(draws.normal(), -3.5, 3.5);
                const double length = std::clamp(kFoldMedianLength * (1.0 + half) / (1.0 - half), 4.0, 22.0);
                const double width = std::clamp(length * draws.between(0.40, 0.62), 2.4, 10.0);
                double ax = 0.0;
                double ay = 0.0;
                // Two in five lie near the diagonal from the upper left to the lower right, along which
                // slopes show best under the game's light.
                if (draws.between(0.0, 1.0) < 0.4) {
                    const double lean = draws.between(-0.365, 0.365);
                    const double norm = std::sqrt(2.0 + 2.0 * lean * lean);
                    ax = (1.0 - lean) / norm;
                    ay = (1.0 + lean) / norm;
                } else {
                    std::tie(ax, ay) = draws.direction();
                }
                const double sign = draws.between(0.0, 1.0) < 0.5 ? 1.0 : -1.0;
                // Higher when larger, but slower than the size grows, so that slopes stay alike.
                const double height =
                    sign * draws.between(0.4, 1.6) * std::sqrt(length / kFoldMedianLength) * kFoldGain;
                stamp(field, x, y, length / 2.0, width / 2.0, ax, ay, height);
            }
            return field;
        }

        // How far each vertex has grown from calm (0, on calm ground) to full strength (1, `width` tiles
        // away and beyond).
        Field growthField(const std::vector<std::uint8_t>& calm, std::int32_t size, double width) {
            Field distance(size + 1, 2.0 * size);
            for (std::int32_t y = 0; y < size; ++y) {
                for (std::int32_t x = 0; x < size; ++x) {
                    if (calm[static_cast<std::size_t>(y * size + x)] != 0) {
                        distance.at(x, y) = distance.at(x + 1, y) = 0.0;
                        distance.at(x, y + 1) = distance.at(x + 1, y + 1) = 0.0;
                    }
                }
            }
            // Two sweeps, each carrying the distance on from the four neighbours behind.
            const double diagonal = std::sqrt(2.0);
            for (const std::int32_t way : {1, -1}) {
                const std::int32_t from = way > 0 ? 0 : size;
                for (std::int32_t j = 0; j <= size; ++j) {
                    for (std::int32_t i = 0; i <= size; ++i) {
                        const std::int32_t x = from + way * i;
                        const std::int32_t y = from + way * j;
                        const auto reach = [&](std::int32_t dx, std::int32_t dy, double step) {
                            const std::int32_t nx = x + way * dx;
                            const std::int32_t ny = y + way * dy;
                            if (nx >= 0 && ny >= 0 && nx <= size && ny <= size) {
                                distance.at(x, y) = std::min(distance.at(x, y), distance.at(nx, ny) + step);
                            }
                        };
                        reach(-1, 0, 1.0);
                        reach(0, -1, 1.0);
                        reach(-1, -1, diagonal);
                        reach(1, -1, diagonal);
                    }
                }
            }
            for (double& d : distance.values) {
                const double t = std::min(d / width, 1.0);
                d = t * t * (3.0 - 2.0 * t);
            }
            return distance;
        }

        // How much livelier or calmer than usual each stretch is: within [low, high], with mean 1.
        Field patchField(Draws& draws, std::int32_t edge, double low, double high) {
            Field field = smoothNoise(draws, edge, kPatchWavelength);
            double mean = 0.0;
            for (double& v : field.values) {
                const double t = std::clamp(v / kPatchSaturation, -1.0, 1.0);
                v = 1.0 + t * (t > 0.0 ? high - 1.0 : 1.0 - low);
                mean += v / static_cast<double>(field.values.size());
            }
            for (double& v : field.values) {
                v /= mean;
            }
            return field;
        }

        // Draws neighbours together until none are further apart than the limit, or nearly so.
        void limitSteps(Field& heights) {
            constexpr std::array<std::array<std::int32_t, 2>, 4> kAhead{{{1, 0}, {0, 1}, {1, 1}, {-1, 1}}};
            for (std::int32_t sweep = 0; sweep < kStepSweeps; ++sweep) {
                for (std::int32_t y = 0; y < heights.edge; ++y) {
                    for (std::int32_t x = 0; x < heights.edge; ++x) {
                        for (const auto& [dx, dy] : kAhead) {
                            if (x + dx < 0 || x + dx >= heights.edge || y + dy >= heights.edge) {
                                continue;
                            }
                            const double limit = dx != 0 && dy != 0 ? kMaxStep * 1.3 : kMaxStep;
                            double& a = heights.at(x, y);
                            double& b = heights.at(x + dx, y + dy);
                            const double excess = std::abs(a - b) - limit;
                            if (excess > 0.0) {
                                const double move = (a > b ? excess : -excess) / 2.0;
                                a -= move;
                                b += move;
                            }
                        }
                    }
                }
            }
        }

    }

    std::vector<std::uint8_t> meadowCalm(const ElementInput& in) {
        Draws draws(in, Salt::CalmPrice);
        Field price = smoothNoise(draws, in.size, kPriceWavelength);
        // Most tiles cost little and some directions many times as much, which pulls every share into a
        // shape of its own.
        for (double& v : price.values) {
            const double t = std::clamp(0.5 + v / 2.5, 0.0, 1.0);
            v = 1.0 + kPriceRange * t * t;
        }
        return spreadCalm(in.size, in.starts, in.numbers.meadow.calmTiles, price.values);
    }

    void layMeadow(const ElementInput& in, mapdoc::Stroke& map) {
        const MeadowNumbers& numbers = in.numbers.meadow;
        const std::int32_t edge = in.size + 1; // vertices
        Draws swellDraws(in, Salt::Swells);
        Draws foldDraws(in, Salt::Folds);
        Draws roughDraws(in, Salt::Roughness);
        Draws patchDraws(in, Salt::Patch);
        const Field swells = swellField(swellDraws, edge);
        const Field folds = foldField(foldDraws, edge);
        Field rough(edge);
        for (double& v : rough.values) {
            v = roughDraws.normal();
        }
        normalise(rough);
        const Field patch = patchField(patchDraws, edge, numbers.patchLow / 100.0, numbers.patchHigh / 100.0);
        const Field growth = growthField(meadowCalm(in), in.size, numbers.growthWidth);

        Field heights(edge);
        for (std::size_t i = 0; i < heights.values.size(); ++i) {
            const double g = growth.values[i];
            const auto part = [g](double strength, double calm) {
                return strength / 100.0 * (calm + (1.0 - calm) * g);
            };
            const double lively = 1.0 + (patch.values[i] - 1.0) * g;
            heights.values[i] = kBaseLevel + swells.values[i] * part(numbers.swells, kCalmSwells) +
                                lively * folds.values[i] * part(numbers.folds, kCalmFolds) +
                                std::sqrt(lively) * rough.values[i] * part(numbers.roughness, kCalmRoughness);
        }
        limitSteps(heights);

        for (std::int32_t y = 0; y < edge; ++y) {
            for (std::int32_t x = 0; x < edge; ++x) {
                const auto rounded =
                    static_cast<std::uint8_t>(std::clamp(heights.at(x, y) + 0.5, 0.0, 100.0));
                map.setHeight(x, y, sim::scaleMapHeight(rounded));
            }
        }
    }

}
