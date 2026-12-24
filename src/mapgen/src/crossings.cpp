#include "work.hpp"

#include <algorithm>
#include <cstdlib>
#include <optional>

// Where a river is crossed, and which way it flows. The river keeps its own course and width except right
// at a crossing, where its banks are lined up: an earth ford through a narrow stream, a stone bridge as
// long as the water is wide over anything broader, both along a row or a column.
namespace kr::mapgen::detail {

    namespace {

        constexpr std::int32_t kEndRoom = 4;   // tiles it keeps off the ends of its border
        constexpr std::int32_t kSeek = 6;      // vertices a line's water may lie off the line beside it
        constexpr std::int32_t kWidest = 30;   // water vertices past which a line runs along the river
        constexpr std::int32_t kSpan = 11;     // the longest water run a short straight deck can take
        constexpr std::int32_t kSquare = 3;    // the most its banks may be skewed
        constexpr std::int32_t kDryEnd = 4;    // vertices beyond each end that should hold no water
        constexpr std::int32_t kApproach = 6;  // tiles beyond each end kept free of rock and growth
        constexpr std::int32_t kTrack = 11;    // tiles a worn track runs on from a crossing, at most
        constexpr std::int32_t kEaseBank = 4;  // vertices over which the ground meets a crossing's level
        constexpr std::int32_t kEaseWater = 8; // the same for the water's surface
        constexpr std::int32_t kEdgeRoom = 3;  // vertices a bridge keeps off the map's edge and off rock
        constexpr std::int32_t kNarrow = 7;    // water vertices across a river too wide to span as it is
        constexpr std::int32_t kFunnel = 6;    // lines beside it over which the river takes its course back
        constexpr std::int32_t kFord = 4;      // the most water vertices an earth ford is laid through
        constexpr std::int32_t kFordWidth = 2; // tiles of earth a ford is walked over
        constexpr std::int32_t kSight = 24;    // tiles within which two crossings are seen together
        // Height units: how far the banks along an earth ford stand above its track, and how much a vertex
        // of them strays from that, so that they do not look ruled.
        constexpr std::int32_t kCrestRise = 11;
        constexpr std::int32_t kCrestPlay = 2;
        // Height units: how much of a face's drop the ground takes away at each end of a bridge, so that
        // the wall runs almost level into the bank rather than folding up within one tile.
        constexpr std::int32_t kEndTaper =
            8; // Height units: how far the water lies under a deck, so that the faces have something to show,
        // the lowest a deck stands for that, and how much its middle and its sunny side stand up.
        constexpr std::int32_t kDrop = 26;
        constexpr std::int32_t kFrontDrop = 18; // a face seen head on looks taller, and hides its piers
        constexpr std::int32_t kLowestDeck = 30;
        constexpr std::int32_t kHighestDeck = 70;
        constexpr std::int32_t kMostRise = 10;
        constexpr std::int32_t kSouthLift = 3;

        // Tile ids of the stone bridge pieces.
        constexpr std::uint16_t kPierWest = 198;
        constexpr std::uint16_t kPierEast = 199;
        constexpr std::uint16_t kFace = 206;
        constexpr std::uint16_t kParapet = 207;
        constexpr std::uint16_t kParapetOther = 223;
        constexpr std::uint16_t kPaving = 215;
        constexpr std::int32_t kChord = 8;  // tiles to either side that give the course its direction
        constexpr std::int32_t kHold = 707; // per mille of a step a flow turn is kept for

        std::uint8_t kindByte(sim::TerrainKind kind) {
            return static_cast<std::uint8_t>(kind);
        }

        // The vertex at `along` of a strip on `line`.
        std::pair<std::int32_t, std::int32_t> vertexOf(bool northSouth, std::int32_t line,
                                                       std::int32_t along) {
            return northSouth ? std::pair{line, along} : std::pair{along, line};
        }

        bool isDry(std::uint8_t kind) {
            return kind == kindByte(sim::TerrainKind::Grass) ||
                   kind == kindByte(sim::TerrainKind::GrassDirt) ||
                   kind == kindByte(sim::TerrainKind::Dirt) || kind == kindByte(sim::TerrainKind::CoastSand);
        }

        struct Candidate {
            Crossing crossing;
            std::int32_t middle = 0; // of the water on the centre line, along the strip
            bool wet = false;        // water again close beyond an end
        };

