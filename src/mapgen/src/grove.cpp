// Lengths are in tiles; a tile's middle is half a tile past its coordinates, where its top-left vertex is.
// All arithmetic is double with + - * / and sqrt alone, which round the same on every machine, and draws
// are taken one statement at a time, so that one seed is one map everywhere.

#include "grove.hpp"

#include <kr/core/logger.hpp>
#include <kr/core/value_noise.hpp>
#include <kr/data/house_footprint.hpp>
#include <kr/mapdoc/brush.hpp>
#include <kr/mapdoc/display_world.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <optional>
#include <tuple>

namespace kr::mapgen {

    namespace {

        // RngKey::salt of the grove's streams.
        enum class Salt : std::uint16_t {
            Centres = 1,
            Tiles = 2,
            Wood = 3,
            Trees = 4,
            Ground = 5,
            Litter = 6,
            Outline = 7
        };

        // The noises of the wood and its ground, each its own layer.
        enum class Layer : std::uint8_t { WarpX, WarpY, Rag, Patch, Moss, Gap, Wood, Earth, Count };

        // Lattice spacing of each layer, in tenths of a tile.
        constexpr std::array<std::int32_t, static_cast<std::size_t>(Layer::Count)> kSpacing{80, 80, 32, 45,
                                                                                            40, 30, 50, 70};
        constexpr std::uint16_t kNoiseSalt = 0x100;
        // How far outside the map a warped point may be read.
        constexpr std::int32_t kNoiseMargin = 32;

        constexpr std::int32_t kCentres = 64;
        constexpr double kNearestCentre = 12.0;
        constexpr double kFarthestCentre = 26.0;
        constexpr std::int32_t kRankRadius = 10;
        constexpr std::int32_t kMaxLayings = 4;
        constexpr std::int32_t kMaxNearestTree = 16;
        constexpr std::int32_t kEdgeMargin = 4;

        // Depth in the wood, in tiles from its ragged edge inwards: beyond kHeartDepth the crowns close,
        // beyond kBodyDepth the wood is open, down to kFringeDepth single trees stand.
        constexpr double kHeartDepth = 1.5;
        constexpr double kBodyDepth = 0.2;
        constexpr double kFringeDepth = -1.0;
        constexpr double kHeartChance = 0.55;
        constexpr double kBodyChance = 0.4;
        constexpr double kFringeChance = 0.12;
        constexpr double kGapNoise = 0.55;    // above it lies a gap of the wood
        constexpr double kGapShare = 0.1;     // of the chance, in a gap
        constexpr double kLooseChance = 0.45; // of the chance of a closed wood, in the loosest one
        // A wood less dense than kLooseBelow is loose: no two trees share a side, so that air shows between
        // the crowns, and their distances vary. Below kOpenBelow they stand wider still.
        constexpr double kLooseBelow = 0.45;
        constexpr double kOpenBelow = 0.2;
        constexpr double kLooseFringeChance = 0.35;
        constexpr double kGroundReach = 5.0;     // the changed ground ends about this far from the trees
        constexpr double kGroundFade = 3.5;      // and thins out over this many tiles before that
        constexpr std::int32_t kLitterReach = 4; // small objects lie this near a tree at most
        // A crown hides what lies up to this many tiles north of its trunk.
        constexpr std::int32_t kCrownHides = 3;
        // Earth reaches about this far from the trees that stand on it, ragged by two noises.
        constexpr double kEarthReach = 3.0;
        constexpr double kEarthBend = 2.0; // the coarse one, which shapes bays and tongues
        constexpr double kEarthRag = 2.0;  // the fine one
        // Outside the earth: loose tufts of it against its edge, then paler grass this far out.
        constexpr double kEarthTuftChance = 0.35;
        constexpr double kEarthHalo = 2.0;
        constexpr double kEarthHaloChance = 0.45;
        // Value noise in [-1, 1] over map points. Each layer's lattice is turned by an angle of its own, so
        // that nothing cut from it lines up in rows.
        class Noises {
        public:
            Noises(const ElementInput& in) : m_extent((in.size + 2 * kNoiseMargin) * 10) {
                for (std::size_t i = 0; i < kSpacing.size(); ++i) {
                    core::RngKey key = in.random;
                    key.salt = static_cast<std::uint16_t>(kNoiseSalt + i);
                    const core::NoiseLay lay{.turn =
                                                 1 + static_cast<std::int32_t>(i) % core::NoiseLay::kTurns};
                    m_layers.emplace_back(key, kSpacing[i], m_extent, m_extent, lay);
                }
            }

