#include "game_packs.hpp"

#include <kr/content/kr_map.hpp>
#include <kr/content/match_assembly.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/core/logger.hpp>
#include <kr/data/house_footprint.hpp>
#include <kr/mapdoc/display_world.hpp>
#include <kr/mapdoc/editor_document.hpp>
#include <kr/mapdoc/map_file.hpp>
#include <kr/mapdoc/new_map.hpp>
#include <kr/mapgen/generate.hpp>
#include <kr/sim/build_query.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <string>
#include <utility>

using namespace kr;
using namespace kr::mapgen;

namespace {

    struct Data {
        content::SimData sim;
        content::ImportData import;
        GeneratorNumbers numbers;

        [[nodiscard]] GeneratorRules rules() const { return {sim, import, numbers}; }
    };

    const Data& gameData() {
        static const Data loaded = [] {
            const std::filesystem::path packs = content::testing::gamePackDir();
            auto sim = content::loadSimData(KR_GAME_DATA_DIR, packs);
            INFO(sim.error);
            REQUIRE(sim.ok());
            auto imported = content::loadImportData(KR_GAME_DATA_DIR, packs, *sim.data);
            INFO(imported.error);
            REQUIRE(imported.ok());
            auto numbers = loadGeneratorNumbers(KR_GAME_DATA_DIR);
            INFO(numbers.error);
            REQUIRE(numbers.ok());
            return Data{std::move(*sim.data), std::move(*imported.data), numbers.numbers};
        }();
        return loaded;
    }