        // The strip `width` tiles wide crossing the water at vertex (x, y) along the given axis, or nothing
        // where a line of it misses the water, follows it or runs off the map.
        std::optional<Candidate> measure(const VertexMask& barrier, std::int32_t x, std::int32_t y,
                                         std::int32_t width, bool northSouth) {
            const std::int32_t side = barrier.side;
            const std::int32_t centre = northSouth ? x : y;
            const std::int32_t first = centre - width / 2;
            if (first < 0 || first + width >= side) {
                return std::nullopt;
            }
            const auto water = [&](std::int32_t line, std::int32_t along) {
                const auto [vx, vy] = vertexOf(northSouth, line, along);
                return barrier.contains(vx, vy) && barrier.at(vx, vy) == kWater;
            };
            Candidate result;
            Crossing& crossing = result.crossing;
            crossing = {.northSouth = northSouth,
                        .firstLine = first,
                        .lastLine = first + width,
                        .from = side,
                        .to = -1};
            std::int32_t maxLow = 0;     // of the lines' first water vertices
            std::int32_t minHigh = side; // of their last ones
            // From the centre line outwards, each line looking for its water where the one before had it.
            for (const std::int32_t way : {1, -1}) {
                std::int32_t seed = northSouth ? y : x;
                for (std::int32_t line = way > 0 ? centre : centre - 1;
                     line >= first && line <= first + width; line += way) {
                    std::int32_t found = -1;
                    for (std::int32_t off = 0; off <= kSeek && found < 0; ++off) {
                        found = water(line, seed - off)   ? seed - off
                                : water(line, seed + off) ? seed + off
                                                          : -1;
                    }
                    if (found < 0) {
                        return std::nullopt;
                    }
                    std::int32_t low = found;
                    std::int32_t high = found;
                    while (water(line, low - 1)) {
                        --low;
                    }
                    while (water(line, high + 1)) {
                        ++high;
                    }
                    if (low < 1 || high > side - 2 || high - low >= kWidest) {
                        return std::nullopt;
                    }
                    seed = (low + high) / 2;
                    if (line == centre) {
                        result.middle = seed;
                    }
                    crossing.water = std::max(crossing.water, high - low + 1);
                    crossing.from = std::min(crossing.from, low - 1);
                    crossing.to = std::max(crossing.to, high + 1);
                    maxLow = std::max(maxLow, low);
                    minHigh = std::min(minHigh, high);
                    for (std::int32_t d = 2; d <= kDryEnd; ++d) {
                        result.wet = result.wet || water(line, low - d) || water(line, high + d);
                    }
                }
            }
            crossing.skew = std::max(maxLow - crossing.from - 1, crossing.to - 1 - minHigh);
            return result;
        }

        // Whether a bridge can stand where `candidate` was measured.
        bool bridgeFits(const VertexMask& barrier, const Candidate& candidate) {
            const Crossing& crossing = candidate.crossing;
            if (candidate.wet || crossing.water < 3 || crossing.water > kSpan || crossing.skew > kSquare ||
                crossing.to - crossing.from > kSpan + 1) {
                return false;
            }
            for (std::int32_t line = crossing.firstLine - kEdgeRoom; line <= crossing.lastLine + kEdgeRoom;
                 ++line) {
                for (std::int32_t along = crossing.from - kEdgeRoom; along <= crossing.to + kEdgeRoom;
                     ++along) {
                    const auto [x, y] = vertexOf(crossing.northSouth, line, along);
                    if (!barrier.contains(x, y) || barrier.at(x, y) == kRock) {
                        return false;
                    }
                }
            }
            // The river runs on at both sides, or there is nothing to bridge.
            for (const std::int32_t line : {crossing.firstLine - 1, crossing.lastLine + 1}) {
                const auto [x, y] = vertexOf(crossing.northSouth, line, candidate.middle);
                if (barrier.at(x, y) != kWater) {
                    return false;
                }
            }
            return true;
        }

        // The water of `line` nearest to `seed`, first and last vertex; nothing where there is none close
        // by, or where it runs along the line rather than across it.
        std::optional<std::pair<std::int32_t, std::int32_t>>
        waterNear(const VertexMask& barrier, bool northSouth, std::int32_t line, std::int32_t seed) {
            const auto water = [&](std::int32_t along) {
                const auto [x, y] = vertexOf(northSouth, line, along);
                return barrier.contains(x, y) && barrier.at(x, y) == kWater;
            };
            for (std::int32_t off = 0; off <= kSeek; ++off) {
                for (const std::int32_t at : {seed - off, seed + off}) {
                    if (!water(at)) {
                        continue;
                    }
                    std::int32_t low = at;
                    std::int32_t high = at;
                    while (water(low - 1)) {
                        --low;
                    }
                    while (water(high + 1)) {
                        ++high;
                    }
                    if (high - low >= kWidest) {
                        return std::nullopt;
                    }
                    return std::pair{low, high};
                }
            }
            return std::nullopt;
        }