            [[nodiscard]] double at(Layer layer, double x, double y) const {
                const auto point = [this](double v) {
                    return std::clamp(static_cast<std::int32_t>((v + kNoiseMargin) * 10.0 + 0.5), 0,
                                      m_extent - 1);
                };
                const core::Fixed value =
                    m_layers[static_cast<std::size_t>(layer)].sample(point(x), point(y));
                return value.raw() / (127.5 * core::Fixed::kOneRaw) - 1.0;
            }

        private:
            std::int32_t m_extent;
            std::vector<core::ValueNoise> m_layers;
        };

        // The frame of one wood: its centre, the direction of its long axis and its size.
        struct Frame {
            double x = 0.0;
            double y = 0.0;
            double ax = 1.0;
            double ay = 0.0;
            double scale = 1.0;
        };

        // A tapered limb of a wood's outline in its frame at scale 1: from (u0, v0), where it reaches r0
        // to each side, to (u1, v1), where it reaches r1.
        struct Limb {
            double u0, v0, r0, u1, v1, r1;
        };

        // Three limbs of a bent spine whose width swells and narrows, and a tongue off one side of it, so
        // that every wood is long and has bays of its own.
        using Outline = std::array<Limb, 4>;

        Outline outlineOf(const ElementInput& in, std::size_t player) {
            Draws draws(in, Salt::Outline, static_cast<std::uint32_t>(player));
            struct Node {
                double u, v, r;
            };
            std::array<Node, 4> spine{};
            constexpr std::array<double, 4> kAlong{-11.0, -4.0, 4.0, 11.0};
            for (std::size_t i = 0; i < spine.size(); ++i) {
                const bool end = i == 0 || i + 1 == spine.size();
                spine[i].u = kAlong[i] + draws.between(-1.5, 1.5);
                spine[i].v = draws.between(-3.5, 3.5);
                spine[i].r = end ? draws.between(1.5, 3.0) : draws.between(2.0, 5.0);
            }
            const Node& root = spine[1 + draws.stream().below(2)];
            const double side = draws.stream().below(2) == 0 ? -1.0 : 1.0;
            const double u = root.u + draws.between(-5.0, 5.0);
            const double v = root.v + side * draws.between(6.0, 9.0);
            const double r = draws.between(1.0, 2.5);
            Outline outline{};
            for (std::size_t i = 0; i + 1 < spine.size(); ++i) {
                outline[i] = {spine[i].u,     spine[i].v,     spine[i].r,
                              spine[i + 1].u, spine[i + 1].v, spine[i + 1].r};
            }
            outline[3] = {root.u, root.v, 2.5, u, v, r};
            return outline;
        }

        // Depth of the wood at a point, in tiles from its ragged edge, above 0 inside.
        double woodDepth(const Noises& noise, const Outline& outline, const Frame& frame, double x,
                         double y) {
            const double px = x + 2.5 * noise.at(Layer::WarpX, x, y) - frame.x;
            const double py = y + 2.5 * noise.at(Layer::WarpY, x, y) - frame.y;
            const double u = (px * frame.ax + py * frame.ay) / frame.scale;
            const double v = (py * frame.ax - px * frame.ay) / frame.scale;
            double depth = std::numeric_limits<double>::lowest();
            for (const Limb& limb : outline) {
                const double du = limb.u1 - limb.u0;
                const double dv = limb.v1 - limb.v0;
                const double t =
                    std::clamp(((u - limb.u0) * du + (v - limb.v0) * dv) / (du * du + dv * dv), 0.0, 1.0);
                const double cu = u - limb.u0 - t * du;
                const double cv = v - limb.v0 - t * dv;
                depth = std::max(depth, limb.r0 + t * (limb.r1 - limb.r0) - std::sqrt(cu * cu + cv * cv));
            }
            // The coarser noise moves the edge in and out, the finer one frays it.
            return depth * frame.scale + 1.6 * noise.at(Layer::Wood, x, y) + noise.at(Layer::Rag, x, y);
        }

        // What sets one player's wood apart from another's.
        struct Look {
            const GroveKind* kind = nullptr;
            bool earth = false;
            double density = 0.0; // 0 loose, 1 closed
            // The species of the wood; one listed more often stands more often.
            std::vector<std::uint8_t> species{};
        };