    std::string bytes(const content::MapDocument& document) {
        const std::filesystem::path folder = std::filesystem::temp_directory_path() / "kr_mapgen_bytes";
        const content::KrMapRules rules{.tiles = gameData().import.tileDefinitions,
                                        .houses = gameData().sim.houseTypes,
                                        .units = gameData().sim.unitDefinitions.types,
                                        .wares = gameData().sim.wares,
                                        .fieldStages = gameData().sim.fieldStages,
                                        .playerColors = gameData().import.playerColors};
        REQUIRE(content::writeKrMap(folder, "bytes", document, rules).empty());
        std::string result;
        for (const char* name : {"bytes.krmap", "bytes.krlayers"}) {
            std::ifstream file(folder / name, std::ios::binary);
            REQUIRE(file);
            result.append(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
        }
        std::filesystem::remove_all(folder);
        return result;
    }

    // In straight lines between the start positions: every player's nearest enemy is at least 1.2 times as
    // far as their nearest ally, and two of the gaps between players next to each other are 60 tiles wide.
    void checkStarts(const content::MapDocument& document, std::int32_t teams) {
        const auto players = document.meta.locations.size();
        const auto square = [&](std::size_t a, std::size_t b) {
            const std::int64_t dx = document.map.centerScreens[a]->x - document.map.centerScreens[b]->x;
            const std::int64_t dy = document.map.centerScreens[a]->y - document.map.centerScreens[b]->y;
            return dx * dx + dy * dy;
        };
        std::vector<std::int64_t> gaps;
        for (std::size_t p = 0; p < players; ++p) {
            CAPTURE(p);
            gaps.push_back(square(p, (p + 1) % players));
            std::int64_t ally = std::numeric_limits<std::int64_t>::max();
            std::int64_t enemy = std::numeric_limits<std::int64_t>::max();
            const auto teamOf = [&](std::size_t q) {
                return teams == 0 || std::cmp_equal(teams, players)
                           ? 0
                           : static_cast<std::int32_t>(q * static_cast<std::size_t>(teams) / players) + 1;
            };
            const std::int32_t team = teamOf(p);
            for (std::size_t other = 0; other < players; ++other) {
                if (other != p) {
                    std::int64_t& nearest = team != 0 && team == teamOf(other) ? ally : enemy;
                    nearest = std::min(nearest, square(p, other));
                }
            }
            if (ally != std::numeric_limits<std::int64_t>::max()) {
                CHECK(25 * enemy >= 36 * ally);
            }
        }
        std::ranges::sort(gaps, std::greater{});
        CHECK(gaps[1] >= 60 * 60);
    }

}

TEST_CASE("Equal settings give identical maps", "[mapgen]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const GeneratorSettings settings{.seed = 11, .players = 4, .teams = 2};
    const GenerateResult first = generate(settings, gameData().rules());
    const GenerateResult second = generate(settings, gameData().rules());
    REQUIRE(first.map);
    REQUIRE(second.map);
    CHECK(bytes(*first.map) == bytes(*second.map));
}

TEST_CASE("Every setting of the panel gives an accepted map with the starts on it", "[mapgen]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const GeneratorNumbers& numbers = gameData().numbers;
    for (const std::int32_t players : {kMinPlayers, 8, kMaxPlayers}) {
        for (const std::int32_t teams : {0, 2, 3, 4}) {
            if (teams > players) {
                continue;
            }
            for (const std::int32_t size :
                 {smallestEdge(players, numbers), recommendedEdge(players, numbers)}) {
                CAPTURE(players, teams, size);
                const GenerateResult result =
                    generate({.players = players, .teams = teams, .size = size}, gameData().rules());
                REQUIRE(result.map);
                CHECK(result.accepted);
                REQUIRE(std::ssize(result.map->meta.locations) == players);
                for (std::int32_t p = 0; p < players; ++p) {
                    const auto& start = result.map->map.centerScreens[static_cast<std::size_t>(p)];
                    REQUIRE(start);
                    CHECK(result.map->map.terrain.containsTile(start->x, start->y));
                }
                checkStarts(*result.map, teams);
            }
        }
    }
}

TEST_CASE("On many seeds the starts keep allies close and leave two wide gaps", "[mapgen][slow]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const GeneratorNumbers& numbers = gameData().numbers;
    for (const std::int32_t players : {2, 3, 5, 8, 12}) {
        for (const std::int32_t teams : {0, 2, 3, 4}) {
            if (teams > players) {
                continue;
            }
            for (const std::int32_t size :
                 {smallestEdge(players, numbers), recommendedEdge(players, numbers)}) {
                for (std::uint64_t seed = 1; seed <= 8; ++seed) {
                    CAPTURE(players, teams, size, seed);
                    const GenerateResult result = generate(
                        {.seed = seed, .players = players, .teams = teams, .size = size}, gameData().rules());
                    REQUIRE(result.map);
                    CHECK(result.accepted);
                    checkStarts(*result.map, teams);
                }
            }
        }
    }
}

TEST_CASE("Every player starts with a storehouse, the road across its front and the crew by it", "[mapgen]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const StartPlaceNumbers& wanted = gameData().numbers.startPlace;
    const auto& houseTypes = gameData().sim.houseTypes.types;
    const auto& unitTypes = gameData().sim.unitDefinitions.types;
    for (const std::int32_t players : {kMinPlayers, 8, kMaxPlayers}) {
        CAPTURE(players);
        const GenerateResult result = generate({.seed = 5, .players = players}, gameData().rules());
        REQUIRE(result.map);
        CHECK(result.accepted); // the map check refuses a house or unit on ground it cannot be on
        const content::OriginalMap& map = result.map->map;
        std::vector<sim::TilePos> taken;
        for (std::int32_t p = 0; p < players; ++p) {
            CAPTURE(p);
            const auto own = [p](const auto& thing) { return thing.owner == p; };
            REQUIRE(std::ranges::count_if(map.houses, own) == 1);
            const content::MissionHouse& store = *std::ranges::find_if(map.houses, own);
            CHECK(houseTypes[store.type].key == "store");
            const data::FootprintTile door =
                data::tileBelowEntrance(houseTypes[store.type], store.x, store.y);
            // The entrance, the tile it opens onto and that tile's left and right neighbours.
            CHECK(map.terrain.overlayAt(door.x, door.y - 1) == sim::TileOverlay::Road);
            for (const std::int32_t dx : {-1, 0, 1}) {
                CHECK(map.terrain.overlayAt(door.x + dx, door.y) == sim::TileOverlay::Road);
            }
            std::int32_t serfs = 0;
            std::int32_t builders = 0;
            for (const content::MissionUnit& unit : map.units) {
                if (unit.owner != p) {
                    continue;
                }
                const std::string& key = unitTypes.types[static_cast<std::size_t>(unit.type)].key;
                serfs += key == "serf" ? 1 : 0;
                builders += key == "builder" ? 1 : 0;
                CHECK(map.terrain.overlayAt(unit.tile.x, unit.tile.y) != sim::TileOverlay::Road);
                CHECK(std::ranges::find(taken, unit.tile) == taken.end());
                taken.push_back(unit.tile);
            }
            CHECK(serfs == wanted.serfs);
            CHECK(builders == wanted.builders);
        }
    }
}

TEST_CASE("Every player has as much calm ground, in one piece round their start, fit to build on",
          "[mapgen]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    for (const std::int32_t players : {kMinPlayers, 8, kMaxPlayers}) {
        for (const std::uint64_t seed : {1, 2, 3}) {
            CAPTURE(players, seed);
            const GenerateResult result = generate({.seed = seed, .players = players}, gameData().rules());
            REQUIRE(result.map);
            const sim::Terrain& terrain = result.map->map.terrain;
            const std::int32_t size = result.report.size;
            REQUIRE(std::ssize(result.calm) == std::ptrdiff_t{size} * size);
            std::int32_t unfit = 0;
            for (std::int32_t p = 0; p < players; ++p) {
                const auto own = static_cast<std::uint8_t>(p + 1);
                const auto& start = result.map->map.centerScreens[static_cast<std::size_t>(p)];
                REQUIRE(start);
                // Walks the share from the start over tile edges.
                std::vector<std::uint8_t> seen(result.calm.size(), 0);
                std::vector<sim::TilePos> open{*start};
                std::int32_t reached = 0;
                while (!open.empty()) {
                    const sim::TilePos tile = open.back();
                    open.pop_back();
                    const auto at = static_cast<std::size_t>(tile.y * size + tile.x);
                    if (!terrain.containsTile(tile.x, tile.y) || seen[at] != 0 || result.calm[at] != own) {
                        continue;
                    }
                    seen[at] = 1;
                    ++reached;
                    const std::int32_t x = tile.x;
                    const std::int32_t y = tile.y;
                    unfit +=
                        sim::heightAllowsHouse({terrain.heightAt(x, y), terrain.heightAt(x + 1, y),
                                                terrain.heightAt(x + 1, y + 1), terrain.heightAt(x, y + 1)},
                                               sim::HeightScale::Terrain)
                            ? 0
                            : 1;
                    open.insert(open.end(), {{x + 1, y}, {x - 1, y}, {x, y + 1}, {x, y - 1}});
                }
                CHECK(reached == gameData().numbers.meadow.calmTiles);
                CHECK(std::ranges::count(result.calm, own) == reached);
            }
            CHECK(unfit == 0);
        }
    }
}