        // Lines the river up with a crossing `width` tiles wide at vertex (x, y): `across` water vertices
        // at the same place on every line of the crossing and `margin` lines to either side, easing back
        // into its own banks beyond. Returns the number of vertices changed, or nothing where the river is
        // missing or ground that must stay open would change.
        std::optional<std::int32_t> alignRiver(VertexMask& barrier, const VertexMask& keepOpen,
                                               std::int32_t x, std::int32_t y, std::int32_t width,
                                               std::int32_t across, std::int32_t margin, bool northSouth,
                                               const core::ValueNoise& ragged) {
            const std::int32_t centre = northSouth ? x : y;
            const std::int32_t first = centre - width / 2;
            const auto middle = waterNear(barrier, northSouth, centre, northSouth ? y : x);
            if (!middle) {
                return std::nullopt;
            }
            const std::int32_t mid = (middle->first + middle->second) / 2;
            const std::int32_t low = middle->first + (middle->second - middle->first + 1 - across) / 2;
            const std::int32_t high = low + across - 1;
            std::int32_t changed = 0;
            for (const std::int32_t way : {1, -1}) {
                std::int32_t seed = mid;
                for (std::int32_t line = way > 0 ? centre : centre - 1;
                     line >= first - margin - kFunnel && line <= first + width + margin + kFunnel;
                     line += way) {
                    const std::int32_t out =
                        std::max({first - margin - line, line - first - width - margin, 0});
                    const auto own = waterNear(barrier, northSouth, line, seed);
                    if (!own) {
                        if (out == 0) {
                            return std::nullopt;
                        }
                        break;
                    }
                    seed = (own->first + own->second) / 2;
                    std::int32_t from = low + (own->first - low) * out / (kFunnel + 1);
                    std::int32_t to = high + (own->second - high) * out / (kFunnel + 1);
                    // A vertex of play on each bank away from the crossing, so that the reach is not ruled.
                    const auto [rx, ry] = vertexOf(northSouth, line, from);
                    const auto [sx, sy] = vertexOf(northSouth, line, to);
                    if (out > 0 && barrier.contains(rx, ry) && barrier.contains(sx, sy)) {
                        from -= ragged.sample(rx, ry).toInt() > 170 ? 1 : 0;
                        to += ragged.sample(sx, sy).toInt() > 170 ? 1 : 0;
                    }
                    for (std::int32_t along = std::min(from, own->first); along <= std::max(to, own->second);
                         ++along) {
                        const auto [vx, vy] = vertexOf(northSouth, line, along);
                        if (!barrier.contains(vx, vy) || barrier.at(vx, vy) == kRock) {
                            continue;
                        }
                        const std::uint8_t value = along >= from && along <= to ? kWater : kNoBarrier;
                        if (barrier.at(vx, vy) == value) {
                            continue;
                        }
                        if (keepOpen.at(vx, vy) != 0) {
                            return std::nullopt;
                        }
                        barrier.at(vx, vy) = value;
                        ++changed;
                    }
                }
            }
            return changed;
        }
        void layBridge(const Crossing& crossing, Masks& masks) {
            for (std::int32_t line = crossing.firstLine - 2; line <= crossing.lastLine + 2; ++line) {
                for (std::int32_t along = crossing.from - kApproach; along <= crossing.to + kApproach;
                     ++along) {
                    const auto [x, y] = vertexOf(crossing.northSouth, line, along);
                    if (!masks.barrier.contains(x, y)) {
                        continue;
                    }
                    std::uint8_t& barrier = masks.barrier.at(x, y);
                    const bool deck = line >= crossing.firstLine && line <= crossing.lastLine &&
                                      along >= crossing.from && along <= crossing.to;
                    // Under each face lies water along the whole span.
                    const bool under = (line == crossing.firstLine - 1 || line == crossing.lastLine + 1) &&
                                       along > crossing.from && along < crossing.to;
                    if (deck || barrier == kRock) {
                        barrier = kNoBarrier;
                    } else if (under) {
                        barrier = kWater;
                    }
                    masks.keepOpen.at(x, y) = 1;
                    // Neither a deposit nor a tree on the bridge or right beside it.
                    if (along >= crossing.from - 4 && along <= crossing.to + 4) {
                        masks.stamped.at(x, y) = kWalked;
                    }
                }
            }
        }

