#include "work.hpp"

#include <kr/mapgen/sketch.hpp>

#include <algorithm>

namespace kr::mapgen {

    namespace {

        using detail::at;
        using detail::Pass;

        constexpr Range kSpacing{22, 30}; // tiles
        constexpr std::int32_t kPlacesPerFocus = 6;
        // How far past the nearest centre, per mille of the spacing, a place still has a say in a vertex.
        constexpr std::int32_t kBlendBand = 600;
        constexpr std::int32_t kOwnDraw = 25; // how far a place may stray from what spreads to it
        constexpr std::int32_t kTownStone = 50;
        constexpr std::int32_t kTownRough = 110;

        core::RandomStream stream(std::uint64_t seed, std::uint32_t nonce, std::uint32_t subject) {
            return core::RandomStream({.seed = seed,
                                       .domain = static_cast<std::uint16_t>(sim::RngDomain::MapGen),
                                       .salt = static_cast<std::uint16_t>(Pass::Sketch),
                                       .subject = subject,
                                       .nonce = nonce});
        }

        std::int64_t squared(Point a, Point b) {
            const std::int64_t dx = a.x - b.x;
            const std::int64_t dy = a.y - b.y;
            return dx * dx + dy * dy;
        }

        // Points thrown at random and kept when far enough from those kept: no rows, no period.
        void scatter(Sketch& sketch, core::RandomStream& random) {
            const std::int32_t margin = sketch.spacing;
            const std::int32_t width = (sketch.width + 2 * margin) * kSub;
            const std::int32_t height = (sketch.height + 2 * margin) * kSub;
            const std::int64_t least = std::int64_t{sketch.spacing * kSub} * (sketch.spacing * kSub);
            const std::int32_t throws =
                30 * (width / kSub) * (height / kSub) / (sketch.spacing * sketch.spacing);
            for (std::int32_t i = 0; i < throws; ++i) {
                const std::int32_t x = random.below(width + 1);
                const std::int32_t y = random.below(height + 1);
                const Point point{x - margin * kSub, y - margin * kSub};
                if (std::ranges::all_of(sketch.places, [&](const Place& place) {
                        return squared(place.centre, point) >= least;
                    })) {
                    sketch.places.push_back({.centre = point});
                }
            }
        }

        // Links the places whose areas of nearest ground touch.
        void link(Sketch& sketch) {
            constexpr std::int32_t kStep = 2 * kSub;
            const std::int32_t margin = sketch.spacing * kSub;
            const std::int32_t columns = (sketch.width * kSub + 2 * margin) / kStep + 1;
            const std::int32_t rows = (sketch.height * kSub + 2 * margin) / kStep + 1;
            const auto count = static_cast<std::int32_t>(sketch.places.size());
            std::vector<std::uint8_t> linked(at(count) * at(count), 0);
            std::vector<std::int32_t> above(at(columns), -1);
            const auto touch = [&](std::int32_t a, std::int32_t b) {
                if (a >= 0 && a != b) {
                    linked[at(std::min(a, b) * count + std::max(a, b))] = 1;
                }
            };
            for (std::int32_t row = 0; row < rows; ++row) {
                std::int32_t left = -1;
                for (std::int32_t column = 0; column < columns; ++column) {
                    const Point point{column * kStep - margin, row * kStep - margin};
                    std::int32_t nearest = 0;
                    for (std::int32_t p = 1; p < count; ++p) {
                        if (squared(sketch.places[at(p)].centre, point) <
                            squared(sketch.places[at(nearest)].centre, point)) {
                            nearest = p;
                        }
                    }
                    touch(left, nearest);
                    touch(above[at(column)], nearest);
                    left = above[at(column)] = nearest;
                }
            }
            for (std::int32_t a = 0; a < count; ++a) {
                for (std::int32_t b = a + 1; b < count; ++b) {
                    if (linked[at(a * count + b)] != 0) {
                        sketch.links.push_back({a, b});
                    }
                }
            }
        }

