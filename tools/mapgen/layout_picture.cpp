#include "layout_picture.hpp"

#include "image.hpp"

#include <kr/content/kr_map.hpp>
#include <kr/content/map_preview.hpp>
#include <kr/content/mine_sites.hpp>
#include <kr/data/pack_file.hpp>
#include <kr/mapgen/compose.hpp>
#include <kr/sim/build_query.hpp>
#include <kr/sim/passability.hpp>

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <limits>
#include <optional>
#include <queue>

namespace tool {

    namespace {

        namespace compose = kr::mapgen::compose;
        using kr::mapgen::kSub;
        using kr::mapgen::Point;

        // The mean colour of every tile, black for a missing one.
        std::vector<kr::data::Rgb8> tileColors(const std::vector<kr::data::RxxSprite>& tileset) {
            std::vector<kr::data::Rgb8> colors(tileset.size());
            for (const kr::data::RxxSprite& sprite : tileset) {
                const std::size_t pixels = static_cast<std::size_t>(sprite.width) * sprite.height;
                if (!sprite.present || sprite.index < 1 || pixels == 0 ||
                    static_cast<std::size_t>(sprite.index) > colors.size()) {
                    continue;
                }
                std::array<std::uint64_t, 4> sum{};
                for (std::size_t i = 0; i < pixels * 4; ++i) {
                    sum[i % 4] += sprite.rgba[i];
                }
                const auto mean = [&](std::size_t c) { return static_cast<std::uint8_t>(sum[c] / pixels); };
                colors[static_cast<std::size_t>(sprite.index - 1)] = {mean(0), mean(1), mean(2)};
            }
            return colors;
        }

        // The towns that cannot be walked to from the first, on the finished terrain.
        int cutOff(const kr::sim::Terrain& terrain, const std::vector<Point>& homes,
                   const kr::mapgen::GeneratorRules& rules) {
            kr::sim::PassabilityCache cache;
            const kr::sim::PassabilityRules passability(rules.sim.terrainKinds, rules.sim.mapElements,
                                                        rules.sim.deposits);
            cache.rebuild(terrain, passability);
            const int width = terrain.width();
            std::vector<char> seen(static_cast<std::size_t>(width * terrain.height()), 0);
            const auto tile = [&](Point p) { return p.y / kSub * width + p.x / kSub; };
            std::vector<int> open{tile(homes.front())};
            while (!open.empty()) {
                const int from = open.back();
                open.pop_back();
                for (const auto& [dx, dy] : {std::pair{0, 0}, std::pair{1, 0}, std::pair{-1, 0},
                                             std::pair{0, 1}, std::pair{0, -1}}) {
                    const int x = from % width + dx;
                    const int y = from / width + dy;
                    if (terrain.containsTile(x, y) && seen[static_cast<std::size_t>(y * width + x)] == 0 &&
                        cache.passable(x, y, kr::sim::Passability::Walk)) {
                        seen[static_cast<std::size_t>(y * width + x)] = 1;
                        open.push_back(y * width + x);
                    }
                }
            }
            return static_cast<int>(std::ranges::count_if(
                homes, [&](Point home) { return seen[static_cast<std::size_t>(tile(home))] == 0; }));
        }

        // What the land of a map is for: ground a town grows into, ground on the way between two towns, or
        // neither.
        struct LandUse {
            int smallestRoom = 0; // open tiles nearest to a town and within its growth, of the poorest town
            int largestRoom = 0;
            int deadPerMille = 0;   // of the open land
            int mountains = 0;      // bodies of rock over 150 vertices
            int smallMountains = 0; // the others
        };