        // The tiles of a bridge, and the vertices its paving runs on to from each end.
        void buildBridge(const Context& context, const Crossing& crossing, core::RandomStream& random,
                         Content& content) {
            const std::int32_t size = context.size;
            const std::int32_t side = context.side();
            const bool northSouth = crossing.northSouth;
            const std::int32_t length = crossing.to - crossing.from;
            // `line` and `along` name the tile between the vertex lines line, line + 1 and along, along + 1.
            const auto put = [&](std::int32_t line, std::int32_t along, std::uint16_t tile,
                                 std::int32_t rotation) {
                const auto [x, y] = vertexOf(northSouth, line, along);
                if (x >= 0 && y >= 0 && x < size && y < size) {
                    content.looks[cell(size, x, y)] = {.baseTile = tile,
                                                       .rotation = static_cast<std::uint8_t>(rotation)};
                }
            };
            const auto allOf = [&](std::int32_t line, std::int32_t along, const auto& holds) {
                for (std::int32_t dl = 0; dl <= 1; ++dl) {
                    for (std::int32_t da = 0; da <= 1; ++da) {
                        const auto [x, y] = vertexOf(northSouth, line + dl, along + da);
                        if (x < 0 || y < 0 || x >= side || y >= side ||
                            !holds(content.kind[cell(side, x, y)])) {
                            return false;
                        }
                    }
                }
                return true;
            };

            // A parapet piece stands on one edge of its tile; the two ids differ in their stones, one
            // of them along each side.
            const bool near = random.chance(1, 2);
            const bool far = random.chance(1, 2);
            for (std::int32_t along = crossing.from; along < crossing.to; ++along) {
                if (northSouth) {
                    put(crossing.firstLine - 1, along, kFace, 1);
                    put(crossing.firstLine, along, near ? kParapet : kParapetOther, near ? 3 : 1);
                    put(crossing.lastLine - 1, along, far ? kParapet : kParapetOther, far ? 1 : 3);
                    put(crossing.lastLine, along, kFace, 3);
                } else {
                    put(crossing.firstLine, along, near ? kParapet : kParapetOther, near ? 0 : 2);
                    put(crossing.lastLine - 1, along, far ? kParapet : kParapetOther, far ? 2 : 0);
                    put(crossing.lastLine, along, kFace, 0);
                    // The far side drops to the river in a face of its own: a water tile there would
                    // share its near corners with the raised deck and climb up to the parapet.
                    put(crossing.firstLine - 1, along, kFace, 2);
                }
                for (std::int32_t line = crossing.firstLine + 1; line < crossing.lastLine - 1; ++line) {
                    put(line, along, kPaving, random.below(4));
                }
            }

            // Only the face turned to the viewer stands on piers.
            const std::int32_t piers = northSouth || length <= 5 ? 0 : (length <= 9 ? 1 : 2);
            const auto isWater = [](std::uint8_t kind) { return kind == kindByte(sim::TerrainKind::Water); };
            for (std::int32_t p = 1; p <= piers; ++p) {
                const std::int32_t along = crossing.from + length * p / (piers + 1) - 1;
                // Clear water to either side as well: a pier never stands at a bank.
                bool clear = true;
                for (std::int32_t t = along - 1; t <= along + 2; ++t) {
                    clear = clear && allOf(crossing.lastLine + 1, t, isWater);
                }
                if (clear) {
                    put(crossing.lastLine + 1, along, kPierWest, 0);
                    put(crossing.lastLine + 1, along + 1, kPierEast, 0);
                }
            }

            // Paving runs on from each end, unevenly line by line, short of the parapets' lines so that
            // it narrows into the earth round it.
            for (const bool start : {true, false}) {
                for (std::int32_t line = crossing.firstLine + 1; line < crossing.lastLine; ++line) {
                    const bool edge = line == crossing.firstLine + 1 || line == crossing.lastLine - 1;
                    const std::int32_t depth = random.between(edge ? 0 : 1, edge ? 2 : 3);
                    std::vector<std::size_t>& run = content.paving.emplace_back();
                    for (std::int32_t out = 0; out <= depth; ++out) {
                        const std::int32_t along = start ? crossing.from - out : crossing.to + out;
                        const auto [x, y] = vertexOf(northSouth, line, along);
                        if (x >= 0 && y >= 0 && x < side && y < side) {
                            run.push_back(cell(side, x, y));
                        }
                    }
                }
            }
        }
        void layStrip(const Crossing& crossing, const core::ValueNoise& ragged, Masks& masks) {
            for (std::int32_t line = crossing.firstLine - 1; line <= crossing.lastLine + 1; ++line) {
                for (std::int32_t along = crossing.from - kApproach; along <= crossing.to + kApproach;
                     ++along) {
                    const auto [x, y] = vertexOf(crossing.northSouth, line, along);
                    if (!masks.barrier.contains(x, y)) {
                        continue;
                    }
                    std::uint8_t& barrier = masks.barrier.at(x, y);
                    const bool strip = line >= crossing.firstLine && line <= crossing.lastLine &&
                                       along >= crossing.from && along <= crossing.to;
                    // The stream's two ends are rounded off by a vertex of land here and there.
                    const auto wet = [&](std::int32_t a) {
                        const auto [vx, vy] = vertexOf(crossing.northSouth, line, a);
                        return masks.barrier.contains(vx, vy) && masks.barrier.at(vx, vy) == kWater;
                    };
                    const bool spit =
                        (line == crossing.firstLine - 1 || line == crossing.lastLine + 1) &&
                        along >= crossing.from && along <= crossing.to &&
                        (!wet(along - 1) || !wet(along + 1)) &&
                        ragged.sample(x, y).toInt() >
                            110; // Other water outside the strip stays, so that no other river is cut open.
                    if (strip || spit || barrier == kRock) {
                        barrier = kNoBarrier;
                    }
                    masks.keepOpen.at(x, y) = 1;
                    // Neither a deposit nor a tree on the crossing or right beside it.
                    if (along >= crossing.from - 2 && along <= crossing.to + 2) {
                        masks.stamped.at(x, y) = kWalked;
                    }
                }
            }
        }