        // Steps over links from `from` to every place.
        std::vector<std::int32_t> stepsFrom(const std::vector<std::vector<std::int32_t>>& neighbours,
                                            std::int32_t from) {
            std::vector<std::int32_t> steps(neighbours.size(), -1);
            std::vector<std::int32_t> open{from};
            steps[at(from)] = 0;
            for (std::size_t next = 0; next < open.size(); ++next) {
                for (const std::int32_t other : neighbours[at(open[next])]) {
                    if (steps[at(other)] < 0) {
                        steps[at(other)] = steps[at(open[next])] + 1;
                        open.push_back(other);
                    }
                }
            }
            return steps;
        }

        // A few places set a strong character and it spreads over the links, fading, so that neighbours
        // agree and a scene spans several places.
        void spread(Sketch& sketch, core::RandomStream& random) {
            const auto count = static_cast<std::int32_t>(sketch.places.size());
            std::vector<std::vector<std::int32_t>> neighbours(at(count));
            for (const Link& link : sketch.links) {
                neighbours[at(link.a)].push_back(link.b);
                neighbours[at(link.b)].push_back(link.a);
            }
            std::vector<std::int32_t> order;
            for (std::int32_t p = 0; p < count; ++p) {
                const Point c = sketch.places[at(p)].centre;
                if (c.x >= 0 && c.y >= 0 && c.x <= sketch.width * kSub && c.y <= sketch.height * kSub) {
                    order.push_back(p);
                }
            }
            for (auto i = static_cast<std::int32_t>(order.size()) - 1; i > 0; --i) {
                std::swap(order[at(i)], order[at(random.below(i + 1))]);
            }
            const std::int32_t wanted =
                std::max(static_cast<std::int32_t>(order.size()) / kPlacesPerFocus, 3);
            std::vector<std::uint8_t> taken(at(count), 0);
            std::vector<std::int64_t> weight(at(count), 0);
            std::vector<std::int64_t> stone(at(count), 0);
            std::vector<std::int64_t> rough(at(count), 0);
            std::int32_t foci = 0;
            for (std::size_t i = 0; i < order.size() && foci < wanted; ++i) {
                const std::int32_t focus = order[i];
                if (taken[at(focus)] != 0) {
                    continue;
                }
                for (const std::int32_t other : neighbours[at(focus)]) {
                    taken[at(other)] = 1;
                }
                // Calm and wild by turns, so that no map is all one or the other; stone is its own draw.
                const std::int32_t hills = foci % 2 == 0 ? random.below(50) : 190 + random.below(66);
                const std::int32_t rock = random.chance(2, 5) ? 200 + random.below(56) : random.below(60);
                const std::vector<std::int32_t> steps = stepsFrom(neighbours, focus);
                for (std::int32_t p = 0; p < count; ++p) {
                    const std::int64_t near = std::max(steps[at(p)], 0) + 1;
                    // Falls off steeply: averaged over several foci every place would turn middling.
                    const std::int64_t say = 1'000'000'000 / (near * near * near * near * near);
                    weight[at(p)] += say;
                    stone[at(p)] += say * rock;
                    rough[at(p)] += say * hills;
                }
                ++foci;
            }
            for (std::int32_t p = 0; p < count; ++p) {
                Place& place = sketch.places[at(p)];
                const std::int64_t all = std::max<std::int64_t>(weight[at(p)], 1);
                // Pushed away from the middle, which would give every scene the same look.
                const auto value = [&](std::int64_t sum) {
                    const std::int32_t spread = 128 + (static_cast<std::int32_t>(sum / all) - 128) * 3 / 2;
                    return std::clamp(spread + random.signedRange(kOwnDraw), 0, 255);
                };
                place.stone = value(stone[at(p)]);
                place.rough = value(rough[at(p)]);
            }
        }

        // A point on the square outline of the map, `along` tiles from its top left corner.
        Point onOutline(std::int32_t width, std::int32_t height, std::int32_t along) {
            std::int32_t t = along % (2 * (width + height));
            if (t < width) {
                return {t * kSub, 0};
            }
            t -= width;
            if (t < height) {
                return {width * kSub, t * kSub};
            }
            t -= height;
            if (t < width) {
                return {(width - t) * kSub, height * kSub};
            }
            return {0, (height - (t - width)) * kSub};
        }