        Look lookOf(const ElementInput& in, std::size_t player) {
            const std::vector<GroveKind>& kinds = in.numbers.grove.kinds;
            Draws draws(in, Salt::Wood, static_cast<std::uint32_t>(player));
            core::RandomStream& random = draws.stream();
            std::uint32_t total = 0;
            for (const GroveKind& kind : kinds) {
                total += static_cast<std::uint32_t>(kind.weight);
            }
            auto pick = static_cast<std::uint32_t>(random.below(total));
            std::size_t k = 0;
            while (pick >= static_cast<std::uint32_t>(kinds[k].weight)) {
                pick -= static_cast<std::uint32_t>(kinds[k].weight);
                ++k;
            }
            Look look{.kind = &kinds[k]};
            look.earth = static_cast<std::int32_t>(random.below(100)) < look.kind->earthPercent;
            look.density = draws.between(look.kind->densityLow / 100.0, look.kind->densityHigh / 100.0);
            // Three or four of the kind's species, the first drawn the commonest.
            std::vector<std::uint8_t> left = look.kind->species;
            const std::uint32_t wanted = 3 + static_cast<std::uint32_t>(random.below(2));
            for (std::uint32_t n = 0; n < wanted && !left.empty(); ++n) {
                const auto at =
                    static_cast<std::size_t>(random.below(static_cast<std::uint32_t>(left.size())));
                const std::size_t times = n == 0 ? 3 : n == 1 ? 2 : 1;
                look.species.insert(look.species.end(), times, left[at]);
                left.erase(left.begin() + static_cast<std::ptrdiff_t>(at));
            }
            return look;
        }
        std::int64_t squareDistance(sim::TilePos a, sim::TilePos b) {
            const std::int64_t dx = a.x - b.x;
            const std::int64_t dy = a.y - b.y;
            return dx * dx + dy * dy;
        }

        // Where each player is measured from, and the tile whose walk area is theirs: their storehouse's
        // entrance and the tile below it, or their start for both when they have no storehouse.
        struct Homes {
            std::vector<sim::TilePos> entrances;
            std::vector<sim::TilePos> doorsteps;
        };

        // Where one player's wood may put a tree, whatever the wood: looked up once per tile.
        class Ground {
        public:
            Ground(const ElementInput& in, const mapdoc::Stroke& map, const sim::World& display,
                   const Homes& homes, std::size_t player)
                : m_size(in.size), m_clear(in.numbers.grove.clearRadius), m_map(&map), m_display(&display),
                  m_entrances(homes.entrances), m_player(player),
                  m_known(static_cast<std::size_t>(in.size) * static_cast<std::size_t>(in.size), -1) {
                m_area = areaOf(homes.doorsteps[player]);
            }

            [[nodiscard]] bool open(sim::TilePos pos) {
                if (pos.x < 0 || pos.y < 0 || pos.x >= m_size || pos.y >= m_size) {
                    return false;
                }
                std::int8_t& known = m_known[static_cast<std::size_t>(pos.y * m_size + pos.x)];
                if (known < 0) {
                    known = reachable(pos) && mapdoc::treeFits(*m_map, *m_display, pos) ? 1 : 0;
                }
                return known != 0;
            }

            // Whether a small object may lie on `pos`. Unlike a tree it may lie beside one.
            [[nodiscard]] bool takesLitter(sim::TilePos pos) const {
                if (!reachable(pos)) {
                    return false;
                }
                const sim::Terrain& terrain = m_map->data().map.terrain;
                const mapdoc::TileState state = m_map->tile(pos.x, pos.y);
                if (state.object != sim::Terrain::kNoObject || state.deposit != sim::kDepositNone ||
                    terrain.overlayAt(pos.x, pos.y) != sim::TileOverlay::None ||
                    !m_display->houseAt(pos).empty() || !m_display->unitAt(pos).empty()) {
                    return false;
                }
                // An object south or east of a road or an entrance would stand on its corner.
                for (std::int32_t y = pos.y - 1; y <= pos.y; ++y) {
                    for (std::int32_t x = pos.x - 1; x <= pos.x; ++x) {
                        if (terrain.overlayAt(x, y) == sim::TileOverlay::Road ||
                            m_display->terrain().lockAt(x, y) != sim::TileLock::None) {
                            return false;
                        }
                    }
                }
                return true;
            }

        private:
            [[nodiscard]] sim::AreaId areaOf(sim::TilePos pos) const {
                return m_display->passability().walkConnectAt(pos.x, pos.y, sim::Passability::Walk);
            }

            // The player's own ground, where something that blocks a diagonal step closes no way.
            [[nodiscard]] bool reachable(sim::TilePos pos) const {
                if (pos.x < kEdgeMargin || pos.y < kEdgeMargin || pos.x >= m_size - kEdgeMargin ||
                    pos.y >= m_size - kEdgeMargin || m_area == sim::kNoArea || areaOf(pos) != m_area) {
                    return false;
                }
                const std::int64_t own = squareDistance(pos, m_entrances[m_player]);
                for (std::size_t p = 0; p < m_entrances.size(); ++p) {
                    const std::int64_t square = squareDistance(pos, m_entrances[p]);
                    if (square < std::int64_t{m_clear} * m_clear || (p != m_player && square <= own)) {
                        return false;
                    }
                }
                // A tree or a stump forbids only the diagonal step across its top-left corner. With these
                // four tiles walkable every such step keeps a way round in two straight ones.
                return areaOf({pos.x - 1, pos.y - 1}) != sim::kNoArea &&
                       areaOf({pos.x, pos.y - 1}) != sim::kNoArea &&
                       areaOf({pos.x - 1, pos.y}) != sim::kNoArea;
            }