TEST_CASE("Every player has a wood of their own that their people can walk to", "[mapgen]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const GroveNumbers& wanted = gameData().numbers.grove;
    const auto& houseTypes = gameData().sim.houseTypes.types;
    const sim::TreeRules& trees = gameData().sim.treeRules;
    core::Logger log(core::LogLevel::Error, {});
    for (const std::int32_t players : {kMinPlayers, 8, kMaxPlayers}) {
        for (const std::uint64_t seed : {1, 2, 3}) {
            CAPTURE(players, seed);
            const GenerateResult result = generate({.seed = seed, .players = players}, gameData().rules());
            REQUIRE(result.map);
            CHECK(result.accepted);
            const content::OriginalMap& map = result.map->map;
            mapdoc::DisplayWorld display(*result.map, gameData().sim, log);
            display.settle();
            const auto areaOf = [&](sim::TilePos tile) {
                return display.world().passability().walkConnectAt(tile.x, tile.y, sim::Passability::Walk);
            };

            std::vector<sim::TilePos> entrances(static_cast<std::size_t>(players));
            std::vector<sim::AreaId> areas(static_cast<std::size_t>(players));
            for (const content::MissionHouse& house : map.houses) {
                const data::FootprintTile door = data::entranceTile(houseTypes[house.type], house.x, house.y);
                entrances[house.owner] = {door.x, door.y};
                areas[house.owner] = areaOf({door.x, door.y + 1});
            }

            std::vector<std::int32_t> count(static_cast<std::size_t>(players), 0);
            std::vector<std::int64_t> nearest(static_cast<std::size_t>(players),
                                              std::numeric_limits<std::int64_t>::max());
            std::int32_t unreachable = 0;
            std::int32_t crowding = 0;
            for (std::int32_t y = 0; y < map.terrain.height(); ++y) {
                for (std::int32_t x = 0; x < map.terrain.width(); ++x) {
                    if (trees.startAge(map.terrain.objectAt(x, y)) == 0) {
                        continue;
                    }
                    std::size_t owner = 0;
                    std::int64_t least = std::numeric_limits<std::int64_t>::max();
                    for (std::size_t p = 0; p < entrances.size(); ++p) {
                        const std::int64_t dx = x - entrances[p].x;
                        const std::int64_t dy = y - entrances[p].y;
                        if (dx * dx + dy * dy < least) {
                            least = dx * dx + dy * dy;
                            owner = p;
                        }
                    }
                    ++count[owner];
                    nearest[owner] = std::min(nearest[owner], least);
                    // The tree's own tile is one a woodcutter fells it from, and stays one for the trees
                    // round it as long as neither a tree nor its stump closes a tile.
                    const std::uint8_t object = map.terrain.objectAt(x, y);
                    const sim::PassabilityRules& walking = display.world().passabilityRules();
                    unreachable += areaOf({x, y}) == areas[owner] && !walking.allBlocked(object) &&
                                           !walking.allBlocked(trees.felling(object).stump)
                                       ? 0
                                       : 1;
                    crowding += least < std::int64_t{wanted.clearRadius} * wanted.clearRadius ? 1 : 0;
                }
            }
            CHECK(unreachable == 0);
            CHECK(crowding == 0);
            for (std::size_t p = 0; p < entrances.size(); ++p) {
                CAPTURE(p);
                CHECK(count[p] >= wanted.startTrees * 4 / 5);
                CHECK(count[p] <= wanted.startTrees * 6 / 5);
                CHECK(nearest[p] <= 16 * 16);
            }
        }
    }
}