        // Which regions can already be walked between.
        class Joined {
        public:
            std::int32_t of(std::int32_t region) {
                while (static_cast<std::size_t>(region) >= m_up.size()) {
                    m_up.push_back(static_cast<std::int32_t>(m_up.size()));
                }
                while (m_up[static_cast<std::size_t>(region)] != region) {
                    region = m_up[static_cast<std::size_t>(region)];
                }
                return region;
            }

            void join(std::int32_t a, std::int32_t b) {
                const std::int32_t root = of(a);
                const std::int32_t other = of(b);
                m_up[static_cast<std::size_t>(root)] = other;
            }

        private:
            std::vector<std::int32_t> m_up;
        };

        // Quarter turns at which open water drifts along (dx, dy): up and right, then clockwise.
        std::uint8_t turnOf(std::int32_t dx, std::int32_t dy) {
            if (dx >= 0) {
                return dy <= 0 ? 0 : 1;
            }
            return dy > 0 ? 2 : 3;
        }

    }

    void layCrossings(const Context& context, Plan& plan, Masks& masks) {
        // The river openings, taken off their borders while each looks for its place.
        struct Planned {
            std::size_t border = 0;
            Opening opening;
        };
        std::vector<Planned> planned;
        for (std::size_t b = 0; b < plan.borders.size(); ++b) {
            std::vector<Opening>& openings = plan.borders[b].openings;
            for (const Opening& opening : openings) {
                if (opening.river) {
                    planned.push_back({b, opening});
                }
            }
            std::erase_if(openings, [](const Opening& opening) { return opening.river; });
        }
        // Crossings between enemies are placed first, so that where two are seen together it is one of the
        // others that goes.
        std::ranges::stable_sort(planned, {}, [&](const Planned& p) {
            return plan.borders[p.border].relation != Relation::Enemy;
        });
        const std::int32_t spacing = context.numbers.openingSpacing * kSub;
        const core::ValueNoise ragged = context.noise(Pass::Barriers, 3, 2);
        Joined joined;
        for (const Border& border : plan.borders) {
            if (border.closed.empty() || !border.openings.empty()) {
                joined.join(border.regionA, border.regionB);
            }
        }
        std::vector<Point> placed;
        struct Place {
            std::size_t border = 0;
            std::size_t index = 0;
            std::int32_t width = 0;
            Candidate candidate;
            std::int32_t cost = 0;
        };
        for (std::size_t n = 0; n < planned.size(); ++n) {
            const auto& [home, wanted] = planned[n];
            const Point origin = plan.borders[home].path[wanted.index];
            // Its own border, then those of the same river that part the same kind of neighbours.
            std::vector<std::size_t> reach{home};
            for (const Chain& chain : plan.chains) {
                if (chain.material != Material::Water ||
                    std::ranges::find(chain.borders, static_cast<std::int32_t>(home)) ==
                        chain.borders.end()) {
                    continue;
                }
                for (const std::int32_t b : chain.borders) {
                    if (at(b) != home && plan.borders[at(b)].relation == plan.borders[home].relation) {
                        reach.push_back(at(b));
                    }
                }
            }
            // What a place costs for where it is, whatever stands there.
            const auto away = [&](std::size_t b, Point p) {
                std::int32_t cost = length(p.x - origin.x, p.y - origin.y) * 2 / kSub;
                cost += b != home ? 500 : 0;
                // Two crossings close together leave a pond between them.
                bool crowded = false;
                for (std::size_t other = 0; other < planned.size(); ++other) {
                    const Point centre = planned[other].opening.centre;
                    crowded = crowded || (other != n && length(centre.x - p.x, centre.y - p.y) < spacing);
                }
                return cost + (crowded ? 2000 : 0);
            };
            const auto forEachPoint = [&](const auto& visit) {
                for (const std::size_t b : reach) {
                    const std::vector<Point>& path = plan.borders[b].path;
                    const std::vector<std::int32_t> arc = arcs(path);
                    for (std::size_t k = 1; k + 1 < path.size(); ++k) {
                        if (std::min(arc[k], arc.back() - arc[k]) >= kEndRoom * kSub ||
                            (b == home && k == wanted.index)) {
                            const Point p = path[k];
                            visit(b, k, p, (p.x + kSub / 2) / kSub, (p.y + kSub / 2) / kSub);
                        }
                    }
                }
            };

            std::optional<Place> best;
            std::optional<VertexMask> aligned;
            forEachPoint([&](std::size_t b, std::size_t k, Point p, std::int32_t x, std::int32_t y) {
                for (const bool northSouth : {false, true}) {
                    const auto run =
                        waterNear(masks.barrier, northSouth, northSouth ? x : y, northSouth ? y : x);
                    if (!run) {
                        continue;
                    }
                    const std::int32_t found = run->second - run->first + 1;
                    const std::int32_t across = found > kSpan ? kNarrow : std::max(found, 3);
                    const bool ford = across <= kFord;
                    const std::int32_t width = ford ? kFordWidth : across <= 6 ? 3 : across <= 8 ? 4 : 5;
                    VertexMask trial = masks.barrier;
                    const std::optional<std::int32_t> changed = alignRiver(
                        trial, masks.keepOpen, x, y, width, across, ford ? 1 : 2, northSouth, ragged);
                    if (!changed) {
                        continue;
                    }
                    std::optional<Candidate> candidate = measure(trial, x, y, width, northSouth);
                    // The crossing stays on the line the river was drawn along: whether the river still
                    // closes the land is judged by stopping up the water there.
                    if (!candidate || !bridgeFits(trial, *candidate) ||
                        std::abs(candidate->middle - (northSouth ? y : x)) > 2) {
                        continue;
                    }
                    candidate->crossing.bridge = !ford;
                    const std::int32_t cost = *changed * 2 + across * 10 + away(b, p);
                    if (!best || cost < best->cost) {
                        best = Place{b, k, width, *candidate, cost};
                        aligned = std::move(trial);
                    }
                }
            });
            if (!best) {
                forEachPoint([&](std::size_t b, std::size_t k, Point p, std::int32_t x, std::int32_t y) {
                    for (const bool northSouth : {false, true}) {
                        const std::optional<Candidate> candidate =
                            measure(masks.barrier, x, y, wanted.width, northSouth);
                        if (!candidate) {
                            continue;
                        }
                        const Crossing& crossing = candidate->crossing;
                        std::int32_t cost = crossing.water * 10 + crossing.skew * 8 + away(b, p);
                        // A long causeway is a ruled line across the land.
                        cost += crossing.water > kSpan ? 200 + (crossing.water - kSpan) * 30 : 0;
                        cost += crossing.skew > kSquare ? 100 : 0;
                        cost += candidate->wet ? 400 : 0;
                        if (!best || cost < best->cost) {
                            best = Place{b, k, wanted.width, *candidate, cost};
                        }
                    }
                });
            }

            // A second crossing in sight of one that already joins its two sides serves nobody.
            if (best) {
                const Border& taken = plan.borders[best->border];
                const Point here = taken.path[best->index];
                const bool seen = std::ranges::any_of(placed, [&](Point other) {
                    return length(other.x - here.x, other.y - here.y) < kSight * kSub;
                });
                if (seen && joined.of(taken.regionA) == joined.of(taken.regionB)) {
                    continue;
                }
                joined.join(taken.regionA, taken.regionB);
                placed.push_back(here);
                if (aligned) {
                    masks.barrier = std::move(*aligned);
                }
            }
            Opening opening = wanted;
            std::size_t border = home;
            if (best) {
                border = best->border;
                const Crossing& crossing = best->candidate.crossing;
                const Point p = plan.borders[border].path[best->index];
                const auto [x, y] = vertexOf(crossing.northSouth,
                                             (crossing.northSouth ? p.x + kSub / 2 : p.y + kSub / 2) / kSub,
                                             best->candidate.middle);
                opening.crossing = crossing;
                opening.index = best->index;
                opening.width = best->width;
                opening.centre = {x * kSub, y * kSub};
                opening.gap = (std::min(crossing.water, kSpan) + std::max(opening.width, 6) + 2) * kSub / 2;
                if (crossing.bridge) {
                    layBridge(crossing, masks);
                } else {
                    layStrip(crossing, ragged, masks);
                }
            }
            planned[n].opening = opening;
            plan.borders[border].openings.push_back(opening);
        }
    }