            std::int32_t m_size;
            std::int32_t m_clear;
            const mapdoc::Stroke* m_map;
            const sim::World* m_display;
            std::span<const sim::TilePos> m_entrances;
            std::size_t m_player;
            sim::AreaId m_area = sim::kNoArea;
            std::vector<std::int8_t> m_known; // -1 not looked at yet
        };

        // The tiles a wood of this frame can reach, clipped to the map: [from, to).
        struct Box {
            std::int32_t fromX, fromY, toX, toY;
        };

        Box boxOf(const Frame& frame, std::int32_t size) {
            const double reach = 22.0 * frame.scale + 12.0;
            const auto clip = [size](double v) { return std::clamp(static_cast<std::int32_t>(v), 0, size); };
            return {clip(frame.x - reach), clip(frame.y - reach), clip(frame.x + reach + 1.0),
                    clip(frame.y + reach + 1.0)};
        }

        // How close the wood lets another tree come.
        enum class Room : std::uint8_t { Heart, Body, Fringe };

        // The least square distance a tree of a loose wood keeps to those laid before it, drawn per tile:
        // some stand in pairs and others well apart, so that neither rows nor a lattice form.
        std::int32_t looseSquare(double draw, bool open) {
            const std::int32_t square = draw < 0.2 ? 2 : draw < 0.45 ? 4 : draw < 0.75 ? 8 : 10;
            return open && square < 8 ? square + 2 : square;
        }

        // The tiles of the wood's trees, chosen in an order drawn per tile, so that no direction is favoured.
        std::vector<sim::TilePos> layWood(const ElementInput& in, const Noises& noise, Ground& ground,
                                          const Outline& outline, const Frame& frame, double density) {
            const bool loose = density < kLooseBelow;
            struct Candidate {
                std::uint32_t order = 0;
                std::int32_t tile = 0;
                bool chosen = false;
                Room room = Room::Heart;
                std::int32_t apart = 0; // of a loose wood
            };
            std::vector<Candidate> candidates;
            const Box box = boxOf(frame, in.size);
            for (std::int32_t y = box.fromY; y < box.toY; ++y) {
                for (std::int32_t x = box.fromX; x < box.toX; ++x) {
                    const double mx = x + 0.5;
                    const double my = y + 0.5;
                    const double depth = woodDepth(noise, outline, frame, mx, my);
                    if (depth <= kFringeDepth) {
                        continue;
                    }
                    double chance = depth > kHeartDepth  ? kHeartChance
                                    : depth > kBodyDepth ? kBodyChance
                                                         : kFringeChance;
                    if (noise.at(Layer::Gap, mx, my) > kGapNoise) {
                        chance *= kGapShare;
                    }
                    chance *= kLooseChance + (1.0 - kLooseChance) * density;
                    if (loose) {
                        chance = depth > kBodyDepth ? 1.0 : kLooseFringeChance;
                    }
                    const std::int32_t tile = y * in.size + x;
                    Draws draws(in, Salt::Tiles, static_cast<std::uint32_t>(tile));
                    const std::uint32_t order = draws.stream().nextU32();
                    const bool chosen = draws.between(0.0, 1.0) < chance;
                    const Room room = depth > kHeartDepth  ? Room::Heart
                                      : depth > kBodyDepth ? Room::Body
                                                           : Room::Fringe;
                    const std::int32_t apart =
                        loose ? looseSquare(draws.between(0.0, 1.0), density < kOpenBelow) : 0;
                    candidates.push_back({order, tile, chosen, room, apart});
                }
            }
            std::ranges::sort(candidates, {}, [](const Candidate& c) { return std::tie(c.order, c.tile); });

            const std::int32_t width = box.toX - box.fromX;
            const std::int32_t height = box.toY - box.fromY;
            std::vector<std::uint8_t> taken(
                static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 0);
            const auto tree = [&](std::int32_t x, std::int32_t y) {
                return x >= box.fromX && y >= box.fromY && x < box.toX && y < box.toY &&
                       taken[static_cast<std::size_t>((y - box.fromY) * width + x - box.fromX)] != 0;
            };
            // In the heart trees may stand side by side, but neither fill a square of four nor make a
            // run of three, which would read as planted. Farther out they touch by corners at most, and
            // in the fringe not at all.
            const auto fits = [&](sim::TilePos p, Room room, std::int32_t apart) {
                if (loose) {
                    // Threes may stand close, more would be a thicket.
                    std::int32_t close = 0;
                    constexpr std::int32_t kAround = 3;
                    for (std::int32_t dy = -kAround; dy <= kAround; ++dy) {
                        for (std::int32_t dx = -kAround; dx <= kAround; ++dx) {
                            const std::int32_t square = dx * dx + dy * dy;
                            if (square > 0 && tree(p.x + dx, p.y + dy)) {
                                if (square < apart) {
                                    return false;
                                }
                                close += square <= 5 ? 1 : 0;
                            }
                        }
                    }
                    return close <= 2;
                }
                for (std::int32_t dy = -1; dy <= 1; ++dy) {
                    for (std::int32_t dx = -1; dx <= 1; ++dx) {
                        if ((dx == 0 && dy == 0) || !tree(p.x + dx, p.y + dy)) {
                            continue;
                        }
                        if (room == Room::Fringe || (room == Room::Body && (dx == 0 || dy == 0)) ||
                            tree(p.x - dx, p.y - dy) || tree(p.x + 2 * dx, p.y + 2 * dy) ||
                            (dx != 0 && dy != 0 && tree(p.x + dx, p.y) && tree(p.x, p.y + dy))) {
                            return false;
                        }
                    }
                }
                return true;
            };
            std::vector<sim::TilePos> wood;
            for (const Candidate& candidate : candidates) {
                const sim::TilePos pos{candidate.tile % in.size, candidate.tile / in.size};
                if (candidate.chosen && ground.open(pos) && fits(pos, candidate.room, candidate.apart)) {
                    taken[static_cast<std::size_t>((pos.y - box.fromY) * width + pos.x - box.fromX)] = 1;
                    wood.push_back(pos);
                }
            }
            return wood;
        }
        std::int64_t squareToWood(std::span<const sim::TilePos> wood, sim::TilePos pos) {
            std::int64_t nearest = std::numeric_limits<std::int64_t>::max();
            for (const sim::TilePos tree : wood) {
                nearest = std::min(nearest, squareDistance(tree, pos));
            }
            return nearest;
        }

