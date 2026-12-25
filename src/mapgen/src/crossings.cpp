#include "town_layout.hpp"
#include "work.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <optional>

// Where a river is crossed, and which way it flows. The river keeps its own course and width except right
// at a crossing, where its banks are lined up: an earth ford through a narrow stream, a stone bridge as
// long as the water is wide over anything broader, both along a row or a column.
namespace kr::mapgen::detail {

    namespace {

        constexpr std::int32_t kEndRoom = 4; // tiles it keeps off the ends of its border
        constexpr std::int32_t kSeek = 6;    // vertices a line's water may lie off the line beside it
        constexpr std::int32_t kWidest = 30; // water vertices past which a line runs along the river
        constexpr std::int32_t kSpan = 11;   // the longest water run a short straight deck can take
        // Water vertices: a wider river than a short deck takes is given this width under a long bridge,
        // which holds four piers, four tiles apart, clear of both banks. Past the widest such river it
        // is narrowed to a short bridge instead, as widening or narrowing further would show.
        constexpr std::int32_t kLongAcross = 17;
        constexpr std::int32_t kLongestWiden = 21;
        constexpr std::int32_t kLongSpan = 14; // deck tiles from which a bridge is a long one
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
        constexpr std::int32_t kFordWidth = 3; // tiles of earth a ford is walked over, banks included
        constexpr std::int32_t kThinFord = 2;  // the same where three do not fit
        // What a place costs for offering only the lesser crossing its river could have.
        constexpr std::int32_t kThinFordCost = 100;
        constexpr std::int32_t kNarrowedCost = 200;
        constexpr std::int32_t kSight = 24; // tiles within which two crossings are seen together
        // Height units: how far the banks along an earth ford stand above its track, and how much a vertex
        // of them strays from that, so that they do not look ruled.
        constexpr std::int32_t kCrestRise = 11;
        constexpr std::int32_t kCrestPlay = 2;
        // Height units the narrowest ford, which has no banks, strays from level, like the ground round it.
        constexpr std::int32_t kThinPlay = 1;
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
        // The arch of a long deck, lower where it runs north-south: seen from above the face only grows.
        constexpr std::int32_t kLongRise = 24;
        constexpr std::int32_t kLongRiseNorthSouth = 14;
        // Per cent of the deck's lift over the river that the water takes, row by row away from a bridge
        // running east-west: behind it from its far edge, before it from the foot of the face. A first
        // row left low would seem to climb to the deck, and a fall in one row would show as a line.
        constexpr std::array<std::int32_t, 6> kBehind{85, 68, 50, 34, 20, 8};
        constexpr std::array<std::int32_t, 6> kBefore{100, 80, 60, 40, 22, 8};
        // Vertices across the patches a deck's paving wears into, and the values of their noise (0..255)
        // below which a vertex is earth and, deeper into a patch, worn grass.
        constexpr std::int32_t kWearCell = 3;
        constexpr std::int32_t kWearEarth = 112;
        constexpr std::int32_t kWearGrass = 80;
        constexpr std::int32_t kPitted = 18; // per cent of a deck's inner vertices sunk into a pit

        // Tiles drawn by their corners, the art turned `rotation` quarter turns.
        constexpr std::uint16_t kEarth = 35; // to 37
        constexpr std::uint16_t kWorn = 34;
        constexpr std::uint16_t kOneCobble = 38;    // north-east corner, the rest earth
        constexpr std::uint16_t kTwoCobble = 39;    // north corners
        constexpr std::uint16_t kOneWornEarth = 87; // north-east corner earth, the rest worn grass
        constexpr std::uint16_t kTwoWornEarth = 88; // north corners earth
        constexpr std::uint16_t kOneWorn = 89;      // north-west corner earth but for the south-west one
        constexpr std::uint16_t kOpenWater = 192;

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