        LandUse landUse(const compose::Layout& layout, const compose::Covers& covers) {
            constexpr int kGrowth = 380;  // tenths of a tile walked from a town
            constexpr int kBesideWay = 8; // tiles
            const int side = covers.side;
            const auto vertices = covers.values.size();
            const auto at = [](int i) { return static_cast<std::size_t>(i); };
            const auto vertex = [&](Point p) { return p.y / kSub * side + p.x / kSub; };
            const auto inMap = [&](int x, int y) {
                return x >= 0 && y >= 0 && x <= layout.settings.width && y <= layout.settings.height;
            };
            std::vector<char> passed(vertices, 0);
            std::vector<int> nearest(vertices, kGrowth + 1);
            std::vector<int> owner(vertices, -1);
            for (std::size_t p = 0; p < layout.homes.size(); ++p) {
                std::vector<int> cost(vertices, std::numeric_limits<int>::max());
                std::vector<int> parent(vertices, -1);
                std::priority_queue<std::pair<int, int>, std::vector<std::pair<int, int>>, std::greater<>>
                    open;
                cost[at(vertex(layout.homes[p]))] = 0;
                open.emplace(0, vertex(layout.homes[p]));
                while (!open.empty()) {
                    const auto [reached, from] = open.top();
                    open.pop();
                    for (int step = 0; step < 9 && reached == cost[at(from)]; ++step) {
                        const int dx = step % 3 - 1;
                        const int dy = step / 3 - 1;
                        const int to = from + dy * side + dx;
                        if (!inMap(from % side + dx, from / side + dy) ||
                            compose::isClosed(covers.values[at(to)])) {
                            continue;
                        }
                        const int sum = reached + (dx == 0 || dy == 0 ? 10 : 14);
                        if (sum < cost[at(to)]) {
                            cost[at(to)] = sum;
                            parent[at(to)] = from;
                            open.emplace(sum, to);
                        }
                    }
                }
                for (std::size_t i = 0; i < vertices; ++i) {
                    if (cost[i] < nearest[i]) {
                        nearest[i] = cost[i];
                        owner[i] = static_cast<int>(p);
                    }
                }
                for (std::size_t q = 0; q < p; ++q) {
                    for (int node = vertex(layout.homes[q]); node >= 0; node = parent[at(node)]) {
                        for (int dy = -kBesideWay; dy <= kBesideWay; ++dy) {
                            for (int dx = -kBesideWay; dx <= kBesideWay; ++dx) {
                                if (inMap(node % side + dx, node / side + dy) &&
                                    dx * dx + dy * dy <= kBesideWay * kBesideWay) {
                                    passed[at(node + dy * side + dx)] = 1;
                                }
                            }
                        }
                    }
                }
            }
            LandUse use;
            std::vector<int> room(layout.homes.size(), 0);
            int wide = 0;
            int dead = 0;
            std::vector<char> seen(vertices, 0);
            for (int i = 0; i < static_cast<int>(vertices); ++i) {
                const compose::Cover here = covers.values[at(i)];
                if (!inMap(i % side, i / side)) {
                    continue;
                }
                if (!compose::isClosed(here) && here != compose::Cover::Wood) {
                    ++wide;
                    if (owner[at(i)] >= 0) {
                        ++room[at(owner[at(i)])];
                    } else {
                        dead += passed[at(i)] == 0 ? 1 : 0;
                    }
                }
                if (!compose::isRock(here) || seen[at(i)] != 0) {
                    continue;
                }
                std::vector<int> body{i};
                seen[at(i)] = 1;
                for (std::size_t next = 0; next < body.size(); ++next) {
                    for (const auto& [dx, dy] :
                         {std::pair{1, 0}, std::pair{-1, 0}, std::pair{0, 1}, std::pair{0, -1}}) {
                        const int to = body[next] + dy * side + dx;
                        if (inMap(body[next] % side + dx, body[next] / side + dy) && seen[at(to)] == 0 &&
                            compose::isRock(covers.values[at(to)])) {
                            seen[at(to)] = 1;
                            body.push_back(to);
                        }
                    }
                }
                ++(body.size() > 150 ? use.mountains : use.smallMountains);
            }
            use.smallestRoom = *std::ranges::min_element(room);
            use.largestRoom = *std::ranges::max_element(room);
            use.deadPerMille = dead * 1000 / std::max(wide, 1);
            return use;
        }

        // The fewest separate mines, three tiles wide for iron and two for gold, that fit on the finished
        // terrain within 45 tiles of one town.
        std::array<int, 2> fewestMines(const kr::sim::Terrain& terrain, const std::vector<Point>& homes,
                                       const kr::mapgen::GeneratorRules& rules) {
            std::array<int, 2> fewest{99, 99};
            for (const Point& home : homes) {
                for (const std::size_t metal : {std::size_t{0}, std::size_t{1}}) {
                    const int wanted = metal == 0 ? 3 : 2;
                    const auto ore = metal == 0 ? kr::sim::kMineSiteIron : kr::sim::kMineSiteGold;
                    int count = 0;
                    for (int y = std::max(home.y / kSub - 45, 1);
                         y <= std::min(home.y / kSub + 45, terrain.height() - 2); ++y) {
                        int run = 0;
                        for (int x = std::max(home.x / kSub - 45, 1);
                             x <= std::min(home.x / kSub + 45, terrain.width() - 2); ++x) {
                            const auto ground =
                                kr::sim::tileSurroundings(terrain, x, y, kr::sim::HeightScale::Terrain);
                            const bool legal =
                                (kr::content::mineSiteOfTile(terrain, x, y, rules.sim.terrainKinds,
                                                             rules.import.tileDefinitions) &
                                 ore) != 0 &&
                                kr::sim::slopeBelow(ground.cornerHeights, ground.heightScale, 25);
                            run = legal ? run + 1 : 0;
                            if (run == wanted) {
                                ++count;
                                run = 0;
                            }
                        }
                    }
                    fewest[metal] = std::min(fewest[metal], count);
                }
            }
            return fewest;
        }