        // The line the element grows from: a stretch of the map's outline, or a bent line from a place.
        std::vector<Point> spine(const Sketch& sketch, bool atEdge, core::RandomStream& random) {
            const std::int32_t size = std::min(sketch.width, sketch.height);
            std::vector<Point> points;
            if (atEdge) {
                const std::int32_t from = random.below(2 * (sketch.width + sketch.height));
                const std::int32_t length = random.between(size / 4, size);
                for (std::int32_t along = 0; along < length; along += 8) {
                    points.push_back(onOutline(sketch.width, sketch.height, from + along));
                }
                return points;
            }
            const auto inside = [&](Point p) {
                return Point{std::clamp(p.x, 0, sketch.width * kSub),
                             std::clamp(p.y, 0, sketch.height * kSub)};
            };
            std::vector<Point> centres;
            for (const Place& place : sketch.places) {
                if (place.centre == inside(place.centre)) {
                    centres.push_back(place.centre);
                }
            }
            if (centres.empty()) {
                return {{sketch.width * kSub / 2, sketch.height * kSub / 2}};
            }
            const Point start = centres[at(random.below(static_cast<std::int32_t>(centres.size())))];
            const std::int32_t dx = random.signedRange(size / 4) * kSub;
            const std::int32_t dy = random.signedRange(size / 4) * kSub;
            const std::int32_t bend = random.signedRange(50);
            const Point end = inside({start.x + dx, start.y + dy});
            const Point middle =
                inside({start.x + dx / 2 - dy * bend / 100, start.y + dy / 2 + dx * bend / 100});
            return {start, middle, end};
        }

        // The `count` vertices nearest to the line by a cost that noise makes uneven, so the outline has
        // bays and tongues and stays in one piece.
        std::vector<std::uint8_t> grow(const Sketch& sketch, std::uint64_t seed, std::uint32_t nonce,
                                       const std::vector<Point>& line, std::int32_t count) {
            const std::int32_t side = sketch.width + 1;
            const std::int32_t rows = sketch.height + 1;
            std::vector<std::int32_t> cost(at(side) * at(rows), detail::kUnreached);
            for (std::size_t p = 0; p < line.size(); ++p) {
                const Point a = line[p];
                const Point b = line[std::min(p + 1, line.size() - 1)];
                const std::int32_t dx = b.x - a.x;
                const std::int32_t dy = b.y - a.y;
                // A stretch of the outline that turns a corner would cut across it.
                const bool cuts = a.x != b.x && a.y != b.y && (a.x == 0 || a.x == sketch.width * kSub);
                const std::int32_t steps = cuts ? 0 : std::max(std::abs(dx), std::abs(dy)) / kSub;
                for (std::int32_t s = 0; s <= steps; ++s) {
                    const std::int32_t x = (a.x + (steps == 0 ? 0 : dx * s / steps)) / kSub;
                    const std::int32_t y = (a.y + (steps == 0 ? 0 : dy * s / steps)) / kSub;
                    cost[detail::cell(side, x, y)] = 0;
                }
            }
            const core::ValueNoise broad = detail::fieldNoise(seed, nonce, Pass::Sketch, 4, 19, side, rows);
            const core::ValueNoise fine = detail::fieldNoise(seed, nonce, Pass::Sketch, 5, 7, side, rows);
            detail::flood(
                side, cost,
                [&](std::int32_t, std::int32_t to, std::int32_t dx, std::int32_t dy) {
                    const std::int32_t x = to % side;
                    const std::int32_t y = to / side;
                    // Squared, so that dear ground stands far above cheap and the outline breaks into
                    // bays and tongues instead of a round blot.
                    const std::int32_t swell = broad.sample(x, y).toInt();
                    const std::int32_t grain =
                        10 + swell * swell * 300 / (255 * 255) + fine.sample(x, y).toInt() * 120 / 255;
                    return (dx == 0 || dy == 0 ? 10 : 14) * grain / 100;
                },
                [](std::int32_t, std::int32_t) {});
            std::vector<std::int32_t> sorted = cost;
            const auto last = sorted.begin() +
                              std::min<std::ptrdiff_t>(count, static_cast<std::ptrdiff_t>(sorted.size()) - 1);
            std::nth_element(sorted.begin(), last, sorted.end());
            std::vector<std::uint8_t> area(cost.size(), 0);
            for (std::size_t i = 0; i < cost.size(); ++i) {
                area[i] = cost[i] <= *last ? 1 : 0;
            }
            return area;
        }

    }