    void paveCrossings(const Context& context, const Plan& plan, Content& content) {
        const std::int32_t side = context.side();
        const core::ValueNoise rough = context.noise(Pass::Ground, 3, 3);
        const std::uint8_t worn = kindByte(sim::TerrainKind::GrassDirt);
        const std::uint8_t dirt = kindByte(sim::TerrainKind::Dirt);
        content.looks.assign(content.object.size(), {.baseTile = data::kNoSavedLook});
        std::int32_t subject = 0x30000;
        for (const Border& border : plan.borders) {
            for (const Opening& opening : border.openings) {
                const Crossing& crossing = opening.crossing;
                if (crossing.water == 0) {
                    continue;
                }
                const auto set = [&](std::size_t i, std::uint8_t kind) {
                    content.kind[i] = content.ground[i] = kind;
                };
                const auto lift = [&](std::size_t i, std::int32_t height) {
                    content.height[i] = content.under[i] =
                        static_cast<std::uint8_t>(std::clamp(height, 0, 100));
                };
                // Calls `visit(x, y, line, along)` for the vertices up to `aside` lines beside the strip
                // and `beyond` vertices past its ends.
                const auto around = [&](std::int32_t aside, std::int32_t beyond, const auto& visit) {
                    for (std::int32_t line = crossing.firstLine - aside; line <= crossing.lastLine + aside;
                         ++line) {
                        for (std::int32_t along = crossing.from - beyond; along <= crossing.to + beyond;
                             ++along) {
                            const auto [x, y] = vertexOf(crossing.northSouth, line, along);
                            if (x >= 0 && y >= 0 && x < side && y < side) {
                                visit(x, y, line, along);
                            }
                        }
                    }
                };
                const auto pastEnd = [&](std::int32_t along) {
                    return std::max({crossing.from - along, along - crossing.to, 0});
                };

                // The deck or track lies level, between the heights of its two banks.
                const std::int32_t middle = (crossing.firstLine + crossing.lastLine) / 2;
                std::int32_t level = 0;
                for (const std::int32_t end : {crossing.from, crossing.to}) {
                    const auto [x, y] = vertexOf(crossing.northSouth, middle, end);
                    level += content.under[cell(side, x, y)];
                }
                level /= 2;
                std::int32_t drop = kShoreStep;
                if (crossing.bridge) {
                    level = std::clamp(level, kLowestDeck, kHighestDeck);
                    drop = crossing.northSouth ? kDrop : kFrontDrop;
                }

                // Lines and vertices out from the crossing over which the ground keeps its own shape less.
                const std::int32_t shoulder = crossing.bridge ? 1 : 0;
                around(kEaseWater + shoulder, kEaseWater,
                       [&](std::int32_t x, std::int32_t y, std::int32_t line, std::int32_t along) {
                           const std::size_t i = cell(side, x, y);
                           const std::int32_t aside =
                               std::max({crossing.firstLine - line, line - crossing.lastLine, 0});
                           const std::int32_t own = content.height[i];
                           if (isDry(content.kind[i])) {
                               if (aside <= shoulder && pastEnd(along) < kEaseBank) {
                                   // A face is as deep at its ends as along its middle, so that its wall runs
                                   // straight into the bank instead of folding up within the last tile.
                                   const bool foot = crossing.bridge && aside == 1 && pastEnd(along) == 0;
                                   const std::int32_t meets = foot ? level - drop : level;
                                   const std::int32_t weight = kEaseBank - pastEnd(along);
                                   std::int32_t height = own + (meets - own) * weight / kEaseBank;
                                   // The outermost dry lines of an earth ford rise from the water to a low
                                   // bank, which leaves the track between them and sinks into the land past
                                   // the ends. The step to the track stays well below one that stops walking.
                                   if (!crossing.bridge &&
                                       (line == crossing.firstLine || line == crossing.lastLine)) {
                                       const std::int32_t stray =
                                           rough.sample(x, y).toInt() * (2 * kCrestPlay + 1) / 256 -
                                           kCrestPlay;
                                       height += (kCrestRise + stray) * weight / kEaseBank;
                                       content.pinned[i] = kPinnedCrest;
                                   }
                                   lift(i, height);
                                   // The ground comes to the deck, and is not let down to the water again.
                                   if (crossing.bridge && aside == 0) {
                                       content.pinned[i] = 1;
                                   }
                               }
                           } else if (content.kind[i] == kindByte(sim::TerrainKind::Water)) {
                               // A step in the water's surface shows as a dark or a bright line, so the
                               // river lies level for a line past each face's foot.
                               const std::int32_t weight =
                                   std::max(kEaseWater - std::max(aside - shoulder - 1, pastEnd(along)), 0);
                               lift(i, own + (level - drop - own) * weight / kEaseWater);
                           }
                       });

                // A worn track straight over the strip and on into the country, fading out unevenly. Its
                // edges stay a vertex clear of the water.
                around(0, kTrack, [&](std::int32_t x, std::int32_t y, std::int32_t line, std::int32_t along) {
                    const std::size_t i = cell(side, x, y);
                    if (!isDry(content.kind[i])) {
                        return;
                    }
                    const std::int32_t speck = rough.sample(x, y).toInt();
                    const std::int32_t reach = kTrack - 4 + speck * 5 / 256;
                    if (pastEnd(along) > reach) {
                        return;
                    }
                    const bool fading = pastEnd(along) > reach - 3;
                    // A ford is bare earth right to the water on both sides.
                    const bool ford = !crossing.bridge && pastEnd(along) == 0;
                    if (ford || (line > crossing.firstLine && line < crossing.lastLine)) {
                        // Plain earth at the very end of the strip, which paving meets without a third
                        // kind between them.
                        set(i, (fading || speck > 190) && pastEnd(along) > 0 ? worn : dirt);
                    } else if (pastEnd(along) > 1 && speck > 140) {
                        set(i, worn);
                    }
                });

                if (!crossing.bridge) {
                    continue;
                }
                // The deck humps over the river; seen from the front, its near side stands a little higher.
                const std::int32_t span = crossing.to - crossing.from;
                const std::int32_t rise = std::min(span, kMostRise);
                around(0, 0, [&](std::int32_t x, std::int32_t y, std::int32_t line, std::int32_t along) {
                    const std::int32_t t = along - crossing.from;
                    const bool south =
                        !crossing.northSouth && line >= crossing.lastLine - 1 && t > 0 && t < span;
                    lift(cell(side, x, y),
                         level + 4 * rise * t * (span - t) / (span * span) + (south ? kSouthLift : 0));
                });
                core::RandomStream random = context.random(Pass::Barriers, subject++);
                buildBridge(context, crossing, random, content);
            }
        }
    }