        struct Planting {
            sim::TilePos pos;
            std::uint8_t sapling = 0;
        };

        // Which species each tree of the wood is. The kind's other species take their share in stretches of
        // the wood rather than tree by tree.
        std::vector<Planting> speciesOf(const ElementInput& in, const Noises& noise, const Look& look,
                                        std::span<const sim::TilePos> wood) {
            struct Tree {
                double other = 0.0; // the higher, the sooner it is one of the others
                std::int32_t tile = 0;
                std::uint32_t pick = 0;
            };
            std::vector<Tree> planted;
            for (const sim::TilePos pos : wood) {
                const std::int32_t tile = pos.y * in.size + pos.x;
                Draws draws(in, Salt::Trees, static_cast<std::uint32_t>(tile));
                const double jitter = draws.between(-0.6, 0.6);
                const std::uint32_t pick = draws.stream().nextU32();
                const double patch = noise.at(Layer::Patch, pos.x, pos.y);
                planted.push_back({patch + jitter, tile, pick});
            }
            std::ranges::sort(planted, std::greater{},
                              [](const Tree& t) { return std::tie(t.other, t.tile); });

            const std::vector<std::uint8_t>& others = look.kind->others;
            const std::size_t share =
                others.empty()
                    ? 0
                    : (planted.size() * static_cast<std::size_t>(look.kind->otherPercent) + 50) / 100;
            std::vector<Planting> result;
            for (std::size_t i = 0; i < planted.size(); ++i) {
                const std::vector<std::uint8_t>& list = i < share ? others : look.species;
                result.push_back({{planted[i].tile % in.size, planted[i].tile / in.size},
                                  list[planted[i].pick % list.size()]});
            }
            return result;
        }

        // Which vertices of `box` are cleared to earth: one patch round the given trees, reaching past them,
        // its outline bent and frayed, with no holes and no crumbs. No trees, no earth.
        class EarthPatch {
        public:
            EarthPatch(const Noises& noise, const Box& box, std::span<const sim::TilePos> trees)
                : m_box(box), m_width(box.toX - box.fromX + 1),
                  m_reach(static_cast<std::size_t>(m_width) *
                              static_cast<std::size_t>(box.toY - box.fromY + 1),
                          std::numeric_limits<double>::lowest()) {
                if (trees.empty()) {
                    m_set.assign(m_reach.size(), 0);
                    return;
                }
                for (std::int32_t y = box.fromY; y <= box.toY; ++y) {
                    for (std::int32_t x = box.fromX; x <= box.toX; ++x) {
                        const double own = std::sqrt(static_cast<double>(squareToWood(trees, {x, y})));
                        m_reach[index(x, y)] = kEarthReach + kEarthBend * noise.at(Layer::Earth, x, y) +
                                               kEarthRag * noise.at(Layer::Rag, x, y) - own;
                    }
                }
                for (const double reach : m_reach) {
                    m_set.push_back(reach > 0.0 ? 1 : 0);
                }
                smooth();
                smooth();
            }