    void drawElement(Sketch& sketch, std::uint64_t seed, std::uint32_t kindNonce, std::uint32_t nonce,
                     std::int32_t players, std::int32_t wetness, std::int32_t percent) {
        core::RandomStream kind = stream(seed, kindNonce, 2);
        core::RandomStream shape = stream(seed, nonce, 3);
        Element& element = sketch.element;
        element = {};
        element.material = kind.chance(200 + wetness * 6 / 10, 1000) ? Material::Water : Material::Rock;
        const bool atEdge = element.material == Material::Water ? kind.chance(3, 5) : kind.chance(2, 5);

        // Towns come first: the feature takes what the players can spare.
        constexpr std::int32_t kTownsNeed = 2500; // tiles per player
        const std::int32_t room = sketch.width * sketch.height / std::max(players, 1);
        std::int32_t share = shape.between(100, 230); // per mille of the map
        share = share * std::clamp(room - kTownsNeed, 0, kTownsNeed) / kTownsNeed;
        share = share * std::clamp(13 - players, 0, 5) / 5 * percent / 100;
        if (share < 40) {
            return;
        }
        element.spine = spine(sketch, atEdge, shape);
        const std::int32_t vertices = (sketch.width + 1) * (sketch.height + 1);
        element.area = grow(sketch, seed, nonce, element.spine, vertices * share / 1000);

        if (element.material != Material::Rock) {
            return;
        }
        const std::int64_t reach = std::int64_t{sketch.spacing} * kSub;
        for (Place& place : sketch.places) {
            for (std::size_t i = 0; i < element.area.size(); i += 3) {
                const auto x = static_cast<std::int32_t>(i) % (sketch.width + 1);
                const auto y = static_cast<std::int32_t>(i) / (sketch.width + 1);
                if (element.area[i] != 0 && squared(place.centre, {x * kSub, y * kSub}) <= reach * reach) {
                    place.stone = std::max(place.stone, 200);
                    place.rough = std::max(place.rough, 180);
                    break;
                }
            }
        }
    }

    Sketch drawSketch(std::uint64_t seed, std::uint32_t nonce, std::int32_t width, std::int32_t height) {
        Sketch sketch{.width = width, .height = height};
        core::RandomStream thrown = stream(seed, nonce, 0);
        sketch.spacing = thrown.between(kSpacing.low, kSpacing.high);
        scatter(sketch, thrown);
        link(sketch);
        core::RandomStream values = stream(seed, nonce, 1);
        spread(sketch, values);
        return sketch;
    }

    void settleTowns(Sketch& sketch, std::span<const Point> homes) {
        const std::int64_t reach = std::int64_t{sketch.spacing} * kSub;
        for (std::size_t player = 0; player < homes.size(); ++player) {
            const Point home = homes[player];
            const auto nearest = std::ranges::min_element(
                sketch.places, {}, [&](const Place& place) { return squared(place.centre, home); });
            for (Place& place : sketch.places) {
                if (&place == &*nearest || squared(place.centre, home) <= reach * reach) {
                    place.player = static_cast<std::int32_t>(player);
                    place.stone = std::min(place.stone, kTownStone);
                    place.rough = std::min(place.rough, kTownRough);
                }
            }
        }
    }