    VertexMask flowTurns(const Context& context, const Plan& plan) {
        VertexMask turns(context.side());
        // Backwards, so that where two rivers meet the one chosen first, the main one, is written last.
        for (auto chain = plan.chains.rbegin(); chain != plan.chains.rend(); ++chain) {
            if (chain->material != Material::Water) {
                continue;
            }
            const std::vector<Point> points = course(plan, *chain);
            const std::int32_t reach = chain->radius * 3 / 2 + 4 * kSub;
            std::int32_t turn = -1;
            for (std::size_t i = 0; i + 1 < points.size(); ++i) {
                const Point a = points[i >= kChord ? i - kChord : 0];
                const Point b = points[std::min(i + kChord, points.size() - 1)];
                const std::int32_t dx = b.x - a.x;
                const std::int32_t dy = b.y - a.y;
                // A turn is held until the course points well away from it, so that a reach near the line
                // between two does not flicker.
                const std::int64_t along = std::int64_t{turn == 0 || turn == 1 ? dx : -dx} +
                                           std::int64_t{turn == 1 || turn == 2 ? dy : -dy};
                if (turn < 0 || along * 1000 < std::int64_t{length(dx, dy)} * kHold) {
                    turn = turnOf(dx, dy);
                }
                stampSegment(turns, points[i], points[i + 1], reach, static_cast<std::uint8_t>(turn + 1));
            }
        }
        return turns;
    }

}