        class Studio {
        public:
            Studio(std::filesystem::path maps, const kr::mapgen::GeneratorRules& rules,
                   const std::vector<kr::data::RxxSprite>& tileset)
                : m_maps(std::move(maps)), m_rules(rules),
                  m_preview(kr::content::makeMapPreviewRules(rules.sim, rules.import, tileColors(tileset))) {}

            // The game's minimap of the map's north west `width` by `height` tiles, `scale` pixels per
            // tile, with a numbered disc in its side's colour on every start.
            Image minimap(const kr::content::MapDocument& map, const std::string& name, int width, int height,
                          int scale, const std::vector<Point>& homes, int teams) {
                const kr::content::KrMapRules mapRules{.tiles = m_rules.import.tileDefinitions,
                                                       .houses = m_rules.sim.houseTypes,
                                                       .units = m_rules.sim.unitDefinitions.types,
                                                       .wares = m_rules.sim.wares,
                                                       .fieldStages = m_rules.sim.fieldStages,
                                                       .playerColors = m_rules.import.playerColors};
                for (const kr::content::MapIssue& issue :
                     kr::content::writeKrMap(m_maps / name, name, map, mapRules)) {
                    std::fprintf(stderr, "%s: %s: %s\n", name.c_str(), issue.where.c_str(),
                                 issue.message.c_str());
                }
                Image image(width * scale, height * scale);
                const auto source = kr::content::readMapPreview(m_maps / name / (name + ".krmap"), m_preview);
                if (!source) {
                    m_failed = true;
                    return image;
                }
                const kr::content::MapPreviewImage preview =
                    kr::content::renderMapPreview(*source, m_preview, std::nullopt, {}, true).image;
                for (int y = 0; y < height; ++y) {
                    for (int x = 0; x < width; ++x) {
                        const auto i = static_cast<std::size_t>((y * preview.width + x) * 4);
                        image.fill(x * scale, y * scale, scale, scale,
                                   {preview.rgba[i], preview.rgba[i + 1], preview.rgba[i + 2]});
                    }
                }
                const int players = static_cast<int>(homes.size());
                for (int p = 0; p < players; ++p) {
                    const Point home = homes[static_cast<std::size_t>(p)];
                    const int x = home.x * scale / kSub;
                    const int y = home.y * scale / kSub;
                    const int side = teams == 0 ? p : p * teams / players;
                    const std::string number = std::to_string(p + 1);
                    const int half = static_cast<int>(number.size()) * 4;
                    image.disc(x, y, 13, {0, 0, 0});
                    image.disc(x, y, 12, kPlayers[static_cast<std::size_t>(side) % kPlayers.size()]);
                    image.fill(x - half, y - 7, 2 * half, 14, {0, 0, 0});
                    image.text(x - half + 1, y - 5, number, 2);
                }
                return image;
            }

            Image composed(const compose::Settings& settings, int scale) {
                const auto started = std::chrono::steady_clock::now();
                const compose::Layout layout = compose::composeLayout(settings, {});
                const compose::Covers covers = compose::paintCovers(layout);
                const auto took = std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now() - started);
                const kr::content::MapDocument map = compose::buildMap(layout, covers, m_rules);
                std::array<int, 11> count{};
                for (int y = 0; y < settings.height; ++y) {
                    for (int x = 0; x < settings.width; ++x) {
                        ++count[static_cast<std::size_t>(covers.at(x, y))];
                    }
                }
                const LandUse use = landUse(layout, covers);
                const std::array<int, 2> mines = fewestMines(map.map.terrain, layout.homes, m_rules);
                const int tiles = settings.width * settings.height;
                constexpr std::array<const char*, 4> kTasks{"parts", "flanks", "leads", "none"};
                std::printf(
                    "seed %llu p%d t%d %dx%d %s %s: per mille rock %d water %d earth %d wood %d, coal %d "
                    "stone %d a player, cuts %d, cut off %d, mountains %d and %d small, room %d to %d, dead "
                    "%d, mines iron %d gold %d, %d ms",
                    static_cast<unsigned long long>(settings.seed), settings.players, settings.teams,
                    settings.width, settings.height, kTasks[static_cast<std::size_t>(layout.intent.task)],
                    layout.intent.material == kr::mapgen::Material::Water ? "water" : "rock",
                    (count[5] + count[6] + count[7] + count[8]) * 1000 / tiles,
                    (count[3] + count[4]) * 1000 / tiles, count[1] * 1000 / tiles, count[2] * 1000 / tiles,
                    count[9] / settings.players, count[10] / settings.players,
                    static_cast<int>(layout.cuts.size()), cutOff(map.map.terrain, layout.homes, m_rules),
                    use.mountains, use.smallMountains, use.smallestRoom, use.largestRoom, use.deadPerMille,
                    mines[0], mines[1], static_cast<int>(took.count()));
                for (const std::string& failure : layout.failures) {
                    std::printf("; %s", failure.c_str());
                }
                std::printf("\n");
                const std::string name =
                    "new-" + std::to_string(settings.seed) + "-p" + std::to_string(settings.players) + "-" +
                    std::to_string(settings.width) + "x" + std::to_string(settings.height);
                return minimap(map, name, settings.width, settings.height, scale, layout.homes,
                               settings.teams);
            }