            [[nodiscard]] bool earth(std::int32_t x, std::int32_t y) const {
                return x >= m_box.fromX && y >= m_box.fromY && x <= m_box.toX && y <= m_box.toY &&
                       m_set[index(x, y)] != 0;
            }

            // How many of the eight vertices round (x, y) are earth.
            [[nodiscard]] std::int32_t around(std::int32_t x, std::int32_t y) const {
                std::int32_t count = 0;
                for (std::int32_t dy = -1; dy <= 1; ++dy) {
                    for (std::int32_t dx = -1; dx <= 1; ++dx) {
                        count += (dx != 0 || dy != 0) && earth(x + dx, y + dy) ? 1 : 0;
                    }
                }
                return count;
            }

            // Tiles the patch's outline lies from (x, y), above 0 inside before the holes are filled.
            [[nodiscard]] double reach(std::int32_t x, std::int32_t y) const { return m_reach[index(x, y)]; }

        private:
            [[nodiscard]] std::size_t index(std::int32_t x, std::int32_t y) const {
                return static_cast<std::size_t>((y - m_box.fromY) * m_width + x - m_box.fromX);
            }

            void smooth() {
                std::vector<std::uint8_t> next = m_set;
                for (std::int32_t y = m_box.fromY; y <= m_box.toY; ++y) {
                    for (std::int32_t x = m_box.fromX; x <= m_box.toX; ++x) {
                        const std::int32_t count = around(x, y);
                        if (count >= 5) {
                            next[index(x, y)] = 1;
                        } else if (count <= 2) {
                            next[index(x, y)] = 0;
                        }
                    }
                }
                m_set = std::move(next);
            }

            Box m_box;
            std::int32_t m_width;
            std::vector<double> m_reach;
            std::vector<std::uint8_t> m_set;
        };

        // Clears the earth of a cleared wood and shifts the meadow's colour under and round the
        // rest. Each grass vertex is drawn on its own with a chance that thins out, so the ground has no edge
        // and no straight run.
        void layGround(const ElementInput& in, const Noises& noise, const Frame& frame,
                       std::span<const sim::TilePos> wood, bool cleared, const sim::World& display,
                       mapdoc::Stroke& map) {
            const sim::Terrain& terrain = map.data().map.terrain;
            const Box box = boxOf(frame, terrain.width());
            const EarthPatch patchOfEarth(noise, box, cleared ? wood : std::span<const sim::TilePos>{});
            const auto free = [&](std::int32_t x, std::int32_t y) {
                return !terrain.containsTile(x, y) ||
                       (terrain.overlayAt(x, y) == sim::TileOverlay::None && display.houseAt({x, y}).empty());
            };
            std::vector<sim::TilePos> painted;
            for (std::int32_t y = box.fromY; y <= box.toY; ++y) {
                for (std::int32_t x = box.fromX; x <= box.toX; ++x) {
                    const double r = std::sqrt(static_cast<double>(squareToWood(wood, {x, y})));
                    const double cover = std::clamp(
                        (kGroundReach + 2.5 * noise.at(Layer::Rag, x, y) - r) / kGroundFade, 0.0, 1.0);
                    const bool earth = patchOfEarth.earth(x, y);
                    const std::int32_t near = patchOfEarth.around(x, y);
                    const bool halo = patchOfEarth.reach(x, y) > -kEarthHalo;
                    if ((cover <= 0.0 && !earth && near == 0 && !halo) ||
                        terrain.kindAt(x, y) != sim::TerrainKind::Grass ||
                        !(free(x - 1, y - 1) && free(x, y - 1) && free(x - 1, y) && free(x, y))) {
                        continue;
                    }
                    Draws draws(in, Salt::Ground, static_cast<std::uint32_t>(y * (in.size + 1) + x));
                    const double draw = draws.between(0.0, 1.0);
                    const double patch = noise.at(Layer::Patch, x, y);
                    const bool moss = noise.at(Layer::Moss, x, y) > 0.4;
                    sim::TerrainKind kind = sim::TerrainKind::Grass;
                    if (earth || (near > 0 && draw < kEarthTuftChance)) {
                        kind = sim::TerrainKind::GrassDirt;
                    } else if (halo && draw < kEarthHaloChance) {
                        kind = sim::TerrainKind::PaleGrass;
                    } else if (draw < cover * std::clamp(0.55 + 0.6 * patch, 0.1, 0.9)) {
                        kind = moss ? sim::TerrainKind::Moss : sim::TerrainKind::PaleGrass;
                    }
                    if (kind != sim::TerrainKind::Grass) {
                        map.setKind(x, y, kind);
                        painted.push_back({x, y});
                    }
                }
            }
            // The meadow's tiles all show their kind's one base picture, which would repeat over the wood.
            for (const sim::TilePos vertex : painted) {
                for (std::int32_t y = vertex.y - 1; y <= vertex.y; ++y) {
                    for (std::int32_t x = vertex.x - 1; x <= vertex.x; ++x) {
                        if (terrain.containsTile(x, y)) {
                            map.setStyle(x, y, 0);
                        }
                    }
                }
            }
        }