        // Whether a bridge can stand where `candidate` was measured over water meant to be `across` wide.
        bool bridgeFits(const VertexMask& barrier, const Candidate& candidate, std::int32_t across) {
            const Crossing& crossing = candidate.crossing;
            const std::int32_t longest = std::max(kSpan, across);
            if (candidate.wet || crossing.water < 3 || crossing.water > longest || crossing.skew > kSquare ||
                crossing.to - crossing.from > longest + 1) {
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
                    // Water lies along the whole span beside both sides of the deck.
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

        // The tile drawn for corners of earth, worn grass and cobbles, listed north-west, north-east,
        // south-east, south-west. Cobbles have no art beside worn grass, which counts as earth there.
        data::TileLook surfaceTile(const std::array<std::uint8_t, 4>& corners, core::RandomStream& random) {
            const auto look = [](std::uint16_t tile, std::int32_t rotation) {
                return data::TileLook{.baseTile = tile, .rotation = static_cast<std::uint8_t>(rotation & 3)};
            };
            const std::uint8_t cobble = kindByte(sim::TerrainKind::CobbleStone);
            const std::uint8_t worn = kindByte(sim::TerrainKind::GrassDirt);
            const bool paved = std::ranges::find(corners, cobble) != corners.end();
            const std::uint8_t mark = paved ? cobble : worn;
            std::int32_t count = 0;
            std::int32_t first = 0; // of a run of marked corners, clockwise
            for (std::int32_t k = 0; k < 4; ++k) {
                const bool here = corners[at(k)] == mark;
                count += here ? 1 : 0;
                first = here && corners[at((k + 3) % 4)] != mark ? k : first;
            }
            const bool opposite = count == 2 && (corners[0] == mark) == (corners[2] == mark);
            const std::int32_t turn = random.below(4);
            if (paved) {
                if (count >= 3) {
                    return look(kPaving, turn);
                }
                return count == 2 && !opposite ? look(kTwoCobble, first) : look(kOneCobble, first + 3);
            }
            switch (count) {
            case 4:
                return look(kWorn, turn);
            case 3:
                return look(kOneWornEarth, first + 2);
            case 2:
                if (!opposite) {
                    return look(kTwoWornEarth, first + 2);
                }
                break;
            case 1:
                return look(kOneWorn, first + 1);
            default:
                break;
            }
            return look(static_cast<std::uint16_t>(kEarth + random.below(3)), turn);
        }

        // The tiles of a bridge, the ground its deck shows, and the vertices its paving runs on to from
        // each end.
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

            // A wall seen from the side is its face alone, and the ground runs right up to it: a parapet
            // tile has paving painted on it, which would leave an unworn strip along the wall. Only the
            // far wall of a bridge running east-west, whose face is out of sight, is a parapet.
            const std::int32_t firstRow = northSouth ? crossing.firstLine : crossing.firstLine + 1;

            // Cobbles worn through to earth in ragged patches, grassed over in their middles, that reach
            // the walls and here and there run off an end. A vertex at an end is never grass, which the
            // tiles beyond could not join to the paving.
            const core::ValueNoise wear = context.noise(Pass::Barriers, 4, kWearCell);
            const std::size_t wornBefore = content.wornEnds.size();
            for (std::int32_t line = firstRow; line <= crossing.lastLine; ++line) {
                for (std::int32_t along = crossing.from; along <= crossing.to; ++along) {
                    const auto [x, y] = vertexOf(northSouth, line, along);
                    const std::int32_t sound = wear.sample(x, y).toInt();
                    const bool end = along == crossing.from || along == crossing.to;
                    const std::size_t i = cell(side, x, y);
                    if (end && sound >= kWearEarth) {
                        continue;
                    }
                    const sim::TerrainKind kind = sound >= kWearEarth          ? sim::TerrainKind::CobbleStone
                                                  : sound >= kWearGrass || end ? sim::TerrainKind::Dirt
                                                                               : sim::TerrainKind::GrassDirt;
                    content.kind[i] = content.ground[i] = kindByte(kind);
                    if (end) {
                        content.wornEnds.push_back(i);
                    }
                }
            }

            // A parapet piece stands on one edge of its tile; the two ids differ in their stones.
            const bool other = random.chance(1, 2);
            for (std::int32_t along = crossing.from; along < crossing.to; ++along) {
                if (northSouth) {
                    put(crossing.firstLine - 1, along, kFace, 1);
                    put(crossing.lastLine, along, kFace, 3);
                } else {
                    put(crossing.firstLine, along, other ? kParapetOther : kParapet, other ? 2 : 0);
                    put(crossing.lastLine, along, kFace, 0);
                    // The water behind lies as high as the far edge, on plain water tiles up to it.
                    const auto wet = [&](std::int32_t a) {
                        const auto [x, y] = vertexOf(northSouth, crossing.firstLine - 1, a);
                        return content.kind[cell(side, x, y)] == kindByte(sim::TerrainKind::Water);
                    };
                    if (wet(along) && wet(along + 1)) {
                        put(crossing.firstLine - 1, along, kOpenWater, 1);
                    }
                }
                for (std::int32_t line = firstRow; line < crossing.lastLine; ++line) {
                    const auto [x, y] = vertexOf(northSouth, line, along);
                    const std::array corners{
                        content.kind[cell(side, x, y)], content.kind[cell(side, x + 1, y)],
                        content.kind[cell(side, x + 1, y + 1)], content.kind[cell(side, x, y + 1)]};
                    const data::TileLook look = surfaceTile(corners, random);
                    put(line, along, look.baseTile, look.rotation);
                }
            }

            // Only the face turned to the viewer stands on piers.
            const std::int32_t piers = northSouth || length <= 5 ? 0
                                       : length <= 9             ? 1
                                       : length < kLongSpan + 2  ? 2
                                                                 : 4;
            const auto isWater = [](std::uint8_t kind) { return kind == kindByte(sim::TerrainKind::Water); };
            for (std::int32_t p = 1; p <= piers; ++p) {
                // Four piers stand four tiles apart, the outer two as far from their ends.
                const std::int32_t along = piers == 4 ? crossing.from + (length - 14) / 2 + 4 * (p - 1)
                                                      : crossing.from + length * p / (piers + 1) - 1;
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
                        if (x < 0 || y < 0 || x >= side || y >= side) {
                            continue;
                        }
                        // A patch of earth that reaches the end of the deck runs on in place of paving.
                        if (std::find(content.wornEnds.begin() + static_cast<std::ptrdiff_t>(wornBefore),
                                      content.wornEnds.end(), cell(side, x, y)) != content.wornEnds.end()) {
                            break;
                        }
                        run.push_back(cell(side, x, y));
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

        // A crossing found by lining up the river, with the masks that hold it.
        struct Aligned {
            Candidate candidate;
            VertexMask barrier;
            std::int32_t width = 0;
            std::int32_t cost = 0; // whatever its place
        };

        // The best bridge or earth ford the water at vertex (x, y) can take along the axis once the river is
        // lined up with it.
        std::optional<Aligned> alignedCrossing(const Masks& masks, std::int32_t x, std::int32_t y,
                                               bool northSouth, const core::ValueNoise& ragged) {
            const auto run = waterNear(masks.barrier, northSouth, northSouth ? x : y, northSouth ? y : x);
            if (!run) {
                return std::nullopt;
            }
            const std::int32_t found = run->second - run->first + 1;
            // The crossings this water could take, the best one first; the first that fits counts.
            struct Shape {
                std::int32_t across = 0; // water vertices
                std::int32_t width = 0;  // walkable tiles
                std::int32_t cost = 0;
            };
            std::array<Shape, 2> shapes{};
            const std::int32_t across = std::max(found, 3);
            if (found > kSpan) {
                const bool wide = found <= kLongestWiden;
                shapes = {Shape{wide ? kLongAcross : 0, 5, 0}, Shape{kNarrow, 4, wide ? kNarrowedCost : 0}};
            } else if (across <= kFord) {
                shapes = {Shape{across, kFordWidth, 0}, Shape{across, kThinFord, kThinFordCost}};
            } else {
                shapes[0] = Shape{across, across <= 6 ? 3 : across <= 8 ? 4 : 5, 0};
            }
            for (const Shape& shape : shapes) {
                if (shape.across == 0) {
                    continue;
                }
                const bool ford = shape.across <= kFord;
                VertexMask trial = masks.barrier;
                const std::optional<std::int32_t> changed = alignRiver(
                    trial, masks.keepOpen, x, y, shape.width, shape.across, ford ? 1 : 2, northSouth, ragged);
                if (!changed) {
                    continue;
                }
                std::optional<Candidate> candidate = measure(trial, x, y, shape.width, northSouth);
                // The crossing stays on the line the river was drawn along: whether the river still closes
                // the land is judged by stopping up the water there.
                if (!candidate || !bridgeFits(trial, *candidate, shape.across) ||
                    std::abs(candidate->middle - (northSouth ? y : x)) > 2) {
                    continue;
                }
                candidate->crossing.bridge = !ford;
                return Aligned{*candidate, std::move(trial), shape.width,
                               *changed * 2 + shape.across * 10 + shape.cost};
            }
            return std::nullopt;
        }

        // What a bare strip over the water as it lies costs, whatever its place.
        std::int32_t bareCost(const Candidate& candidate) {
            const Crossing& crossing = candidate.crossing;
            std::int32_t cost = crossing.water * 10 + crossing.skew * 8;
            // A long causeway is a ruled line across the land.
            cost += crossing.water > kSpan ? 200 + (crossing.water - kSpan) * 30 : 0;
            cost += crossing.skew > kSquare ? 100 : 0;
            cost += candidate.wet ? 400 : 0;
            return cost;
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
                    std::optional<Aligned> found = alignedCrossing(masks, x, y, northSouth, ragged);
                    if (!found) {
                        continue;
                    }
                    const std::int32_t cost = found->cost + away(b, p);
                    if (!best || cost < best->cost) {
                        best = Place{b, k, found->width, found->candidate, cost};
                        aligned = std::move(found->barrier);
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
                        const std::int32_t cost = bareCost(*candidate) + away(b, p);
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
                const std::int32_t water = std::min(crossing.water, crossing.bridge ? kLongAcross : kSpan);
                opening.gap = (water + std::max(opening.width, 6) + 2) * kSub / 2;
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

    void layCrossings(const Context& context, const pencil::Plan& plan, Layout& layout, Masks& masks) {
        constexpr std::int32_t kAround = 8; // tiles from the planned place a crossing may move
        std::vector<const pencil::Crossing*> planned;
        for (const pencil::Crossing& crossing : plan.crossings) {
            if (crossing.kind == pencil::CrossingKind::Bridge ||
                crossing.kind == pencil::CrossingKind::Ford) {
                planned.push_back(&crossing);
            }
        }
        // The ways that matter most are placed first, on the river as it was drawn.
        std::ranges::stable_sort(planned, {}, [](const pencil::Crossing* c) { return c->role; });
        const core::ValueNoise ragged = context.noise(Pass::Barriers, 3, 2);
        for (const pencil::Crossing* wanted : planned) {
            struct Near {
                Point point;
                std::int32_t off = 0;
            };
            std::vector<Near> points;
            const std::vector<Point>& course = plan.lines[at(wanted->line)].points;
            for (std::size_t i = 1; i < course.size(); ++i) {
                const Point a = course[i - 1];
                const Point b = course[i];
                const std::int32_t steps = length(b.x - a.x, b.y - a.y) / kSub + 1;
                for (std::int32_t s = 0; s <= steps; ++s) {
                    const Point p{a.x + (b.x - a.x) * s / steps, a.y + (b.y - a.y) * s / steps};
                    const std::int32_t off = length(p.x - wanted->at.x, p.y - wanted->at.y);
                    if (off <= kAround * kSub) {
                        points.push_back({p, off});
                    }
                }
            }
            std::ranges::stable_sort(points, {}, &Near::off);

            std::optional<Aligned> best;
            std::int32_t least = 0;
            const auto forEachPlace = [&](const auto& visit) {
                for (const Near& near : points) {
                    const std::int32_t x = (near.point.x + kSub / 2) / kSub;
                    const std::int32_t y = (near.point.y + kSub / 2) / kSub;
                    if (!masks.barrier.contains(x, y)) {
                        continue;
                    }
                    for (const bool northSouth : {false, true}) {
                        visit(x, y, northSouth, near.off * 2 / kSub);
                    }
                }
            };
            forEachPlace([&](std::int32_t x, std::int32_t y, bool northSouth, std::int32_t away) {
                std::optional<Aligned> found = alignedCrossing(masks, x, y, northSouth, ragged);
                if (found && (!best || found->cost + away < least)) {
                    least = found->cost + away;
                    best = std::move(found);
                }
            });
            if (best) {
                masks.barrier = std::move(best->barrier);
            } else {
                forEachPlace([&](std::int32_t x, std::int32_t y, bool northSouth, std::int32_t away) {
                    const std::optional<Candidate> candidate =
                        measure(masks.barrier, x, y, kFordWidth, northSouth);
                    if (candidate && (!best || bareCost(*candidate) + away < least)) {
                        least = bareCost(*candidate) + away;
                        best = Aligned{*candidate, {}, kFordWidth, 0};
                    }
                });
            }
            if (!best) {
                ++layout.lost;
                continue;
            }
            const Crossing& crossing = best->candidate.crossing;
            if (crossing.bridge) {
                layBridge(crossing, masks);
            } else {
                layStrip(crossing, ragged, masks);
            }
            layout.strips.push_back(crossing);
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

                // The deck humps over the river.
                const std::int32_t span = crossing.to - crossing.from;
                const bool longDeck = crossing.bridge && span >= kLongSpan;
                const std::int32_t rise = !longDeck ? std::min(span, kMostRise)
                                                    : (crossing.northSouth ? kLongRiseNorthSouth : kLongRise);
                const auto arch = [&](std::int32_t along) {
                    const std::int32_t t = std::clamp(along - crossing.from, 0, span);
                    return 4 * rise * t * (span - t) / (span * span);
                };
                // How far above its river a water vertex lies beside a bridge running east-west.
                const auto swell = [&](std::int32_t line, std::int32_t along) {
                    if (!crossing.bridge || crossing.northSouth) {
                        return 0;
                    }
                    const std::int32_t behind = crossing.firstLine - 1 - line;
                    const std::int32_t before = line - crossing.lastLine - 1;
                    std::int32_t up = 0;
                    if (behind >= 0 && behind < std::ssize(kBehind)) {
                        up = (drop + arch(along)) * kBehind[at(behind)] / 100;
                    } else if (longDeck && before >= 0 && before < std::ssize(kBefore)) {
                        // The face of a long bridge keeps its depth, so that its foot arches too.
                        up = arch(along) * kBefore[at(before)] / 100;
                    }
                    const std::int32_t past = std::max({crossing.from - along, along - crossing.to, 0});
                    return up * std::max(kEaseWater - past, 0) / kEaseWater;
                };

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
                                   // Behind a bridge running east-west the water meets the deck instead.
                                   const bool foot = crossing.bridge && aside == 1 && pastEnd(along) == 0 &&
                                                     (crossing.northSouth || line > crossing.lastLine);
                                   const std::int32_t meets = foot ? level - drop : level;
                                   const std::int32_t weight = kEaseBank - pastEnd(along);
                                   std::int32_t height = own + (meets - own) * weight / kEaseBank;
                                   // The outermost lines of a wide earth ford stand up beside the water, to
                                   // show that the river was filled in there, and are back down at its edge
                                   // on each side. The step to the track stays well below one that stops
                                   // walking. A narrow ford has no room for two such banks and lies plain.
                                   const bool thin = crossing.lastLine - crossing.firstLine == kThinFord;
                                   const auto stray = [&](std::int32_t play) {
                                       return rough.sample(x, y).toInt() * (2 * play + 1) / 256 - play;
                                   };
                                   if (!crossing.bridge && thin) {
                                       height += stray(kThinPlay) * weight / kEaseBank;
                                   } else if (!crossing.bridge &&
                                              (line == crossing.firstLine || line == crossing.lastLine)) {
                                       const std::int32_t outside =
                                           line == crossing.firstLine ? line - 1 : line + 1;
                                       const auto wet = [&](std::int32_t a) {
                                           const auto [wx, wy] = vertexOf(crossing.northSouth, outside, a);
                                           return wx >= 0 && wy >= 0 && wx < side && wy < side &&
                                                  content.kind[cell(side, wx, wy)] ==
                                                      kindByte(sim::TerrainKind::Water);
                                       };
                                       if (wet(along)) {
                                           const std::int32_t crest = kCrestRise + stray(kCrestPlay);
                                           height += wet(along - 1) && wet(along + 1) ? crest : crest / 2;
                                           content.pinned[i] = kPinnedCrest;
                                       }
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
                               lift(i, own + (level - drop - own) * weight / kEaseWater + swell(line, along));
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
                // Seen from the front the near side stands a little higher. Between the parapets the deck
                // is dented by use; a pit stays far from a step that would stop a walker.
                core::RandomStream random = context.random(Pass::Barriers, subject++);
                around(0, 0, [&](std::int32_t x, std::int32_t y, std::int32_t line, std::int32_t along) {
                    const bool inside = along > crossing.from && along < crossing.to;
                    const bool south = !crossing.northSouth && line >= crossing.lastLine - 1 && inside;
                    std::int32_t dent = 0;
                    if (inside && line > crossing.firstLine && line < crossing.lastLine) {
                        dent = random.chance(kPitted, 100) ? -random.between(5, 7) : random.between(-3, 2);
                    }
                    lift(cell(side, x, y), level + arch(along) + (south ? kSouthLift : 0) + dent);
                });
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
