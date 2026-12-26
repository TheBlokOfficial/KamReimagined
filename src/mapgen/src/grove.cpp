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
        enum class Salt : std::uint16_t { Centres = 1, Species = 2, Tiles = 3 };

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
            Gap,
            Wood,
            Count
        };

        // Lattice spacing of each layer, in tenths of a tile.
        constexpr std::array<std::int32_t, static_cast<std::size_t>(Layer::Count)> kSpacing{
            80, 80, 32, 16, 30, 30, 45, 18, 30, 50};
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
        constexpr double kGapNoise = 0.55;  // above it lies a gap of the wood
        constexpr double kGapShare = 0.1;   // of the chance, in a gap
        constexpr double kFloorRound = 3.0; // the floor reaches this far round every tree
        constexpr std::uint32_t kMainPercent = 70;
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
            const double px = x + 2.5 * noise.at(Layer::WarpX, x, y) - frame.x;
            const double py = y + 2.5 * noise.at(Layer::WarpY, x, y) - frame.y;
            const double u = px * frame.ax + py * frame.ay;
            const double v = py * frame.ax - px * frame.ay;
            const double a = 9.0 * frame.scale;
            const double b = 6.5 * frame.scale;
            const auto ellipse = [u, v](double cu, double cv, double halfU, double halfV) {
                const double du = (u - cu) / halfU;
                const double dv = (v - cv) / halfV;
                return (1.0 - std::sqrt(du * du + dv * dv)) * std::sqrt(halfU * halfV);
            };
            return std::max({ellipse(0.0, 0.0, 0.8 * a, 0.9 * b),
                             ellipse(0.55 * a, 0.45 * b, 0.48 * a, 0.62 * b),
                             ellipse(-0.55 * a, -0.45 * b, 0.5 * a, 0.6 * b)});
        }

        // The kind of a floor vertex, or Grass where the meadow stays: one patch round the trees and under
        // the heart of the wood.
        sim::TerrainKind floorKind(const Noises& noise, const Frame& frame,
                                   std::span<const sim::TilePos> wood, std::int32_t x, std::int32_t y) {
            std::int32_t nearest = std::numeric_limits<std::int32_t>::max();
            for (const sim::TilePos tree : wood) {
                const std::int32_t dx = tree.x - x;
                const std::int32_t dy = tree.y - y;
                nearest = std::min(nearest, dx * dx + dy * dy);
            }
            const double f = std::max(kFloorRound - std::sqrt(static_cast<double>(nearest)),
                                      outlineDepth(noise, frame, x, y) - 1.5) +
                             1.1 * noise.at(Layer::RagCoarse, x, y) + 0.6 * noise.at(Layer::RagFine, x, y);
            if (f <= 0.0) {
                return sim::TerrainKind::Grass;
            }
            const double tx = x + 1.8 * noise.at(Layer::ToneWarpX, x, y);
            const double ty = y + 1.8 * noise.at(Layer::ToneWarpY, x, y);
            const double tone = noise.at(Layer::Dirt, tx, ty) + 0.45 * noise.at(Layer::DirtFine, tx, ty);
            return f > 1.4 && tone > -0.25 ? sim::TerrainKind::Dirt : sim::TerrainKind::GrassDirt;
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

        // How close the wood lets another tree come.
        enum class Room : std::uint8_t { Heart, Body, Fringe };

        // The tiles of the wood's trees, chosen in an order drawn per tile, so that no direction is favoured.
        std::vector<sim::TilePos> layWood(const ElementInput& in, const Noises& noise, Ground& ground,
                                          const Frame& frame) {
            struct Candidate {
                std::uint32_t order = 0;
                std::int32_t tile = 0;
                bool chosen = false;
                Room room = Room::Heart;
            };
            std::vector<Candidate> candidates;
            const Box box = boxOf(frame, in.size);
            for (std::int32_t y = box.fromY; y < box.toY; ++y) {
                for (std::int32_t x = box.fromX; x < box.toX; ++x) {
                    const double mx = x + 0.5;
                    const double my = y + 0.5;
                    const double depth =
                        outlineDepth(noise, frame, mx, my) + 1.6 * noise.at(Layer::Wood, mx, my);
                    if (depth <= kFringeDepth) {
                        continue;
                    }
                    double chance = depth > kHeartDepth  ? kHeartChance
                                    : depth > kBodyDepth ? kBodyChance
                                                         : kFringeChance;
                    if (noise.at(Layer::Gap, mx, my) > kGapNoise) {
                        chance *= kGapShare;
                    }
                    const std::int32_t tile = y * in.size + x;
                    Draws draws(in, Salt::Tiles, static_cast<std::uint32_t>(tile));
                    const std::uint32_t order = draws.stream().nextU32();
                    const bool chosen = draws.between(0.0, 1.0) < chance;
                    const Room room = depth > kHeartDepth  ? Room::Heart
                                      : depth > kBodyDepth ? Room::Body
                                                           : Room::Fringe;
                    candidates.push_back({order, tile, chosen, room});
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
            const auto fits = [&](sim::TilePos p, Room room) {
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
                if (candidate.chosen && ground.open(pos) && fits(pos, candidate.room)) {
                    taken[static_cast<std::size_t>((pos.y - box.fromY) * width + pos.x - box.fromX)] = 1;
                    wood.push_back(pos);
                }
            }
            return wood;
        }
        // Repaints the meadow of the wood's floor; what another element laid stays.
        void layFloor(const Noises& noise, const Frame& frame, std::span<const sim::TilePos> wood,
                      const sim::World& display, mapdoc::Stroke& map) {
            const sim::Terrain& terrain = map.data().map.terrain;
            const Box box = boxOf(frame, terrain.width());
            const auto free = [&](std::int32_t x, std::int32_t y) {
                return !terrain.containsTile(x, y) ||
                       (terrain.overlayAt(x, y) == sim::TileOverlay::None && display.houseAt({x, y}).empty());
            };
            std::vector<sim::TilePos> painted;
            for (std::int32_t y = box.fromY; y <= box.toY; ++y) {
                for (std::int32_t x = box.fromX; x <= box.toX; ++x) {
                    const sim::TerrainKind kind = floorKind(noise, frame, wood, x, y);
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

        // One species is the wood's main one; the others of the list are mixed into it.
        void plant(const ElementInput& in, std::span<const sim::TilePos> wood, std::size_t player,
                   mapdoc::Stroke& map) {
            const sim::TreeRules& trees = map.rules().sim.treeRules;
            const std::vector<std::uint8_t>& species = in.numbers.grove.species;
            const auto count = static_cast<std::uint32_t>(species.size());
            Draws woodDraws(in, Salt::Species, static_cast<std::uint32_t>(player));
            const std::uint8_t main = species[woodDraws.stream().below(count)];
            for (const sim::TilePos pos : wood) {
                Draws draws(in, Salt::Tiles, static_cast<std::uint32_t>(pos.y * in.size + pos.x));
                core::RandomStream& random = draws.stream();
                // The first two decided the tile's turn and whether it takes a tree at all.
                (void)random.nextU32();
                (void)random.nextU32();
                const auto own = static_cast<std::uint32_t>(random.below(100));
                const auto any = static_cast<std::size_t>(random.below(count));
                const std::uint8_t sapling = own < kMainPercent ? main : species[any];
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
        const sim::TreeRules& trees = map.rules().sim.treeRules;
        const auto sapling = [&](std::uint8_t object) { return trees.isSapling(object); };
        if (!std::ranges::all_of(in.numbers.grove.species, sapling)) {
            failures.emplace_back("grove: a species that is no sapling");
            return;
        }
        const Noises noise(in);
        const Homes homes = homesOf(in, map);
        const std::vector<sim::TilePos>& entrances = homes.entrances;

        for (std::size_t player = 0; player < in.starts.size(); ++player) {
            Ground ground(in, map, display.world(), homes, player);
            bool laid = false;
            for (Frame frame : centresOf(in, calm, ground, entrances[player], player)) {
                std::vector<sim::TilePos> wood = layWood(in, noise, ground, frame);
                std::int32_t count = static_cast<std::int32_t>(wood.size());
                for (std::int32_t laying = 1;
                     laying < kMaxLayings && count > 0 && (count < fewest || count > most); ++laying) {
                    frame.scale *= std::sqrt(static_cast<double>(wanted) / count);
                    wood = layWood(in, noise, ground, frame);
                    count = static_cast<std::int32_t>(wood.size());
                }
                const auto near = [&](sim::TilePos pos) {
                    return squareDistance(pos, entrances[player]) <= kMaxNearestTree * kMaxNearestTree;
                };
                if (count >= fewest && count <= most && std::ranges::any_of(wood, near)) {
                    layFloor(noise, frame, wood, display.world(), map);
                    plant(in, wood, player, map);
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