            [[nodiscard]] bool failed() const { return m_failed; }

        private:
            std::filesystem::path m_maps;
            const kr::mapgen::GeneratorRules& m_rules;
            kr::content::MapPreviewRules m_preview;
            bool m_failed = false;
        };

        void paste(Image& sheet, const Image& source, int left, int top) {
            for (int y = 0; y < source.height; ++y) {
                for (int x = 0; x < source.width; ++x) {
                    const auto i = static_cast<std::size_t>((y * source.width + x) * 3);
                    sheet.set(left + x, top + y,
                              {source.pixels[i], source.pixels[i + 1], source.pixels[i + 2]});
                }
            }
        }

    }

    bool writeLayoutSheets(const std::filesystem::path& out, const std::filesystem::path& dataDir,
                           const kr::mapgen::GeneratorRules& rules) {
        const auto tileset = kr::data::readSpritePack(dataDir / "packs" / "sprites" / "tileset.krpk");
        if (!tileset.ok()) {
            std::fprintf(stderr, "%s\n", tileset.message.c_str());
            return false;
        }
        std::filesystem::create_directories(out / "maps");
        Studio studio(out / "maps", rules, tileset.value);
        constexpr int kGap = 10;
        constexpr int kLabel = 18;
        constexpr int kEdge = 192;
        constexpr int kCell = kEdge * 2;

        Image four(4 * (kCell + kGap), 3 * (kCell + kLabel + kGap));
        for (int i = 0; i < 12; ++i) {
            const auto seed = static_cast<std::uint64_t>(i + 1);
            const Image map =
                studio.composed({.seed = seed, .width = kEdge, .height = kEdge, .players = 4, .teams = 2}, 2);
            const int left = i % 4 * (kCell + kGap);
            const int top = i / 4 * (kCell + kLabel + kGap);
            four.text(left + 2, top + 4, "seed " + std::to_string(seed), 2);
            paste(four, map, left, top + kLabel);
        }

        // Width, height, players, teams; two seeds each, two cases to a row.
        constexpr std::array<std::array<int, 4>, 6> kCases{{{128, 128, 2, 0},
                                                            {192, 112, 2, 0},
                                                            {144, 144, 3, 0},
                                                            {160, 160, 5, 0},
                                                            {160, 256, 8, 2},
                                                            {256, 256, 12, 0}}};
        constexpr int kWide = 512;
        Image sizes(4 * (kWide + kGap), 3 * (kWide + kLabel + kGap));
        for (int i = 0; i < 12; ++i) {
            const auto& [width, height, players, teams] = kCases[static_cast<std::size_t>(i / 2)];
            const compose::Settings settings{.seed = static_cast<std::uint64_t>(i % 2 + 1),
                                             .width = width,
                                             .height = height,
                                             .players = players,
                                             .teams = teams};
            const int left = i % 4 * (kWide + kGap);
            const int top = i / 4 * (kWide + kLabel + kGap);
            sizes.text(left + 2, top + 4,
                       "seed " + std::to_string(settings.seed) + "  " + std::to_string(players) +
                           " players  " + std::to_string(width) + "x" + std::to_string(height),
                       2);
            paste(sizes, studio.composed(settings, std::max(width, height) <= 160 ? 3 : 2), left,
                  top + kLabel);
        }
        const bool saved =
            four.save(out / "layout-minimaps-4p.png") && sizes.save(out / "layout-minimaps-sizes.png");
        return saved && !studio.failed();
    }

}
