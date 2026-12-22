// Measures the hand-made maps of a KaM Remake installation (read only).
// Usage: map_stats [--data <dir>] [--json <output.json>] [<kamDir>]
// <kamDir> defaults to KR_KAM_REMAKE_DIR, --data to the data directory of the built game. The summary goes to
// stdout; maps that do not load are reported on stderr and skipped.

#include <kr/content/map_catalog.hpp>
#include <kr/content/original_map.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/map_stats/measure.hpp>

#include <algorithm>
#include <array>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace {

    namespace fs = std::filesystem;
    using kr::map_stats::Histogram;
    using kr::map_stats::kKinds;
    using kr::map_stats::kRadii;
    using kr::map_stats::kResources;
    using kr::map_stats::kStep;
    using kr::map_stats::kUnreachable;
    using kr::map_stats::MapStats;

    constexpr std::array<const char*, kResources> kResourceNames{"stone", "coal", "iron", "gold"};
    constexpr std::array<const char*, 4> kGroupNames{"mp_build", "mp_fight", "single", "campaign"};

    std::string format(const char* pattern, ...) {
        std::va_list args;
        va_start(args, pattern);
        char buffer[256];
        std::vsnprintf(buffer, sizeof buffer, pattern, args);
        va_end(args);
        return buffer;
    }

    std::string quoted(const std::string& text) {
        std::string out = "\"";
        for (const char c : text) {
            if (c == '"' || c == '\\') {
                out += '\\';
                out += c;
            } else if (static_cast<unsigned char>(c) < 0x20) {
                out += format("\\u%04x", c);
            } else {
                out += c;
            }
        }
        return out + "\"";
    }

    std::string object(const std::vector<std::pair<std::string, std::string>>& fields) {
        std::string out = "{";
        for (const auto& [name, value] : fields) {
            out += (out.size() > 1 ? "," : "") + quoted(name) + ":" + value;
        }
        return out + "}";
    }

    template <class Range, class Text> std::string list(const Range& values, Text&& text) {
        std::string out = "[";
        for (const auto& value : values) {
            out += (out.size() > 1 ? "," : "") + text(value);
        }
        return out + "]";
    }

    std::string number(double value) {
        return format("%.6g", value);
    }

    // Nearest-rank quantile; 0 for no values.
    double quantile(std::vector<double> values, double q) {
        if (values.empty()) {
            return 0.0;
        }
        std::sort(values.begin(), values.end());
        return values[static_cast<std::size_t>(q * static_cast<double>(values.size() - 1) + 0.5)];
    }

    double quantile(const Histogram& histogram, double q) {
        std::uint64_t total = 0;
        for (const std::uint64_t count : histogram) {
            total += count;
        }
        std::uint64_t seen = 0;
        for (std::size_t value = 0; value < histogram.size(); ++value) {
            seen += histogram[value];
            if (total != 0 && static_cast<double>(seen) >= q * static_cast<double>(total)) {
                return static_cast<double>(value);
            }
        }
        return 0.0;
    }

    double share(std::uint64_t part, std::uint64_t total) {
        return total == 0 ? 0.0 : 100.0 * static_cast<double>(part) / static_cast<double>(total);
    }

    std::string summary(const std::vector<double>& values) {
        return object({{"n", number(static_cast<double>(values.size()))},
                       {"p10", number(quantile(values, 0.1))},
                       {"median", number(quantile(values, 0.5))},
                       {"p90", number(quantile(values, 0.9))}});
    }

    std::string summary(const Histogram& histogram) {
        std::size_t last = 0;
        for (std::size_t value = 0; value < histogram.size(); ++value) {
            last = histogram[value] != 0 ? value : last;
        }
        const std::vector<std::uint64_t> counts(histogram.begin(), histogram.begin() + last + 1);
        return object(
            {{"median", number(quantile(histogram, 0.5))},
             {"p90", number(quantile(histogram, 0.9))},
             {"p99", number(quantile(histogram, 0.99))},
             {"max", number(static_cast<double>(last))},
             {"counts", list(counts, [](std::uint64_t c) { return number(static_cast<double>(c)); })}});
    }

    void add(Histogram& sum, const Histogram& part) {
        for (std::size_t i = 0; i < sum.size(); ++i) {
            sum[i] += part[i];
        }
    }

    // Pooled over the maps of one group. Distances are in tiles.
    struct Group {
        int maps = 0;
        std::vector<double> edges, players, buildableShare, walkableShare, treeShare;
        std::uint64_t vertices = 0, tiles = 0, walkable = 0, buildable = 0, water = 0, trees = 0;
        std::array<std::uint64_t, kKinds> kindVertices{};
        kr::map_stats::Adjacency adjacency{};
        Histogram slopes{}, shoreLand{}, shoreWater{}, shoreDiffs{};
        std::array<Histogram, kKinds> kindSlopes{};
        std::vector<double> forestPatches;
        std::array<std::vector<double>, kResources> depositPatches, patchesPerPlayer, tilesPerPlayer;
        // Per start, then the spread (max - min) / median in percent between the starts of one map.
        std::array<std::vector<double>, kRadii.size()> within, withinSpread;
        std::array<std::vector<double>, kResources> toDeposit, toDepositSpread;
        std::array<int, kResources> noDeposit{};
        std::vector<double> toWater, toWaterSpread, toNearestStart, toNearestStartSpread;
        int startsCutOff = 0; // starts that reach no other start on foot
    };

    void addSpread(std::vector<double>& spreads, const std::vector<double>& values) {
        const double median = quantile(values, 0.5);
        if (values.size() < 2 || median <= 0.0) {
            return;
        }
        const auto [low, high] = std::minmax_element(values.begin(), values.end());
        spreads.push_back(100.0 * (*high - *low) / median);
    }

    void addMap(Group& group, const MapStats& stats, int players) {
        const std::uint64_t tiles =
            static_cast<std::uint64_t>(stats.width) * static_cast<std::uint64_t>(stats.height);
        ++group.maps;
        group.edges.push_back((stats.width + stats.height) / 2.0);
        group.players.push_back(players);
        group.buildableShare.push_back(share(stats.buildableTiles, tiles));
        group.walkableShare.push_back(share(stats.walkableTiles, tiles));
        group.treeShare.push_back(share(stats.treeTiles, tiles));
        group.tiles += tiles;
        group.walkable += stats.walkableTiles;
        group.buildable += stats.buildableTiles;
        group.water += stats.waterTiles;
        group.trees += stats.treeTiles;
        for (std::size_t a = 0; a < kKinds; ++a) {
            group.vertices += stats.kindVertices[a];
            group.kindVertices[a] += stats.kindVertices[a];
            add(group.kindSlopes[a], stats.kindSlopes[a]);
            for (std::size_t b = 0; b < kKinds; ++b) {
                group.adjacency[a][b] += stats.adjacency[a][b];
            }
        }
        add(group.slopes, stats.slopes);
        add(group.shoreLand, stats.shoreLandHeights);
        add(group.shoreWater, stats.shoreWaterHeights);
        add(group.shoreDiffs, stats.shoreDiffs);
        group.forestPatches.insert(group.forestPatches.end(), stats.forestPatches.begin(),
                                   stats.forestPatches.end());
        for (std::size_t r = 0; r < kResources; ++r) {
            double total = 0.0;
            for (const std::uint32_t size : stats.depositPatches[r]) {
                group.depositPatches[r].push_back(size);
                total += size;
            }
            if (players > 0) {
                group.patchesPerPlayer[r].push_back(static_cast<double>(stats.depositPatches[r].size()) /
                                                    players);
                group.tilesPerPlayer[r].push_back(total / players);
            }
        }

        const auto perStart = [&](std::vector<double>& pooled, std::vector<double>& spread, auto&& value) {
            std::vector<double> values;
            for (std::size_t i = 0; i < stats.starts.size(); ++i) {
                if (const std::optional<double> v = value(i)) {
                    values.push_back(*v);
                }
            }
            pooled.insert(pooled.end(), values.begin(), values.end());
            addSpread(spread, values);
        };
        const auto tilesOf = [](std::int32_t distance) -> std::optional<double> {
            if (distance == kUnreachable) {
                return std::nullopt;
            }
            return static_cast<double>(distance) / kStep;
        };
        for (std::size_t radius = 0; radius < kRadii.size(); ++radius) {
            perStart(group.within[radius], group.withinSpread[radius], [&](std::size_t i) {
                return std::optional<double>(stats.starts[i].buildableWithin[radius]);
            });
        }
        for (std::size_t r = 0; r < kResources; ++r) {
            perStart(group.toDeposit[r], group.toDepositSpread[r],
                     [&](std::size_t i) { return tilesOf(stats.starts[i].toDeposit[r]); });
            for (const auto& start : stats.starts) {
                group.noDeposit[r] += start.toDeposit[r] == kUnreachable ? 1 : 0;
            }
        }
        perStart(group.toWater, group.toWaterSpread,
                 [&](std::size_t i) { return tilesOf(stats.starts[i].toWater); });
        if (stats.starts.size() > 1) {
            perStart(group.toNearestStart, group.toNearestStartSpread, [&](std::size_t i) {
                std::int32_t best = kUnreachable;
                for (std::size_t j = 0; j < stats.starts.size(); ++j) {
                    const std::int32_t d = stats.starts[i].toStarts[j];
                    if (j != i && d != kUnreachable && (best == kUnreachable || d < best)) {
                        best = d;
                    }
                }
                group.startsCutOff += best == kUnreachable ? 1 : 0;
                return tilesOf(best);
            });
        }
    }

    std::string groupJson(const Group& group, const std::vector<std::string>& kindNames) {
        std::vector<std::pair<std::string, std::string>> kinds, slopes, deposits, starts;
        for (std::size_t a = 0; a < kKinds; ++a) {
            if (group.kindVertices[a] == 0) {
                continue;
            }
            kinds.emplace_back(kindNames[a], number(share(group.kindVertices[a], group.vertices)));
            slopes.emplace_back(kindNames[a], summary(group.kindSlopes[a]));
        }
        const std::string adjacency = list(group.adjacency, [](const auto& row) {
            return list(row, [](std::uint64_t c) { return number(static_cast<double>(c)); });
        });
        for (std::size_t r = 0; r < kResources; ++r) {
            deposits.emplace_back(kResourceNames[r],
                                  object({{"patchSize", summary(group.depositPatches[r])},
                                          {"patchesPerPlayer", summary(group.patchesPerPlayer[r])},
                                          {"tilesPerPlayer", summary(group.tilesPerPlayer[r])},
                                          {"walkFromStart", summary(group.toDeposit[r])},
                                          {"walkFromStartSpread", summary(group.toDepositSpread[r])},
                                          {"startsWithout", number(group.noDeposit[r])}}));
        }
        for (std::size_t radius = 0; radius < kRadii.size(); ++radius) {
            starts.emplace_back(format("buildableWithin%d", kRadii[radius]), summary(group.within[radius]));
            starts.emplace_back(format("buildableWithin%dSpread", kRadii[radius]),
                                summary(group.withinSpread[radius]));
        }
        starts.emplace_back("toWater", summary(group.toWater));
        starts.emplace_back("toWaterSpread", summary(group.toWaterSpread));
        starts.emplace_back("toNearestStart", summary(group.toNearestStart));
        starts.emplace_back("toNearestStartSpread", summary(group.toNearestStartSpread));
        starts.emplace_back("cutOff", number(group.startsCutOff));
        return object({{"maps", number(group.maps)},
                       {"edgeTiles", summary(group.edges)},
                       {"players", summary(group.players)},
                       {"walkablePercent", number(share(group.walkable, group.tiles))},
                       {"buildablePercent", number(share(group.buildable, group.tiles))},
                       {"waterPercent", number(share(group.water, group.tiles))},
                       {"treePercent", number(share(group.trees, group.tiles))},
                       {"walkablePercentPerMap", summary(group.walkableShare)},
                       {"buildablePercentPerMap", summary(group.buildableShare)},
                       {"treePercentPerMap", summary(group.treeShare)},
                       {"kindPercent", object(kinds)},
                       {"adjacency", adjacency},
                       {"slopes", summary(group.slopes)},
                       {"slopesByKind", object(slopes)},
                       {"shoreLandHeights", summary(group.shoreLand)},
                       {"shoreWaterHeights", summary(group.shoreWater)},
                       {"shoreDiffs", summary(group.shoreDiffs)},
                       {"forestPatchSize", summary(group.forestPatches)},
                       {"deposits", object(deposits)},
                       {"starts", object(starts)}});
    }

    std::string mapJson(const std::string& name, const std::string& group, const MapStats& stats,
                        const std::vector<std::string>& kindNames) {
        const std::uint64_t tiles =
            static_cast<std::uint64_t>(stats.width) * static_cast<std::uint64_t>(stats.height);
        std::uint64_t vertices = 0;
        for (const std::uint64_t count : stats.kindVertices) {
            vertices += count;
        }
        std::vector<std::pair<std::string, std::string>> kinds, deposits;
        for (std::size_t a = 0; a < kKinds; ++a) {
            if (stats.kindVertices[a] != 0) {
                kinds.emplace_back(kindNames[a], number(share(stats.kindVertices[a], vertices)));
            }
        }
        const auto sizes = [](const std::vector<std::uint32_t>& patches) {
            return list(patches, [](std::uint32_t size) { return number(size); });
        };
        for (std::size_t r = 0; r < kResources; ++r) {
            deposits.emplace_back(kResourceNames[r], sizes(stats.depositPatches[r]));
        }
        const auto distance = [](std::int32_t d) {
            return d == kUnreachable ? std::string("null") : number(static_cast<double>(d) / kStep);
        };
        const std::string starts = list(stats.starts, [&](const kr::map_stats::StartStats& start) {
            std::vector<std::pair<std::string, std::string>> fields{
                {"x", number(start.tile.x)},
                {"y", number(start.tile.y)},
                {"buildableWithin", list(start.buildableWithin, [](std::uint32_t c) { return number(c); })}};
            for (std::size_t r = 0; r < kResources; ++r) {
                fields.emplace_back(kResourceNames[r], distance(start.toDeposit[r]));
            }
            fields.emplace_back("water", distance(start.toWater));
            fields.emplace_back("starts", list(start.toStarts, distance));
            return object(fields);
        });
        return object({{"name", quoted(name)},
                       {"group", quoted(group)},
                       {"width", number(stats.width)},
                       {"height", number(stats.height)},
                       {"walkablePercent", number(share(stats.walkableTiles, tiles))},
                       {"buildablePercent", number(share(stats.buildableTiles, tiles))},
                       {"waterPercent", number(share(stats.waterTiles, tiles))},
                       {"treePercent", number(share(stats.treeTiles, tiles))},
                       {"kindPercent", object(kinds)},
                       {"forestPatches", sizes(stats.forestPatches)},
                       {"depositPatches", object(deposits)},
                       {"starts", starts}});
    }

    void printGroup(const char* name, const Group& group, const std::vector<std::string>& kindNames) {
        const auto row = [](const char* label, const std::vector<double>& values) {
            std::printf("  %-34s %9.1f %9.1f %9.1f   (n=%zu)\n", label, quantile(values, 0.1),
                        quantile(values, 0.5), quantile(values, 0.9), values.size());
        };
        std::printf("\n== %s: %d maps\n", name, group.maps);
        if (group.maps == 0) {
            return;
        }
        std::printf("  walkable %.1f%%, buildable %.1f%%, water %.1f%%, trees %.1f%% of tiles\n",
                    share(group.walkable, group.tiles), share(group.buildable, group.tiles),
                    share(group.water, group.tiles), share(group.trees, group.tiles));
        std::vector<std::pair<double, std::size_t>> kinds;
        for (std::size_t a = 0; a < kKinds; ++a) {
            kinds.emplace_back(share(group.kindVertices[a], group.vertices), a);
        }
        std::sort(kinds.rbegin(), kinds.rend());
        std::printf("  kinds:");
        for (std::size_t i = 0; i < 12; ++i) {
            std::printf(" %s %.1f", kindNames[kinds[i].second].c_str(), kinds[i].first);
        }
        std::vector<std::pair<std::uint64_t, std::string>> edges;
        std::uint64_t pairs = 0;
        for (std::size_t a = 0; a < kKinds; ++a) {
            for (std::size_t b = a; b < kKinds; ++b) {
                pairs += group.adjacency[a][b];
                if (a != b && group.adjacency[a][b] != 0) {
                    edges.emplace_back(group.adjacency[a][b], kindNames[a] + "-" + kindNames[b]);
                }
            }
        }
        std::sort(edges.rbegin(), edges.rend());
        std::uint64_t mixed = 0;
        for (const auto& [count, label] : edges) {
            mixed += count;
        }
        std::printf("\n  transitions: %zu kind pairs occur, %.1f%% of neighbour pairs mix kinds; top:",
                    edges.size(), share(mixed, pairs));
        for (std::size_t i = 0; i < std::min<std::size_t>(edges.size(), 10); ++i) {
            std::printf(" %s %.2f%%", edges[i].second.c_str(), share(edges[i].first, pairs));
        }
        const auto heights = [](const char* label, const Histogram& h) {
            std::printf("\n  %s: median %.0f, p90 %.0f, p99 %.0f", label, quantile(h, 0.5), quantile(h, 0.9),
                        quantile(h, 0.99));
        };
        heights("height difference", group.slopes);
        heights("shore land height", group.shoreLand);
        heights("shore water height", group.shoreWater);
        heights("shore difference", group.shoreDiffs);
        std::printf("\n  %-34s %9s %9s %9s\n", "", "p10", "median", "p90");
        row("edge, tiles", group.edges);
        row("players", group.players);
        row("buildable % per map", group.buildableShare);
        row("tree % per map", group.treeShare);
        row("forest patch, tiles", group.forestPatches);
        for (std::size_t r = 0; r < kResources; ++r) {
            const std::string n = kResourceNames[r];
            row((n + " patch, tiles").c_str(), group.depositPatches[r]);
            row((n + " patches per player").c_str(), group.patchesPerPlayer[r]);
            row((n + " tiles per player").c_str(), group.tilesPerPlayer[r]);
            row((n + " walk from start").c_str(), group.toDeposit[r]);
            row((n + " walk spread %").c_str(), group.toDepositSpread[r]);
        }
        for (std::size_t radius = 0; radius < kRadii.size(); ++radius) {
            row(format("buildable within %d", kRadii[radius]).c_str(), group.within[radius]);
            row(format("buildable within %d spread %%", kRadii[radius]).c_str(), group.withinSpread[radius]);
        }
        row("water walk from start", group.toWater);
        row("walk to nearest start", group.toNearestStart);
        row("walk to nearest start spread %", group.toNearestStartSpread);
        std::printf("  starts cut off from all others: %d; without stone/coal/iron/gold in reach: "
                    "%d/%d/%d/%d\n",
                    group.startsCutOff, group.noDeposit[0], group.noDeposit[1], group.noDeposit[2],
                    group.noDeposit[3]);
    }

    // Where each location starts: its storehouse, else where its camera opens, else its first house or unit.
    std::vector<kr::sim::TilePos> startsOf(const kr::content::OriginalMap& map, int locations,
                                           std::uint8_t storeType) {
        std::vector<kr::sim::TilePos> starts;
        for (int hand = 0; hand < locations && hand < static_cast<int>(kr::content::kMaxPlayers); ++hand) {
            std::optional<kr::sim::TilePos> store, house, unit;
            for (const auto& h : map.houses) {
                if (h.owner == hand) {
                    if (!store && h.type == storeType) {
                        store = kr::sim::TilePos{h.x, h.y};
                    }
                    if (!house) {
                        house = kr::sim::TilePos{h.x, h.y};
                    }
                }
            }
            for (const auto& u : map.units) {
                if (!unit && u.owner == hand) {
                    unit = u.tile;
                }
            }
            for (const auto& g : map.groups) {
                if (!unit && g.owner == hand && !g.members.empty()) {
                    unit = g.members.front().tile;
                }
            }
            const auto camera = map.centerScreens[static_cast<std::size_t>(hand)];
            for (const auto& choice : {store, camera, house, unit}) {
                if (choice) {
                    starts.push_back(*choice);
                    break;
                }
            }
        }
        return starts;
    }

    int run(int argc, char** argv) {
        fs::path dataDir = KR_GAME_DATA_DIR;
        fs::path jsonPath;
        fs::path kamDir;
        if (const char* env = std::getenv("KR_KAM_REMAKE_DIR")) {
            kamDir = env;
        }
        for (int i = 1; i < argc; ++i) {
            const std::string arg = argv[i];
            if (arg == "--data" && i + 1 < argc) {
                dataDir = argv[++i];
            } else if (arg == "--json" && i + 1 < argc) {
                jsonPath = argv[++i];
            } else if (!arg.starts_with("--")) {
                kamDir = arg;
            } else {
                std::fprintf(stderr, "usage: map_stats [--data <dir>] [--json <output.json>] [<kamDir>]\n");
                return 2;
            }
        }
        const auto sim = kr::content::loadSimData(dataDir, dataDir / "packs");
        if (!sim.ok()) {
            std::fprintf(stderr, "%s\n", sim.error.c_str());
            return 1;
        }
        const auto imported = kr::content::loadImportData(dataDir, dataDir / "packs", *sim.data);
        if (!imported.ok()) {
            std::fprintf(stderr, "%s\n", imported.error.c_str());
            return 1;
        }
        const auto rules = kr::content::makeMissionRules(*sim.data, *imported.data);
        const kr::sim::PassabilityRules passability(sim.data->terrainKinds, sim.data->mapElements,
                                                    sim.data->deposits);
        std::uint8_t storeType = 0;
        for (const auto& type : sim.data->houseTypes.types) {
            if (type.key == "store") {
                storeType = type.id;
            }
        }
        std::vector<std::string> kindNames(kKinds);
        for (std::size_t kind = 0; kind < kKinds; ++kind) {
            const auto& kinds = sim.data->terrainKinds.kinds;
            const std::string name = kind < kinds.size() ? kinds[kind].name : "";
            kindNames[kind] = name.starts_with("tk") ? name.substr(2) : name;
        }

        // Group index of kGroupNames for the map folders; multiplayer maps split by their fight flag.
        std::vector<std::pair<fs::path, std::size_t>> roots{{kamDir / "MapsMP", 0}, {kamDir / "Maps", 2}};
        std::error_code error;
        std::vector<fs::path> campaigns;
        for (const auto& entry : fs::directory_iterator(kamDir / "Campaigns", error)) {
            if (entry.is_directory()) {
                campaigns.push_back(entry.path());
            }
        }
        std::sort(campaigns.begin(), campaigns.end());
        for (const fs::path& campaign : campaigns) {
            roots.emplace_back(campaign, 3);
        }

        std::array<Group, kGroupNames.size()> groups;
        std::string maps;
        int skipped = 0;
        const std::vector<std::string> languages{"eng"};
        for (const auto& [root, rootGroup] : roots) {
            const auto catalog = kr::content::MapCatalog::scan(root, languages);
            std::map<std::string, const kr::content::MapEntry*> listed;
            for (const auto& entry : catalog.maps()) {
                listed[entry.name] = &entry;
            }
            std::vector<std::string> names;
            for (const auto& entry : fs::directory_iterator(root, error)) {
                const std::string name = entry.path().filename().string();
                if (fs::is_regular_file(entry.path() / (name + ".map"), error)) {
                    names.push_back(name);
                }
            }
            std::sort(names.begin(), names.end());
            for (const std::string& name : names) {
                const auto found = listed.find(name);
                if (found == listed.end()) {
                    std::fprintf(stderr, "skipped %s: no readable .dat or .map header\n", name.c_str());
                    ++skipped;
                    continue;
                }
                const kr::content::MapEntry& entry = *found->second;
                std::string note;
                const auto loaded =
                    kr::content::loadMapFile(entry.mapPath, imported.data->transitions, &rules, note);
                if (!loaded.ok() || !note.empty()) {
                    std::fprintf(stderr, "skipped %s: %s\n", name.c_str(),
                                 loaded.ok() ? note.c_str() : loaded.error.c_str());
                    ++skipped;
                    continue;
                }
                const std::size_t group = rootGroup == 0 && entry.fightMode ? 1 : rootGroup;
                const auto starts = startsOf(*loaded.map, entry.locCount, storeType);
                const MapStats stats = kr::map_stats::measureMap(
                    {loaded.map->terrain, passability, sim.data->terrainKinds, sim.data->treeRules, starts});
                addMap(groups[group], stats, entry.locCount);
                maps += (maps.empty() ? "" : ",\n") + mapJson(name, kGroupNames[group], stats, kindNames);
            }
        }

        std::printf("heights in KaM map editor units, distances in walked tiles; skipped maps: %d\n",
                    skipped);
        std::vector<std::pair<std::string, std::string>> aggregates;
        for (std::size_t g = 0; g < groups.size(); ++g) {
            printGroup(kGroupNames[g], groups[g], kindNames);
            aggregates.emplace_back(kGroupNames[g], groupJson(groups[g], kindNames));
        }
        if (!jsonPath.empty()) {
            std::ofstream out(jsonPath, std::ios::binary);
            out << "{\"skipped\":" << skipped << ",\"kinds\":" << list(kindNames, quoted)
                << ",\n\"groups\":" << object(aggregates) << ",\n\"maps\":[\n"
                << maps << "]}\n";
            if (!out) {
                std::fprintf(stderr, "cannot write %s\n", jsonPath.string().c_str());
                return 1;
            }
        }
        return 0;
    }

}

int main(int argc, char** argv) {
    return run(argc, argv);
}
