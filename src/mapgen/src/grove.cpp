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
        enum class Salt : std::uint16_t { Centres = 1, Species = 2, Bunches = 3, Tiles = 4 };

        // The noises of the floor and the wood, each its own layer.
        enum class Layer : std::uint8_t {
            WarpX,
            WarpY,
            RagCoarse,
            RagFine,
            ToneWarpX,
            ToneWarpY,
            Dirt,
            DirtFine,
            Moss,
            MossFine,
            Glade,
            GladeFine,
            Edge,
            Fleck,
            Wood,
            BunchWarpX,
            BunchWarpY,
            Count
        };

        // Lattice spacing of each layer, in tenths of a tile.
        constexpr std::array<std::int32_t, static_cast<std::size_t>(Layer::Count)> kSpacing{
            80, 80, 32, 16, 30, 30, 45, 18, 30, 14, 40, 15, 22, 20, 50, 35, 35};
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

        constexpr double kBunchCell = 4.6;
        constexpr double kBunchCore = 2.8;
        constexpr double kTightShare = 0.80;
        constexpr double kLooseShare = 0.15;
        constexpr double kTightChance = 0.6; // beyond the core, where the chance is 1
        constexpr double kLooseChance = 0.4;
        constexpr double kEmptyChance = 0.03;
        constexpr double kOutsideChance = 0.012;
        constexpr std::uint32_t kGuestPercent = 6;
        constexpr std::uint32_t kOwnPercent = 70;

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

        // Depth of the floor's outline before it is ragged, in tiles, above 0 inside: three overlapping
        // ellipses, the main one and a lobe to either side of it.
        double outlineDepth(const Noises& noise, const Frame& frame, double x, double y) {
            const double px = x + 3.5 * noise.at(Layer::WarpX, x, y) - frame.x;
            const double py = y + 3.5 * noise.at(Layer::WarpY, x, y) - frame.y;
            const double u = px * frame.ax + py * frame.ay;
            const double v = py * frame.ax - px * frame.ay;
            const double a = 13.0 * frame.scale;
            const double b = 9.0 * frame.scale;
            const auto ellipse = [u, v](double cu, double cv, double halfU, double halfV) {
                const double du = (u - cu) / halfU;
                const double dv = (v - cv) / halfV;
                return (1.0 - std::sqrt(du * du + dv * dv)) * std::sqrt(halfU * halfV);
            };
            return std::max({ellipse(0.0, 0.0, 0.8 * a, 0.9 * b),
                             ellipse(0.55 * a, 0.45 * b, 0.48 * a, 0.62 * b),
                             ellipse(-0.55 * a, -0.45 * b, 0.5 * a, 0.6 * b)});
        }

        double ragged(const Noises& noise, double outline, double x, double y) {
            return outline + 2.0 * noise.at(Layer::RagCoarse, x, y) + 1.3 * noise.at(Layer::RagFine, x, y);
        }

        // The kind of a floor vertex, or Grass where the meadow stays.
        sim::TerrainKind floorKind(const Noises& noise, const Frame& frame, double x, double y) {
            const double f = ragged(noise, outlineDepth(noise, frame, x, y), x, y);
            const double tx = x + 1.8 * noise.at(Layer::ToneWarpX, x, y);
            const double ty = y + 1.8 * noise.at(Layer::ToneWarpY, x, y);
            const auto tone = [&](Layer layer) { return noise.at(layer, tx, ty); };
            sim::TerrainKind kind = sim::TerrainKind::Grass;
            if (f > 0.0) {
                kind = sim::TerrainKind::GrassDirt;
                if (f > 1.5 && tone(Layer::Dirt) + 0.45 * tone(Layer::DirtFine) > 0.08) {
                    kind = sim::TerrainKind::Dirt;
                }
                if (tone(Layer::Moss) + 0.4 * tone(Layer::MossFine) > 0.62) {
                    kind = sim::TerrainKind::Moss;
                }
                if (tone(Layer::Glade) + 0.45 * tone(Layer::GladeFine) > 0.66 ||
                    (f < 2.0 && tone(Layer::Edge) > 0.25)) {
                    kind = sim::TerrainKind::Grass;
                }
            } else if (f > -3.5 && tone(Layer::Fleck) > 0.42) {
                kind = sim::TerrainKind::GrassDirt;
            }
            return kind;
        }

        // Trees stand in bunches: one centre at a drawn point of every cell of a grid over the map.
        struct Bunch {
            double x = 0.0;
            double y = 0.0;
            double share = 0.0;    // decides whether it is tight, loose or empty
            std::size_t species{}; // which of the wood's four is its own
        };

        class Bunches {
        public:
            // Cells beyond the map on every side, more than a warped point can be nearest to.
            static constexpr std::int32_t kRim = 3;

            Bunches(const ElementInput& in)
                : m_edge(static_cast<std::int32_t>(in.size / kBunchCell) + 1 + 2 * kRim) {
                for (std::int32_t j = 0; j < m_edge; ++j) {
                    for (std::int32_t i = 0; i < m_edge; ++i) {
                        Draws draws(in, Salt::Bunches, static_cast<std::uint32_t>(j * m_edge + i));
                        Bunch bunch;
                        bunch.x = (i - kRim + draws.between(0.0, 1.0)) * kBunchCell;
                        bunch.y = (j - kRim + draws.between(0.0, 1.0)) * kBunchCell;
                        bunch.share = draws.between(0.0, 1.0);
                        bunch.species = static_cast<std::size_t>(draws.stream().below(4));
                        m_bunches.push_back(bunch);
                    }
                }
            }

            // The nearest to the point and the square of its distance.
            [[nodiscard]] std::pair<const Bunch*, double> nearest(double x, double y) const {
                const auto cellOf = [this](double v) {
                    return std::clamp(static_cast<std::int32_t>(v / kBunchCell + kRim), 2, m_edge - 3);
                };
                const std::int32_t cx = cellOf(x);
                const std::int32_t cy = cellOf(y);
                const Bunch* found = nullptr;
                double least = std::numeric_limits<double>::max();
                for (std::int32_t j = cy - 2; j <= cy + 2; ++j) {
                    for (std::int32_t i = cx - 2; i <= cx + 2; ++i) {
                        const Bunch& bunch = m_bunches[static_cast<std::size_t>(j * m_edge + i)];
                        const double square = (x - bunch.x) * (x - bunch.x) + (y - bunch.y) * (y - bunch.y);
                        if (square < least) {
                            least = square;
                            found = &bunch;
                        }
                    }
                }
                return {found, least};
            }

        private:
            std::int32_t m_edge;
            std::vector<Bunch> m_bunches;
        };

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
                    known = judge(pos) ? 1 : 0;
                }
                return known != 0;
            }

        private:
            [[nodiscard]] sim::AreaId areaOf(sim::TilePos pos) const {
                return m_display->passability().walkConnectAt(pos.x, pos.y, sim::Passability::Walk);
            }

            [[nodiscard]] bool judge(sim::TilePos pos) const {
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
                // A tree forbids only the diagonal step across its top-left corner. With these four tiles
                // walkable every such step keeps a way round in two straight ones.
                return areaOf({pos.x - 1, pos.y - 1}) != sim::kNoArea &&
                       areaOf({pos.x, pos.y - 1}) != sim::kNoArea &&
                       areaOf({pos.x - 1, pos.y}) != sim::kNoArea &&
                       mapdoc::treeFits(*m_map, *m_display, pos);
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

        // The tiles of the wood's trees, chosen in an order drawn per tile, so that no direction is favoured.
        std::vector<sim::TilePos> layWood(const ElementInput& in, const Noises& noise, const Bunches& bunches,
                                          Ground& ground, const Frame& frame) {
            struct Candidate {
                std::uint32_t order = 0;
                std::int32_t tile = 0;
                bool chosen = false;
            };
            std::vector<Candidate> candidates;
            const Box box = boxOf(frame, in.size);
            for (std::int32_t y = box.fromY; y < box.toY; ++y) {
                for (std::int32_t x = box.fromX; x < box.toX; ++x) {
                    const double mx = x + 0.5;
                    const double my = y + 0.5;
                    const double outline = outlineDepth(noise, frame, mx, my);
                    if (ragged(noise, outline, mx, my) <= -3.0) {
                        continue;
                    }
                    double chance = kOutsideChance;
                    const double depth = outline - 2.4 + 2.4 * noise.at(Layer::Wood, mx, my);
                    if (depth > 0.0) {
                        const auto [bunch, square] =
                            bunches.nearest(mx + 1.2 * noise.at(Layer::BunchWarpX, mx, my),
                                            my + 1.2 * noise.at(Layer::BunchWarpY, mx, my));
                        if (bunch->share < kTightShare) {
                            chance = square <= kBunchCore * kBunchCore ? 1.0 : kTightChance;
                        } else {
                            chance = bunch->share < kTightShare + kLooseShare ? kLooseChance : kEmptyChance;
                        }
                        if (depth <= 1.5) {
                            chance *= 0.6;
                        }
                    }
                    const std::int32_t tile = y * in.size + x;
                    Draws draws(in, Salt::Tiles, static_cast<std::uint32_t>(tile));
                    const std::uint32_t order = draws.stream().nextU32();
                    const bool chosen = draws.between(0.0, 1.0) < chance;
                    candidates.push_back({order, tile, chosen});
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
            // No tree beside it, and it would not be the third at an even spacing in a line, which would
            // read as planted.
            const auto apart = [&](sim::TilePos p) {
                for (std::int32_t dy = -3; dy <= 3; ++dy) {
                    for (std::int32_t dx = -3; dx <= 3; ++dx) {
                        if (dx == 0 && dy == 0) {
                            continue;
                        }
                        const bool there = tree(p.x + dx, p.y + dy);
                        if ((there && std::abs(dx) <= 1 && std::abs(dy) <= 1) ||
                            (there && (tree(p.x - dx, p.y - dy) || tree(p.x + 2 * dx, p.y + 2 * dy)))) {
                            return false;
                        }
                    }
                }
                return true;
            };
            std::vector<sim::TilePos> wood;
            for (const Candidate& candidate : candidates) {
                const sim::TilePos pos{candidate.tile % in.size, candidate.tile / in.size};
                if (candidate.chosen && ground.open(pos) && apart(pos)) {
                    taken[static_cast<std::size_t>((pos.y - box.fromY) * width + pos.x - box.fromX)] = 1;
                    wood.push_back(pos);
                }
            }
            return wood;
        }

        // Repaints the meadow of the wood's floor; what another element laid stays.
        void layFloor(const Noises& noise, const Frame& frame, const sim::World& display,
                      mapdoc::Stroke& map) {
            const sim::Terrain& terrain = map.data().map.terrain;
            const Box box = boxOf(frame, terrain.width());
            const auto free = [&](std::int32_t x, std::int32_t y) {
                return !terrain.containsTile(x, y) ||
                       (terrain.overlayAt(x, y) == sim::TileOverlay::None && display.houseAt({x, y}).empty());
            };
            std::vector<sim::TilePos> painted;
            for (std::int32_t y = box.fromY; y <= box.toY; ++y) {
                for (std::int32_t x = box.fromX; x <= box.toX; ++x) {
                    const sim::TerrainKind kind = floorKind(noise, frame, x, y);
                    if (kind != sim::TerrainKind::Grass && terrain.kindAt(x, y) == sim::TerrainKind::Grass &&
                        free(x - 1, y - 1) && free(x, y - 1) && free(x - 1, y) && free(x, y)) {
                        map.setKind(x, y, kind);
                        painted.push_back({x, y});
                    }
                }
            }
            // The meadow's tiles all show their kind's one base picture, which would repeat over the floor.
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

        // The species are those a woodcutter replants on grass with dirt, most of this floor.
        void plant(const ElementInput& in, const Bunches& bunches, const Noises& noise,
                   std::span<const sim::TilePos> wood, std::size_t player, mapdoc::Stroke& map) {
            const sim::TreeRules& trees = map.rules().sim.treeRules;
            const auto typeOf = [&](sim::TerrainKind kind) {
                const auto corner = static_cast<std::uint8_t>(kind);
                return trees.treeTypeOf({corner, corner, corner, corner});
            };
            const sim::TreeType floorType = typeOf(sim::TerrainKind::GrassDirt);
            const sim::TreeType meadowType = typeOf(sim::TerrainKind::Grass);
            if (floorType == sim::kNoTreeType || meadowType == sim::kNoTreeType) {
                return;
            }
            Draws woodDraws(in, Salt::Species, static_cast<std::uint32_t>(player));
            std::array<std::uint8_t, 4> species{};
            for (std::uint8_t& sapling : species) {
                sapling = trees.pickSapling(floorType, woodDraws.stream());
            }
            for (const sim::TilePos pos : wood) {
                const double mx = pos.x + 0.5;
                const double my = pos.y + 0.5;
                const Bunch& bunch = *bunches
                                          .nearest(mx + 1.2 * noise.at(Layer::BunchWarpX, mx, my),
                                                   my + 1.2 * noise.at(Layer::BunchWarpY, mx, my))
                                          .first;
                Draws draws(in, Salt::Tiles, static_cast<std::uint32_t>(pos.y * in.size + pos.x));
                core::RandomStream& random = draws.stream();
                // The first two decided the tile's turn and whether it takes a tree at all.
                (void)random.nextU32();
                (void)random.nextU32();
                const auto guest = static_cast<std::uint32_t>(random.below(100));
                const auto own = static_cast<std::uint32_t>(random.below(100));
                const auto any = static_cast<std::size_t>(random.below(4));
                std::uint8_t sapling = species[own < kOwnPercent ? bunch.species : any];
                if (guest < kGuestPercent) {
                    sapling = trees.pickSapling(meadowType, random);
                }
                map.setObject(pos.x, pos.y, mapdoc::treeStageObject(trees, sapling, mapdoc::TreeStage::Full));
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
        const Noises noise(in);
        const Bunches bunches(in);
        const Homes homes = homesOf(in, map);
        const std::vector<sim::TilePos>& entrances = homes.entrances;

        for (std::size_t player = 0; player < in.starts.size(); ++player) {
            Ground ground(in, map, display.world(), homes, player);
            bool laid = false;
            for (Frame frame : centresOf(in, calm, ground, entrances[player], player)) {
                std::vector<sim::TilePos> wood = layWood(in, noise, bunches, ground, frame);
                std::int32_t count = static_cast<std::int32_t>(wood.size());
                for (std::int32_t laying = 1;
                     laying < kMaxLayings && count > 0 && (count < fewest || count > most); ++laying) {
                    frame.scale *= std::sqrt(static_cast<double>(wanted) / count);
                    wood = layWood(in, noise, bunches, ground, frame);
                    count = static_cast<std::int32_t>(wood.size());
                }
                const auto near = [&](sim::TilePos pos) {
                    return squareDistance(pos, entrances[player]) <= kMaxNearestTree * kMaxNearestTree;
                };
                if (count >= fewest && count <= most && std::ranges::any_of(wood, near)) {
                    layFloor(noise, frame, display.world(), map);
                    plant(in, bunches, noise, wood, player, map);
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