    void blendSketch(Sketch& sketch, std::uint64_t seed, std::uint32_t nonce, std::int32_t warp) {
        const std::int32_t columns = sketch.width + 1;
        const std::int32_t rows = sketch.height + 1;
        const auto field = [&](std::int32_t channel, std::int32_t cell) {
            return detail::fieldNoise(seed, nonce, Pass::Sketch, channel, cell, columns, rows);
        };
        // A broad push bends the outlines, a fine one frays them.
        const core::ValueNoise broadX = field(0, sketch.spacing);
        const core::ValueNoise broadY = field(1, sketch.spacing);
        const core::ValueNoise fineX = field(2, 9);
        const core::ValueNoise fineY = field(3, 9);
        const std::int32_t push = sketch.spacing * kSub * warp / 1000;
        const std::int32_t band = sketch.spacing * kSub * kBlendBand / 1000;
        const auto shift = [&](const core::ValueNoise& broad, const core::ValueNoise& fine, std::int32_t x,
                               std::int32_t y) {
            return (broad.sample(x, y).toInt() - 128) * push / 128 +
                   (fine.sample(x, y).toInt() - 128) * push / 384;
        };
        sketch.stone.assign(at(columns) * at(rows), 0);
        sketch.rough.assign(sketch.stone.size(), 0);
        std::vector<std::int64_t> distances(sketch.places.size(), 0);
        for (std::int32_t y = 0; y < rows; ++y) {
            for (std::int32_t x = 0; x < columns; ++x) {
                const Point point{x * kSub + shift(broadX, fineX, x, y),
                                  y * kSub + shift(broadY, fineY, x, y)};
                for (std::size_t p = 0; p < sketch.places.size(); ++p) {
                    distances[p] = squared(sketch.places[p].centre, point);
                }
                const std::int64_t nearest = std::ranges::min(distances);
                const std::int64_t reach =
                    static_cast<std::int64_t>(core::isqrt(static_cast<std::uint64_t>(nearest))) + band;
                std::int64_t weight = 0;
                std::int64_t stone = 0;
                std::int64_t rough = 0;
                for (std::size_t p = 0; p < sketch.places.size(); ++p) {
                    if (distances[p] >= reach * reach) {
                        continue;
                    }
                    const std::int64_t inside =
                        reach -
                        static_cast<std::int64_t>(core::isqrt(static_cast<std::uint64_t>(distances[p])));
                    weight += inside * inside;
                    stone += inside * inside * sketch.places[p].stone;
                    rough += inside * inside * sketch.places[p].rough;
                }
                const std::size_t i = detail::cell(columns, x, y);
                sketch.stone[i] = static_cast<std::uint8_t>(stone / std::max<std::int64_t>(weight, 1));
                sketch.rough[i] = static_cast<std::uint8_t>(rough / std::max<std::int64_t>(weight, 1));
            }
        }
    }

    namespace detail {

        void stampElement(const mapgen::Sketch& sketch, Masks& masks) {
            const std::uint8_t value = sketch.element.material == Material::Water ? kWater : kRock;
            for (std::size_t i = 0; i < sketch.element.area.size(); ++i) {
                if (sketch.element.area[i] != 0 && masks.keepOpen.values[i] == 0) {
                    masks.barrier.values[i] = value;
                }
            }
        }

        std::int32_t reliefScale(const mapgen::Sketch& sketch, std::size_t vertex) {
            const std::int32_t wild =
                std::max<std::int32_t>(sketch.rough[vertex], sketch.stone[vertex] * 7 / 8);
            const std::int32_t t = std::clamp((wild - 60) * 1000 / 160, 0, 1000);
            const auto eased = static_cast<std::int32_t>(std::int64_t{t} * t * (3000 - 2 * t) / 1'000'000);
            return 8 + eased * 200 / 1000;
        }

        std::int32_t dirtBias(const mapgen::Sketch& sketch, std::size_t vertex) {
            return (sketch.stone[vertex] - 90) * 4 / 10 + (sketch.rough[vertex] - 128) / 5;
        }

        std::int32_t woodBias(const mapgen::Sketch& sketch, std::size_t vertex) {
            // Hills carry the woods; high rock stands bare.
            return (sketch.rough[vertex] - 115) * 3 / 8 - std::max(sketch.stone[vertex] - 130, 0) / 2;
        }

        std::int32_t strayPercent(const mapgen::Sketch& sketch, std::size_t vertex) {
            return 30 + sketch.rough[vertex] * 100 / 160;
        }

    }

}