        void plant(std::span<const Planting> trees, mapdoc::Stroke& map) {
            const sim::TreeRules& rules = map.rules().sim.treeRules;
            for (const Planting& tree : trees) {
                map.setObject(tree.pos.x, tree.pos.y,
                              mapdoc::treeStageObject(rules, tree.sapling, mapdoc::TreeStage::Full));
            }
        }

        // Strews the small objects of the kind through the wood and beside it, one by one.
        void layLitter(const ElementInput& in, std::span<const std::uint8_t> calm, const Look& look,
                       const Frame& frame, std::span<const sim::TilePos> wood, const Ground& ground,
                       mapdoc::Stroke& map) {
            const std::vector<std::uint8_t>& objects = look.kind->litter;
            struct Candidate {
                std::uint32_t order = 0;
                std::int32_t tile = 0;
                std::uint32_t pick = 0;
            };
            std::vector<Candidate> candidates;
            const Box box = boxOf(frame, in.size);
            for (std::int32_t y = box.fromY; y < box.toY; ++y) {
                for (std::int32_t x = box.fromX; x < box.toX; ++x) {
                    const std::int32_t tile = y * in.size + x;
                    const auto hides = [x, y](sim::TilePos tree) {
                        return std::abs(tree.x - x) <= 1 && tree.y >= y && tree.y - y <= kCrownHides;
                    };
                    if (calm[static_cast<std::size_t>(tile)] != 0 ||
                        squareToWood(wood, {x, y}) > kLitterReach * kLitterReach ||
                        std::ranges::any_of(wood, hides)) {
                        continue;
                    }
                    Draws draws(in, Salt::Litter, static_cast<std::uint32_t>(tile));
                    const std::uint32_t order = draws.stream().nextU32();
                    candidates.push_back({order, tile, draws.stream().nextU32()});
                }
            }
            std::ranges::sort(candidates, {}, [](const Candidate& c) { return std::tie(c.order, c.tile); });

            std::size_t left =
                objects.empty() ? 0 : wood.size() * static_cast<std::size_t>(look.kind->litterPercent) / 100;
            std::vector<sim::TilePos> laid;
            for (const Candidate& candidate : candidates) {
                if (left == 0) {
                    break;
                }
                const sim::TilePos pos{candidate.tile % in.size, candidate.tile / in.size};
                const auto close = [&](sim::TilePos other) { return squareDistance(other, pos) <= 2; };
                if (ground.takesLitter(pos) && std::ranges::none_of(laid, close)) {
                    map.setObject(pos.x, pos.y, objects[candidate.pick % objects.size()]);
                    laid.push_back(pos);
                    --left;
                }
            }
        }

        Homes homesOf(const ElementInput& in, const mapdoc::Stroke& map) {
            const auto& types = map.rules().sim.houseTypes.types;
            const std::vector<sim::TilePos> starts(in.starts.begin(), in.starts.end());
            Homes homes{.entrances = starts, .doorsteps = starts};
            for (const content::MissionHouse& house : map.data().map.houses) {
                if (house.owner < starts.size() && types[house.type].key == "store") {
                    const data::FootprintTile tile = data::entranceTile(types[house.type], house.x, house.y);
                    homes.entrances[house.owner] = {tile.x, tile.y};
                    homes.doorsteps[house.owner] = {tile.x, tile.y + 1};
                }
            }
            return homes;
        }