TEST_CASE("A wood changes no walk area and no height", "[mapgen]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    core::Logger log(core::LogLevel::Error, {});
    for (const std::int32_t players : {kMinPlayers, 8, kMaxPlayers}) {
        for (const std::uint64_t seed : {1, 2, 3}) {
            CAPTURE(players, seed);
            const GenerateResult with = generate({.seed = seed, .players = players}, gameData().rules());
            const GenerateResult without =
                generate({.seed = seed, .players = players, .without = {"grove"}}, gameData().rules());
            REQUIRE(with.map);
            REQUIRE(without.map);
            mapdoc::DisplayWorld wooded(*with.map, gameData().sim, log);
            mapdoc::DisplayWorld bare(*without.map, gameData().sim, log);
            wooded.settle();
            bare.settle();
            const sim::Terrain& terrain = with.map->map.terrain;
            std::int32_t areas = 0;
            std::int32_t heights = 0;
            for (std::int32_t y = 0; y <= terrain.height(); ++y) {
                for (std::int32_t x = 0; x <= terrain.width(); ++x) {
                    heights += terrain.heightAt(x, y) == without.map->map.terrain.heightAt(x, y) ? 0 : 1;
                    if (terrain.containsTile(x, y)) {
                        areas +=
                            wooded.world().passability().walkConnectAt(x, y, sim::Passability::Walk) ==
                                    bare.world().passability().walkConnectAt(x, y, sim::Passability::Walk)
                                ? 0
                                : 1;
                    }
                }
            }
            CHECK(areas == 0);
            CHECK(heights == 0);
        }
    }
}

TEST_CASE("A generated map saved from the editor loads as the same map", "[mapgen]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    GenerateResult result = generate({.seed = 11, .players = 4, .teams = 2}, gameData().rules());
    REQUIRE(result.map);
    const mapdoc::EditRules rules{.sim = gameData().sim, .import = gameData().import};
    mapdoc::EditorDocument editor = mapdoc::newMap({.width = 64, .height = 64, .seed = 1}, rules);
    REQUIRE(editor.replaceMap(std::move(*result.map)));

    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "kr_mapgen_saved";
    std::filesystem::remove_all(folder);
    const std::array dirs{folder};
    const mapdoc::SaveResult saved = mapdoc::saveUnder(editor.data(), {}, "generated", dirs, rules);
    REQUIRE(saved.status == mapdoc::SaveResult::Status::Written);

    const content::MissionTerrainRules missionRules =
        content::makeMissionRules(gameData().sim, gameData().import);
    std::string missionNote;
    content::OriginalMapResult loaded =
        content::loadMapFile(saved.path, gameData().import.transitions, &missionRules, missionNote);
    INFO(loaded.error);
    REQUIRE(loaded.ok());
    REQUIRE(loaded.meta);
    CHECK(missionNote.empty());
    const content::MapDocument reopened{.map = std::move(*loaded.map), .meta = std::move(*loaded.meta)};
    CHECK(bytes(reopened) == bytes(editor.data()));
    std::filesystem::remove_all(folder);
}