        // The centres a player's wood is tried at, the most promising first.
        std::vector<Frame> centresOf(const ElementInput& in, std::span<const std::uint8_t> calm,
                                     Ground& ground, sim::TilePos entrance, std::size_t player) {
            struct Ranked {
                std::int32_t shut = 0;
                std::int32_t calm = 0;
                std::int32_t number = 0;
                Frame frame;
            };
            Draws draws(in, Salt::Centres, static_cast<std::uint32_t>(player));
            std::vector<Ranked> ranked;
            for (std::int32_t n = 0; n < kCentres; ++n) {
                double dx = 0.0;
                double dy = 0.0;
                double square = 0.0;
                do {
                    dx = draws.between(-kFarthestCentre, kFarthestCentre);
                    dy = draws.between(-kFarthestCentre, kFarthestCentre);
                    square = dx * dx + dy * dy;
                } while (square < kNearestCentre * kNearestCentre ||
                         square > kFarthestCentre * kFarthestCentre);
                Ranked centre{.number = n, .frame = {.x = entrance.x + 0.5 + dx, .y = entrance.y + 0.5 + dy}};
                std::tie(centre.frame.ax, centre.frame.ay) = draws.direction();
                const auto cx = static_cast<std::int32_t>(std::floor(centre.frame.x));
                const auto cy = static_cast<std::int32_t>(std::floor(centre.frame.y));
                for (std::int32_t y = cy - kRankRadius; y <= cy + kRankRadius; ++y) {
                    for (std::int32_t x = cx - kRankRadius; x <= cx + kRankRadius; ++x) {
                        if (squareDistance({x, y}, {cx, cy}) > kRankRadius * kRankRadius) {
                            continue;
                        }
                        centre.shut += ground.open({x, y}) ? 0 : 1;
                        if (x >= 0 && y >= 0 && x < in.size && y < in.size &&
                            calm[static_cast<std::size_t>(y * in.size + x)] != 0) {
                            ++centre.calm;
                        }
                    }
                }
                ranked.push_back(centre);
            }
            std::ranges::sort(ranked, {}, [](const Ranked& r) { return std::tie(r.shut, r.calm, r.number); });
            std::vector<Frame> frames;
            for (const Ranked& r : ranked) {
                frames.push_back(r.frame);
            }
            return frames;
        }

    }

    void layGrove(const ElementInput& in, std::span<const std::uint8_t> calm, mapdoc::Stroke& map,
                  std::vector<std::string>& failures) {
        const std::int32_t wanted = in.numbers.grove.startTrees;
        const std::int32_t fewest = wanted * 4 / 5;
        const std::int32_t most = wanted * 6 / 5;

        core::Logger log(core::LogLevel::Error, {});
        // Woods change no house, unit, lock or walk area, so one world serves every player.
        mapdoc::DisplayWorld display(map.data(), map.rules().sim, log);
        display.settle();
        const sim::TreeRules& trees = map.rules().sim.treeRules;
        const auto sapling = [&](std::uint8_t object) { return trees.isSapling(object); };
        // A small object must be one a house can be planned over and a unit can stand on.
        const sim::PassabilityRules& walking = display.world().passabilityRules();
        const auto litter = [&](std::uint8_t object) {
            return walking.canBeRemoved(object) && !walking.allBlocked(object);
        };
        for (const GroveKind& kind : in.numbers.grove.kinds) {
            if (!std::ranges::all_of(kind.species, sapling) || !std::ranges::all_of(kind.others, sapling)) {
                failures.emplace_back("grove: a species that is no sapling");
                return;
            }
            if (!std::ranges::all_of(kind.litter, litter)) {
                failures.emplace_back("grove: a small object that would block building or walking");
                return;
            }
        }
        const Noises noise(in);
        const Homes homes = homesOf(in, map);
        const std::vector<sim::TilePos>& entrances = homes.entrances;

        for (std::size_t player = 0; player < in.starts.size(); ++player) {
            Ground ground(in, map, display.world(), homes, player);
            const Look look = lookOf(in, player);
            const Outline outline = outlineOf(in, player);
            bool laid = false;
            for (Frame frame : centresOf(in, calm, ground, entrances[player], player)) {
                std::vector<sim::TilePos> wood = layWood(in, noise, ground, outline, frame, look.density);
                std::int32_t count = static_cast<std::int32_t>(wood.size());
                for (std::int32_t laying = 1;
                     laying < kMaxLayings && count > 0 && (count < fewest || count > most); ++laying) {
                    frame.scale *= std::sqrt(static_cast<double>(wanted) / count);
                    wood = layWood(in, noise, ground, outline, frame, look.density);
                    count = static_cast<std::int32_t>(wood.size());
                }
                const auto near = [&](sim::TilePos pos) {
                    return squareDistance(pos, entrances[player]) <= kMaxNearestTree * kMaxNearestTree;
                };
                if (count >= fewest && count <= most && std::ranges::any_of(wood, near)) {
                    const std::vector<Planting> planting = speciesOf(in, noise, look, wood);
                    layGround(in, noise, frame, wood, look.earth, display.world(), map);
                    plant(planting, map);
                    layLitter(in, calm, look, frame, wood, ground, map);
                    laid = true;
                    break;
                }
            }
            if (!laid) {
                failures.push_back("grove: no wood for player " + std::to_string(player + 1));
            }
        }
    }

}
