#include "../../src/mapgen/src/work.hpp"
#include "game_packs.hpp"
#include "test_logger.hpp"

#include <kr/content/kr_map.hpp>
#include <kr/content/match_assembly.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/data/house_footprint.hpp>
#include <kr/mapdoc/display_world.hpp>
#include <kr/mapdoc/editor_document.hpp>
#include <kr/mapdoc/map_file.hpp>
#include <kr/mapdoc/new_map.hpp>
#include <kr/mapgen/generate.hpp>
#include <kr/sim/build_query.hpp>
#include <kr/sim/ground_derive.hpp>
#include <kr/sim/passability.hpp>
#include <kr/sim/stone_dig.hpp>
#include <kr/sim/terrain_state.hpp>
#include <kr/sim/walk_connect.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <queue>
#include <string>
#include <string_view>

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

    // Two, four and eight players, and a free for all of six.
    constexpr std::array<GeneratorSettings, 4> kMixedSettings{{{.seed = 1, .players = 2},
                                                               {.seed = 2, .players = 4, .teams = 2},
                                                               {.seed = 3, .players = 8, .teams = 2},
                                                               {.seed = 5, .players = 6}}};

    constexpr std::int32_t kStoneReach = 45; // tiles from a start within which its stone counts

    // Walking distance in tenths of a tile from the nearest of `from` to every tile; -1 where none gets.
    std::vector<std::int32_t> walks(const sim::PassabilityCache& cache, std::int32_t width,
                                    std::int32_t height, const std::vector<sim::TilePos>& from) {
        std::vector<std::int32_t> cost(static_cast<std::size_t>(width) * static_cast<std::size_t>(height),
                                       -1);
        std::priority_queue<std::pair<std::int32_t, std::int32_t>,
                            std::vector<std::pair<std::int32_t, std::int32_t>>, std::greater<>>
            open;
        for (const sim::TilePos at : from) {
            cost[static_cast<std::size_t>(at.y * width + at.x)] = 0;
            open.emplace(0, at.y * width + at.x);
        }
        while (!open.empty()) {
            const auto [reached, tile] = open.top();
            open.pop();
            if (reached != cost[static_cast<std::size_t>(tile)]) {
                continue;
            }
            const sim::TilePos at{tile % width, tile / width};
            for (std::int32_t dy = -1; dy <= 1; ++dy) {
                for (std::int32_t dx = -1; dx <= 1; ++dx) {
                    const sim::TilePos to{at.x + dx, at.y + dy};
                    if ((dx == 0 && dy == 0) || to.x < 0 || to.y < 0 || to.x >= width || to.y >= height ||
                        !cache.passable(to.x, to.y, sim::Passability::Walk) ||
                        !cache.canStepDiagonal(at, to)) {
                        continue;
                    }
                    const auto i = static_cast<std::size_t>(to.y * width + to.x);
                    const std::int32_t next = reached + (dx == 0 || dy == 0 ? 10 : 14);
                    if (cost[i] < 0 || next < cost[i]) {
                        cost[i] = next;
                        open.emplace(next, to.y * width + to.x);
                    }
                }
            }
        }
        return cost;
    }

    // A barrier along `path` on a 64 tile map of grass leaves its two sides apart.
    bool separates(std::vector<Point> path, std::int32_t radius, sim::TerrainKind kind, std::int32_t ax,
                   std::int32_t ay, std::int32_t bx, std::int32_t by) {
        VertexMask mask(65);
        stampPath(mask, path, radius, 1);
        sim::Terrain terrain(64, 64);
        for (std::int32_t y = 0; y <= 64; ++y) {
            for (std::int32_t x = 0; x <= 64; ++x) {
                if (mask.at(x, y) != 0) {
                    terrain.setVertexKind(x, y, kind);
                }
            }
        }
        const sim::PassabilityRules rules(gameData().sim.terrainKinds, gameData().sim.mapElements,
                                          gameData().sim.deposits);
        sim::PassabilityCache cache;
        cache.rebuild(terrain, rules);
        const auto a = cache.walkConnectAt(ax, ay, sim::Passability::Walk);
        const auto b = cache.walkConnectAt(bx, by, sim::Passability::Walk);
        REQUIRE(a != sim::kNoArea);
        REQUIRE(b != sim::kNoArea);
        return a != b;
    }

}

TEST_CASE("A swept barrier closes straight, along both diagonals and at one in two", "[mapgen]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const auto at = [](std::int32_t x, std::int32_t y) { return Point{x * kSub, y * kSub}; };
    struct Material {
        sim::TerrainKind kind;
        std::int32_t radius; // the narrowest the generator sweeps
    };
    for (const auto& [kind, radius] : {Material{sim::TerrainKind::Water, kSub * 3 / 2},
                                       Material{sim::TerrainKind::IronMount, kSub * 9 / 4}}) {
        CAPTURE(static_cast<int>(kind));
        CHECK(separates({at(0, 32), at(64, 32)}, radius, kind, 32, 10, 32, 50));
        CHECK(separates({at(0, 0), at(64, 64)}, radius, kind, 50, 10, 10, 50));
        CHECK(separates({at(0, 64), at(64, 0)}, radius, kind, 10, 10, 50, 50));
        CHECK(separates({at(0, 16), at(64, 48)}, radius, kind, 50, 8, 10, 55));
        CHECK(separates({at(16, 0), at(48, 64)}, radius, kind, 55, 10, 8, 50));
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

TEST_CASE("Small objects leave the building ground of a town free", "[mapgen]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const sim::TreeRules& trees = gameData().sim.treeRules;
    for (const GeneratorSettings& settings : {GeneratorSettings{.seed = 1, .players = 2},
                                              GeneratorSettings{.seed = 3, .players = 8, .teams = 2}}) {
        CAPTURE(settings.players);
        const GenerateResult result = generate(settings, gameData().rules());
        REQUIRE(result.map);
        const sim::Terrain& terrain = result.map->map.terrain;
        std::int32_t blocking = 0;
        for (std::int32_t y = 0; y < terrain.height(); ++y) {
            for (std::int32_t x = 0; x < terrain.width(); ++x) {
                const std::uint8_t object = terrain.objectAt(x, y);
                if (object == sim::Terrain::kNoObject || trees.startAge(object) != 0) {
                    continue;
                }
                const data::MapElement& element = gameData().sim.mapElements[object];
                for (const Point& home : result.plan.homes) {
                    const std::int32_t dx = x - home.x / kSub;
                    const std::int32_t dy = y - home.y / kSub;
                    if (dx * dx + dy * dy < 12 * 12) {
                        blocking += !element.canBeRemoved || element.allBlocked || element.diagonalBlocked;
                    }
                }
            }
        }
        CHECK(blocking == 0);
        CHECK(result.report.smallObjects > 40);
    }
}

// A field thins out towards its edge, so its tile count alone does not tell what it holds.
TEST_CASE("The coal of a generated map smelts all its iron and gold", "[mapgen]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const GenerateResult result = generate({.seed = 11, .players = 4, .teams = 2}, gameData().rules());
    REQUIRE(result.map);
    const sim::Terrain& terrain = result.map->map.terrain;
    std::array<std::int32_t, 4> units{}; // wares, by resource
    for (std::int32_t y = 0; y < terrain.height(); ++y) {
        for (std::int32_t x = 0; x < terrain.width(); ++x) {
            if (const auto deposit = sim::decodeDeposit(terrain.depositAt(x, y))) {
                units[static_cast<std::size_t>(deposit->resource)] += deposit->stage;
            }
        }
    }
    const auto of = [&](data::DepositResource resource) { return units[static_cast<std::size_t>(resource)]; };
    // One coal for a gold ore, two for an iron ore.
    CHECK(of(data::DepositResource::Coal) >=
          of(data::DepositResource::Gold) + 2 * of(data::DepositResource::Iron));
}

// The land's noise left under the water, or no heights at all, shows only in the picture: ridges and pits,
// or one flat colour.
TEST_CASE("Water has one surface of soft swells", "[mapgen]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    constexpr std::int32_t kWindow = 9;
    for (const std::uint64_t seed : {11, 19, 21}) {
        CAPTURE(seed);
        const GenerateResult result = generate({.seed = seed, .players = 8}, gameData().rules());
        REQUIRE(result.map);
        const sim::Terrain& terrain = result.map->map.terrain;
        const auto wet = [&](std::int32_t x, std::int32_t y) {
            return terrain.kindAt(x, y) == sim::TerrainKind::Water;
        };
        std::vector<std::int32_t> steps;
        std::int32_t flat = 0;
        for (std::int32_t y = 0; y < terrain.height(); ++y) {
            for (std::int32_t x = 0; x < terrain.width(); ++x) {
                if (!wet(x, y)) {
                    continue;
                }
                const std::int32_t own = terrain.heightAt(x, y);
                if (wet(x + 1, y)) {
                    steps.push_back(std::abs(terrain.heightAt(x + 1, y) - own));
                }
                if (wet(x, y + 1)) {
                    steps.push_back(std::abs(terrain.heightAt(x, y + 1) - own));
                }
                if (x + kWindow > terrain.width() || y + kWindow > terrain.height()) {
                    continue;
                }
                bool open = true;
                std::int32_t low = own;
                std::int32_t high = own;
                for (std::int32_t dy = 0; dy < kWindow && open; ++dy) {
                    for (std::int32_t dx = 0; dx < kWindow && open; ++dx) {
                        open = wet(x + dx, y + dy);
                        low = std::min<std::int32_t>(low, terrain.heightAt(x + dx, y + dy));
                        high = std::max<std::int32_t>(high, terrain.heightAt(x + dx, y + dy));
                    }
                }
                flat += open && high - low <= 2 ? 1 : 0;
            }
        }
        REQUIRE(steps.size() > 500);
        std::ranges::sort(steps);
        std::int64_t sum = 0;
        for (const std::int32_t step : steps) {
            sum += step;
        }
        // In the map's heights, 1.7 to one of the unevenness a painter sees.
        const auto mean10 = sum * 10 / static_cast<std::int64_t>(steps.size());
        CHECK(mean10 >= 25);
        CHECK(mean10 <= 94);
        CHECK(steps[steps.size() * 99 / 100] <= 31);
        CHECK(flat == 0);
    }
}

// Deposits that touch draw their rims round each other, and the tile pass between two rocks would
// spoil the picture of one.
TEST_CASE("Different deposits never touch", "[mapgen]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    for (const GeneratorSettings& settings : kMixedSettings) {
        CAPTURE(settings.players);
        const GenerateResult result = generate(settings, gameData().rules());
        REQUIRE(result.map);
        const sim::Terrain& terrain = result.map->map.terrain;
        std::int32_t touching = 0;
        std::int32_t oreInStone = 0; // corners of stone tiles that are iron or gold rock
        for (std::int32_t y = 0; y < terrain.height(); ++y) {
            for (std::int32_t x = 0; x < terrain.width(); ++x) {
                const auto here = sim::decodeDeposit(terrain.depositAt(x, y));
                if (!here) {
                    continue;
                }
                for (std::int32_t ny = std::max(y - 1, 0); ny <= std::min(y + 1, terrain.height() - 1);
                     ++ny) {
                    for (std::int32_t nx = std::max(x - 1, 0); nx <= std::min(x + 1, terrain.width() - 1);
                         ++nx) {
                        const auto there = sim::decodeDeposit(terrain.depositAt(nx, ny));
                        touching += there && there->resource != here->resource ? 1 : 0;
                    }
                }
                if (here->resource != data::DepositResource::Stone) {
                    continue;
                }
                for (std::int32_t vy = y; vy <= y + 1; ++vy) {
                    for (std::int32_t vx = x; vx <= x + 1; ++vx) {
                        using enum sim::TerrainKind;
                        const sim::TerrainKind kind = terrain.kindAt(vx, vy);
                        oreInStone += kind == Iron || kind == Gold || kind == IronMount || kind == GoldMount;
                    }
                }
            }
        }
        CHECK(touching == 0);
        CHECK(oreInStone == 0);
    }
}

// A rock handed from one mountain to the other on a tile with soft ground walks on tile by tile until the
// whole rim of the second is drawn as the first.
TEST_CASE("Two different mountains that touch keep their own rock", "[mapgen]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    constexpr std::int32_t kSize = 32;
    constexpr std::int32_t kSide = kSize + 1;
    const GeneratorRules rules = gameData().rules();
    const detail::Context context{
        .rules = rules, .numbers = gameData().numbers, .seed = 1, .size = kSize, .players = 2, .teams = 2};
    const detail::Masks masks{.barrier = VertexMask(kSide),
                              .keepOpen = VertexMask(kSide),
                              .stamped = VertexMask(kSide),
                              .bare = VertexMask(kSide)};
    const auto grass = static_cast<std::uint8_t>(sim::TerrainKind::Grass);
    const auto iron = static_cast<std::uint8_t>(sim::TerrainKind::IronMount);
    const auto gold = static_cast<std::uint8_t>(sim::TerrainKind::GoldMount);
    constexpr auto kVertices = static_cast<std::size_t>(kSide * kSide);
    constexpr auto kTiles = static_cast<std::size_t>(kSize * kSize);
    detail::Content content;
    content.kind.assign(kVertices, grass);
    content.height.assign(kVertices, 30);
    content.pinned.assign(kVertices, 0);
    content.object.assign(kTiles, sim::Terrain::kNoObject);
    content.deposit.assign(kTiles, sim::kDepositNone);
    content.turn.assign(kTiles, 0);
    // Two blocks side by side, so that their top and bottom rims run into each other on grass.
    for (std::int32_t y = 8; y <= 20; ++y) {
        for (std::int32_t x = 5; x <= 26; ++x) {
            content.kind[detail::cell(kSide, x, y)] = x <= 15 ? iron : gold;
        }
    }
    content.ground = content.kind;
    content.under = content.height;

    detail::separateKinds(context, masks, content);

    for (const std::int32_t y : {8, 14}) {
        for (std::int32_t x = 6; x <= 25; ++x) {
            CAPTURE(x, y);
            CHECK(content.kind[detail::cell(kSide, x, y)] == (x <= 15 ? iron : gold));
        }
    }
}

// Later passes repaint the ground, so one of them could put grass or a mountain's edge back beside coal.
TEST_CASE("Coal lies on earth with earth all round it", "[mapgen]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    for (const GeneratorSettings& settings : kMixedSettings) {
        CAPTURE(settings.players);
        const GenerateResult result = generate(settings, gameData().rules());
        REQUIRE(result.map);
        const sim::Terrain& terrain = result.map->map.terrain;
        std::int32_t bare = 0; // vertices of a coal tile and the eight round it that are no earth
        for (std::int32_t y = 0; y < terrain.height(); ++y) {
            for (std::int32_t x = 0; x < terrain.width(); ++x) {
                const auto deposit = sim::decodeDeposit(terrain.depositAt(x, y));
                if (!deposit || deposit->resource != data::DepositResource::Coal) {
                    continue;
                }
                for (std::int32_t vy = y - 1; vy <= y + 2; ++vy) {
                    for (std::int32_t vx = x - 1; vx <= x + 2; ++vx) {
                        const sim::TerrainKind kind = terrain.kindAt(vx, vy);
                        bare += kind != sim::TerrainKind::Dirt && kind != sim::TerrainKind::Coal ? 1 : 0;
                    }
                }
            }
        }
        CHECK(bare == 0);
    }
}

TEST_CASE("Only earth and coal lie between coal and an iron or gold mountain close by", "[mapgen]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    constexpr std::int32_t kClose = 4; // tiles
    const auto isOre = [](sim::TerrainKind kind) {
        using enum sim::TerrainKind;
        return kind == IronMount || kind == GoldMount || kind == Iron || kind == Gold;
    };
    for (const GeneratorSettings& settings : kMixedSettings) {
        CAPTURE(settings.players);
        const GenerateResult result = generate(settings, gameData().rules());
        REQUIRE(result.map);
        const sim::Terrain& terrain = result.map->map.terrain;
        std::int32_t broken = 0;
        std::int32_t lines = 0;
        const auto quarried = [&](std::int32_t x, std::int32_t y) {
            bool stone = false;
            for (std::int32_t ty = std::max(y - 1, 0); ty <= std::min(y, terrain.height() - 1); ++ty) {
                for (std::int32_t tx = std::max(x - 1, 0); tx <= std::min(x, terrain.width() - 1); ++tx) {
                    const auto deposit = sim::decodeDeposit(terrain.depositAt(tx, ty));
                    stone = stone || (deposit && deposit->resource == data::DepositResource::Stone);
                }
            }
            return stone;
        };
        for (std::int32_t y = 0; y <= terrain.height(); ++y) {
            for (std::int32_t x = 0; x <= terrain.width(); ++x) {
                bool coal = false; // a corner of a coal tile
                for (std::int32_t ty = std::max(y - 1, 0); ty <= std::min(y, terrain.height() - 1); ++ty) {
                    for (std::int32_t tx = std::max(x - 1, 0); tx <= std::min(x, terrain.width() - 1); ++tx) {
                        const auto deposit = sim::decodeDeposit(terrain.depositAt(tx, ty));
                        coal = coal || (deposit && deposit->resource == data::DepositResource::Coal);
                    }
                }
                if (!coal) {
                    continue;
                }
                for (std::int32_t dy = -kClose; dy <= kClose; ++dy) {
                    for (std::int32_t dx = -kClose; dx <= kClose; ++dx) {
                        if (dx * dx + dy * dy > kClose * kClose || x + dx < 0 || y + dy < 0 ||
                            x + dx > terrain.width() || y + dy > terrain.height() ||
                            !isOre(terrain.kindAt(x + dx, y + dy))) {
                            continue;
                        }
                        ++lines;
                        const std::int32_t steps = std::max(std::abs(dx), std::abs(dy));
                        for (std::int32_t k = 1; k < steps; ++k) {
                            const std::int32_t vx =
                                x + (2 * dx * k + (dx < 0 ? -steps : steps)) / (2 * steps);
                            const std::int32_t vy =
                                y + (2 * dy * k + (dy < 0 ? -steps : steps)) / (2 * steps);
                            const sim::TerrainKind kind = terrain.kindAt(vx, vy);
                            // Plain rock is the mountain's own where no stone can be cut from it, which tells
                            // it from an outcrop.
                            broken += kind != sim::TerrainKind::Dirt && kind != sim::TerrainKind::Coal &&
                                              !isOre(kind) &&
                                              !(kind == sim::TerrainKind::Stone && !quarried(vx, vy))
                                          ? 1
                                          : 0;
                        }
                    }
                }
            }
        }
        CHECK(lines > 0);
        CHECK(broken == 0);
    }
}

TEST_CASE("Every player has the same amount of coal, enough for their ore, near their mines", "[mapgen]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const auto& types = gameData().sim.houseTypes.types;
    const sim::PassabilityRules rules(gameData().sim.terrainKinds, gameData().sim.mapElements,
                                      gameData().sim.deposits);
    const CoalNumbers& numbers = gameData().numbers.coal;
    for (const GeneratorSettings& settings : kMixedSettings) {
        CAPTURE(settings.players);
        const GenerateResult result = generate(settings, gameData().rules());
        REQUIRE(result.map);
        const sim::Terrain& terrain = result.map->map.terrain;
        sim::PassabilityCache cache;
        cache.rebuild(terrain, rules);
        const std::int32_t width = terrain.width();
        const std::size_t tiles =
            static_cast<std::size_t>(width) * static_cast<std::size_t>(terrain.height());
        const std::size_t players = result.plan.homes.size();

        std::vector<std::vector<std::int32_t>> fromStart;
        for (const Point& home : result.plan.homes) {
            fromStart.push_back(walks(cache, width, terrain.height(), {{home.x / kSub, home.y / kSub}}));
        }
        // The player nearest on foot to the tile or one beside it; -1 where nobody gets there.
        const auto ownerOf = [&](std::int32_t x, std::int32_t y) {
            std::int32_t owner = -1;
            std::int32_t best = 0;
            for (std::size_t p = 0; p < players; ++p) {
                for (std::int32_t ny = std::max(y - 1, 0); ny <= std::min(y + 1, terrain.height() - 1);
                     ++ny) {
                    for (std::int32_t nx = std::max(x - 1, 0); nx <= std::min(x + 1, width - 1); ++nx) {
                        const std::int32_t walk = fromStart[p][static_cast<std::size_t>(ny * width + nx)];
                        if (walk >= 0 && (owner < 0 || walk < best)) {
                            owner = static_cast<std::int32_t>(p);
                            best = walk;
                        }
                    }
                }
            }
            return owner;
        };
        std::vector<std::int32_t> coalTiles(players, 0);
        std::vector<std::int32_t> coalUnits(players, 0);
        std::vector<std::int32_t> need(players, 0);
        std::vector<std::int32_t> owner(tiles, -1); // of coal tiles
        for (std::int32_t y = 0; y < terrain.height(); ++y) {
            for (std::int32_t x = 0; x < width; ++x) {
                const auto deposit = sim::decodeDeposit(terrain.depositAt(x, y));
                if (!deposit || deposit->resource == data::DepositResource::Stone) {
                    continue;
                }
                const std::int32_t of = ownerOf(x, y);
                if (of < 0) {
                    continue;
                }
                const auto p = static_cast<std::size_t>(of);
                if (deposit->resource == data::DepositResource::Coal) {
                    owner[static_cast<std::size_t>(y * width + x)] = of;
                    ++coalTiles[p];
                    coalUnits[p] += deposit->stage;
                } else {
                    // One coal for a gold ore, two for an iron ore.
                    need[p] += deposit->resource == data::DepositResource::Iron ? 2 * deposit->stage
                                                                                : deposit->stage;
                }
            }
        }
        const std::int32_t least = std::ranges::min(coalUnits);
        for (std::size_t p = 0; p < players; ++p) {
            CAPTURE(p);
            CHECK(coalTiles[p] >= numbers.floor);
            CHECK(coalUnits[p] * 100 <= least * (100 + numbers.spread));
            CHECK(coalUnits[p] >= need[p]);
        }

        // Every field begins within the walk from a mine that the map keeps to.
        core::Logger& log = content::testing::testLogger();
        const mapdoc::DisplayWorld display(*result.map, gameData().sim, log);
        const sim::BuildQueryInputs inputs;
        std::vector<std::vector<std::int32_t>> fromMines;
        for (std::size_t p = 0; p < players; ++p) {
            std::vector<sim::TilePos> doors;
            const std::int32_t hx = result.plan.homes[p].x / kSub;
            const std::int32_t hy = result.plan.homes[p].y / kSub;
            for (const std::string_view key : {"iron_mine", "gold_mine"}) {
                const auto type = std::ranges::find(types, key, &data::HouseTypeDefinition::key);
                REQUIRE(type != types.end());
                for (std::int32_t y = hy - 45; y <= hy + 45; ++y) {
                    for (std::int32_t x = hx - 45; x <= hx + 45; ++x) {
                        if (sim::checkHousePlan(display.world(), inputs, static_cast<std::uint8_t>(p),
                                                type->id, x, y)
                                .valid) {
                            const data::FootprintTile below = data::tileBelowEntrance(*type, x, y);
                            doors.push_back({below.x, below.y});
                        }
                    }
                }
            }
            fromMines.push_back(walks(cache, width, terrain.height(), doors));
        }
        std::vector<std::uint8_t> seen(tiles, 0);
        for (std::size_t first = 0; first < tiles; ++first) {
            if (owner[first] < 0 || seen[first] != 0) {
                continue;
            }
            std::vector<std::size_t> field{first};
            seen[first] = 1;
            for (std::size_t next = 0; next < field.size(); ++next) {
                const std::int32_t x = static_cast<std::int32_t>(field[next]) % width;
                const std::int32_t y = static_cast<std::int32_t>(field[next]) / width;
                for (std::int32_t ny = std::max(y - 3, 0); ny <= std::min(y + 3, terrain.height() - 1);
                     ++ny) {
                    for (std::int32_t nx = std::max(x - 3, 0); nx <= std::min(x + 3, width - 1); ++nx) {
                        const auto i = static_cast<std::size_t>(ny * width + nx);
                        if (owner[i] == owner[first] && seen[i] == 0) {
                            seen[i] = 1;
                            field.push_back(i);
                        }
                    }
                }
            }
            if (field.size() < 10) {
                continue; // stray lumps
            }
            std::int32_t nearest = -1; // tenths of a tile
            for (const std::size_t i : field) {
                const std::int32_t walk = fromMines[static_cast<std::size_t>(owner[first])][i];
                nearest = walk >= 0 && (nearest < 0 || walk < nearest) ? walk : nearest;
            }
            CAPTURE(owner[first], field.size(), first % static_cast<std::size_t>(width),
                    first / static_cast<std::size_t>(width));
            CHECK(nearest >= 0);
            CHECK(nearest <= result.report.coalReach * 10);
        }
    }
}

TEST_CASE("Rivers and ridges are unbroken chains of borders, and only the main one parts friends",
          "[mapgen]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    std::int32_t rivers = 0;
    for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        CAPTURE(seed);
        const GenerateResult result = generate({.seed = seed, .players = 4, .teams = 2}, gameData().rules());
        const Plan& plan = result.plan;
        std::vector<std::uint8_t> used(plan.borders.size(), 0);
        bool mainRiver = true; // the first water chain
        for (const Chain& chain : plan.chains) {
            REQUIRE(chain.borders.size() == chain.reversed.size());
            REQUIRE_FALSE(chain.borders.empty());
            Point end{};
            for (std::size_t i = 0; i < chain.borders.size(); ++i) {
                const auto b = static_cast<std::size_t>(chain.borders[i]);
                const Border& border = plan.borders[b];
                const bool back = chain.reversed[i] != 0;
                CHECK(used[b] == 0);
                used[b] = 1;
                if (i > 0) {
                    CHECK(end == (back ? border.path.back() : border.path.front()));
                }
                end = back ? border.path.front() : border.path.back();
                if (border.relation == Relation::Ally) {
                    CHECK((chain.dominant || (chain.material == Material::Water && mainRiver)));
                }
            }
            if (chain.material == Material::Water) {
                mainRiver = false;
                ++rivers;
            }
        }
        for (std::size_t b = 0; b < plan.borders.size(); ++b) {
            for (const ClosedStretch& stretch : plan.borders[b].closed) {
                if (stretch.material == Material::Water) {
                    CHECK(used[b] != 0);
                }
            }
        }
    }
    CHECK(rivers >= 6);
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

TEST_CASE("Bridges of both directions are walked from bank to bank and survive saving with their tiles",
          "[mapgen]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const sim::PassabilityRules rules(gameData().sim.terrainKinds, gameData().sim.mapElements,
                                      gameData().sim.deposits);
    const mapdoc::EditRules editRules{.sim = gameData().sim, .import = gameData().import};
    const content::MissionTerrainRules missionRules =
        content::makeMissionRules(gameData().sim, gameData().import);
    std::array<std::int32_t, 2> bridges{}; // west to east, north to south
    std::int32_t longBridges = 0;
    constexpr std::int32_t kLong = 14; // deck tiles from which a bridge is a long one
    for (std::uint64_t seed = 1;
         seed <= 40 && (seed <= 3 || bridges[0] == 0 || bridges[1] == 0 || longBridges == 0); ++seed) {
        CAPTURE(seed);
        const GenerateResult result = generate({.seed = seed, .players = 4, .teams = 2}, gameData().rules());
        REQUIRE(result.map);
        const sim::Terrain& terrain = result.map->map.terrain;
        sim::PassabilityCache cache;
        cache.rebuild(terrain, rules);
        for (const Border& border : result.plan.borders) {
            for (const Opening& opening : border.openings) {
                const Crossing& crossing = opening.crossing;
                if (!crossing.bridge) {
                    continue;
                }
                ++bridges[crossing.northSouth ? 1 : 0];
                longBridges += crossing.to - crossing.from >= kLong ? 1 : 0;
                CAPTURE(crossing.northSouth, crossing.firstLine, crossing.from, crossing.to);
                const auto tile = [&](std::int32_t line, std::int32_t along) {
                    return crossing.northSouth ? sim::TilePos{line, along} : sim::TilePos{along, line};
                };
                // Every lane, parapets too, from the bank before the bridge to the bank behind it.
                for (std::int32_t line = crossing.firstLine; line < crossing.lastLine; ++line) {
                    for (std::int32_t along = crossing.from - 1; along <= crossing.to; ++along) {
                        const sim::TilePos at = tile(line, along);
                        CHECK(cache.passable(at.x, at.y, sim::Passability::Walk));
                        if (along < crossing.to) {
                            CHECK(cache.canStepDiagonal(at, tile(line, along + 1)));
                        }
                    }
                }
                const std::int32_t middle = (crossing.from + crossing.to) / 2;
                const sim::TilePos deck = tile(crossing.firstLine + 1, middle);
                const sim::TilePos parapet = tile(crossing.firstLine, middle);
                const auto roadable = [&](sim::TilePos at) {
                    return sim::tileRoadable(
                        sim::tileSurroundings(terrain, at.x, at.y, sim::HeightScale::Terrain), rules);
                };
                CHECK(roadable(deck));
                // Only the far wall of a bridge seen from the front is a parapet tile; along a face the
                // deck's own ground runs up to the wall.
                CHECK(roadable(parapet) == crossing.northSouth);
                // The water goes on under both sides, which nobody walks.
                for (const std::int32_t line : crossing.northSouth
                                                   ? std::vector{crossing.firstLine - 1, crossing.lastLine}
                                                   : std::vector{crossing.lastLine}) {
                    const sim::TilePos face = tile(line, middle);
                    CHECK_FALSE(cache.passable(face.x, face.y, sim::Passability::Walk));
                }
                // What a tile drawn from its corners shows where it meets the paving of the deck is
                // cobbles or earth, never grass cut off by the paving's straight edge.
                const auto drawnFromCorners = [&](std::int32_t x, std::int32_t y) {
                    const auto i = static_cast<std::size_t>(y * terrain.width() + x);
                    return result.map->map.look.looks[i].baseTile == data::kNoSavedLook;
                };
                for (const std::int32_t end : {crossing.from, crossing.to}) {
                    for (std::int32_t line = crossing.firstLine + 1; line < crossing.lastLine; ++line) {
                        const sim::TilePos at = tile(line, end);
                        const bool met = drawnFromCorners(at.x, at.y) || drawnFromCorners(at.x - 1, at.y) ||
                                         drawnFromCorners(at.x, at.y - 1) ||
                                         drawnFromCorners(at.x - 1, at.y - 1);
                        const sim::TerrainKind kind = terrain.kindAt(at.x, at.y);
                        CHECK((!met || kind == sim::TerrainKind::CobbleStone ||
                               kind == sim::TerrainKind::Dirt));
                    }
                }
                const auto vertex = [&](std::int32_t line, std::int32_t along) {
                    return crossing.northSouth ? sim::TilePos{line, along} : sim::TilePos{along, line};
                };
                const auto wet = [&](std::int32_t line, std::int32_t along) {
                    const sim::TilePos at = vertex(line, along);
                    return terrain.kindAt(at.x, at.y) == sim::TerrainKind::Water;
                };
                const auto heightOf = [&](std::int32_t line, std::int32_t along) {
                    const sim::TilePos at = vertex(line, along);
                    return static_cast<std::int32_t>(sim::remakeHeightOf(terrain.heightAt(at.x, at.y)));
                };
                // The deck is as long as the water is wide: on the river beside each face the water
                // reaches to within two vertices of either end.
                for (const std::int32_t line : {crossing.firstLine - 2, crossing.lastLine + 2}) {
                    CAPTURE(line);
                    CHECK((wet(line, crossing.from + 1) || wet(line, crossing.from + 2)));
                    CHECK((wet(line, crossing.to - 1) || wet(line, crossing.to - 2)));
                }
                // At each end the face is about as deep as beside it, so the wall runs straight.
                for (const auto [end, inward] : {std::pair{crossing.from, 1}, std::pair{crossing.to, -1}}) {
                    for (const auto [top, foot] : {std::pair{crossing.firstLine, crossing.firstLine - 1},
                                                   std::pair{crossing.lastLine, crossing.lastLine + 1}}) {
                        // Behind a bridge seen from the front the water lies up to the deck.
                        if (!crossing.northSouth && foot < crossing.firstLine) {
                            continue;
                        }
                        const std::int32_t atEnd = heightOf(top, end) - heightOf(foot, end);
                        const std::int32_t next = heightOf(top, end + inward) - heightOf(foot, end + inward);
                        CAPTURE(end, top, atEnd, next);
                        CHECK(atEnd >= 15);
                        CHECK(atEnd <= 30);
                        CHECK(std::abs(next - atEnd) <= 8);
                    }
                }
                // A pier stands in the water, clear of both banks.
                for (std::int32_t along = crossing.from; along < crossing.to; ++along) {
                    const sim::TilePos at = vertex(crossing.lastLine + 1, along);
                    const std::uint16_t art =
                        result.map->map.look.looks[static_cast<std::size_t>(at.y * terrain.width() + at.x)]
                            .baseTile;
                    if (crossing.northSouth || (art != 198 && art != 199)) {
                        continue;
                    }
                    const std::int32_t west = art == 198 ? along - 1 : along - 2;
                    for (std::int32_t a = west; a <= west + 4; ++a) {
                        CAPTURE(along, a);
                        CHECK(wet(crossing.lastLine + 1, a));
                        CHECK(wet(crossing.lastLine + 2, a));
                    }
                }
                if (crossing.northSouth) {
                    continue;
                }
                // Behind the far parapet the water lies just under the deck's edge, following its arch,
                // and comes down to the river row by row, never in one fall.
                const auto level = [&](std::int32_t along, std::int32_t line) {
                    return static_cast<std::int32_t>(sim::remakeHeightOf(terrain.heightAt(along, line)));
                };
                for (std::int32_t along = crossing.from + 2; along <= crossing.to - 2; ++along) {
                    CAPTURE(along);
                    CHECK(level(along, crossing.firstLine) - level(along, crossing.firstLine - 1) <= 10);
                    for (std::int32_t line = crossing.firstLine - 1;
                         line > std::max(crossing.firstLine - 6, 0); --line) {
                        if (terrain.kindAt(along, line - 1) == sim::TerrainKind::Water) {
                            CHECK(std::abs(level(along, line) - level(along, line - 1)) <= 12);
                        }
                    }
                }
            }
        }
        const std::filesystem::path folder = std::filesystem::temp_directory_path() / "kr_mapgen_bridges";
        std::filesystem::remove_all(folder);
        const std::array dirs{folder};
        const mapdoc::SaveResult saved = mapdoc::saveUnder(*result.map, {}, "bridges", dirs, editRules);
        REQUIRE(saved.status == mapdoc::SaveResult::Status::Written);
        std::string missionNote;
        const content::OriginalMapResult loaded =
            content::loadMapFile(saved.path, gameData().import.transitions, &missionRules, missionNote);
        REQUIRE(loaded.ok());
        CHECK(
            std::ranges::any_of(result.map->map.look.styles, [](std::uint8_t style) { return style != 0; }));
        CHECK(loaded.map->look.styles == result.map->map.look.styles);
        CHECK(loaded.map->look.looks == result.map->map.look.looks);
        CHECK(loaded.map->look.kindSnapshot == result.map->map.look.kindSnapshot);
        CHECK(std::ranges::equal(loaded.map->terrain.tileBases(), terrain.tileBases()));
        std::filesystem::remove_all(folder);
    }
    CHECK(bridges[0] > 0);
    CHECK(bridges[1] > 0);
    CHECK(longBridges > 0);
}

// A ford is the only dry way between the banks of its stream, and the narrowest bridge leaves the least
// room for its road; a tile shut or open in the wrong place shows only when units are sent across. The
// banks along a ford are steep ground next to water, which the passes over the shore must not flatten.
TEST_CASE("Fords and the narrowest bridges are walked from bank to bank, a ford to nowhere else",
          "[mapgen]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    constexpr std::int32_t kMargin = 3;    // tiles round a crossing that the walk may use
    constexpr std::int32_t kNarrowest = 3; // lines of the narrowest bridge
    constexpr std::int32_t kThinWidth = 2; // tiles of the narrowest ford
    const sim::PassabilityRules rules(gameData().sim.terrainKinds, gameData().sim.mapElements,
                                      gameData().sim.deposits);
    std::int32_t fords = 0;
    std::int32_t bridges = 0;
    std::int32_t narrowFords = 0;
    // Fords two tiles wide are rare, so a map known to have one comes first.
    for (std::uint64_t n = 0; n <= 12 && (fords < 3 || bridges < 3); ++n) {
        const GeneratorSettings settings{.seed = n == 0 ? 18 : n, .players = n == 0 ? 8 : 4, .teams = 2};
        CAPTURE(settings.seed, settings.players);
        const GenerateResult result = generate(settings, gameData().rules());
        REQUIRE(result.map);
        const sim::Terrain& terrain = result.map->map.terrain;
        sim::PassabilityCache cache;
        cache.rebuild(terrain, rules);
        for (const Border& border : result.plan.borders) {
            for (const Opening& opening : border.openings) {
                const Crossing& crossing = opening.crossing;
                const bool ford = !crossing.bridge;
                if (crossing.water == 0 || (!ford && crossing.lastLine - crossing.firstLine != kNarrowest)) {
                    continue;
                }
                ++(ford ? fords : bridges);
                CAPTURE(ford, crossing.northSouth, crossing.firstLine, crossing.from, crossing.to);
                const auto tile = [&](std::int32_t line, std::int32_t along) {
                    return crossing.northSouth ? sim::TilePos{line, along} : sim::TilePos{along, line};
                };
                const sim::TilePos low = tile(crossing.firstLine - kMargin, crossing.from - 1 - kMargin);
                const sim::TilePos high = tile(crossing.lastLine - 1 + kMargin, crossing.to + kMargin);
                // The tiles over the water, and one more to each side, where the rounded ends of the
                // stream may leave dry ground that is walked as part of a ford.
                const auto deck = [&](sim::TilePos at) {
                    const std::int32_t line = crossing.northSouth ? at.x : at.y;
                    const std::int32_t along = crossing.northSouth ? at.y : at.x;
                    return line >= crossing.firstLine - 1 && line <= crossing.lastLine &&
                           along >= crossing.from && along < crossing.to;
                };
                // The tiles walked to from `start` within the window.
                const auto walked = [&](sim::TilePos start, bool overDeck) {
                    std::vector<sim::TilePos> found{start};
                    for (std::size_t next = 0; next < found.size(); ++next) {
                        const sim::TilePos here = found[next];
                        for (std::int32_t dy = -1; dy <= 1; ++dy) {
                            for (std::int32_t dx = -1; dx <= 1; ++dx) {
                                const sim::TilePos to{here.x + dx, here.y + dy};
                                if (to.x < low.x || to.y < low.y || to.x > high.x || to.y > high.y ||
                                    !terrain.containsTile(to.x, to.y) || (!overDeck && deck(to)) ||
                                    !cache.passable(to.x, to.y, sim::Passability::Walk) ||
                                    !cache.canStepDiagonal(here, to) ||
                                    std::ranges::find(found, to) != found.end()) {
                                    continue;
                                }
                                found.push_back(to);
                            }
                        }
                    }
                    return found;
                };
                const auto holds = [](const std::vector<sim::TilePos>& tiles, sim::TilePos at) {
                    return std::ranges::find(tiles, at) != tiles.end();
                };
                const sim::TilePos near = tile(crossing.firstLine, crossing.from - 1);
                const sim::TilePos far = tile(crossing.firstLine, crossing.to);
                REQUIRE(cache.passable(near.x, near.y, sim::Passability::Walk));
                REQUIRE(cache.passable(far.x, far.y, sim::Passability::Walk));
                CHECK(holds(walked(near, true), far));
                if (!ford) {
                    continue;
                }
                const auto height = [&](std::int32_t line, std::int32_t along) {
                    const sim::TilePos at = tile(line, along);
                    return std::int32_t{terrain.heightAt(at.x, at.y)};
                };
                const std::int32_t track = (crossing.firstLine + crossing.lastLine) / 2;
                // Banks stand beside the water of a wide ford, and nowhere else.
                const bool thin = crossing.lastLine - crossing.firstLine == kThinWidth;
                narrowFords += thin ? 1 : 0;
                for (const auto [bank, outside] : {std::pair{crossing.firstLine, crossing.firstLine - 1},
                                                   std::pair{crossing.lastLine, crossing.lastLine + 1}}) {
                    const auto wet = [&](std::int32_t along) {
                        const sim::TilePos at = tile(outside, along);
                        return terrain.kindAt(at.x, at.y) == sim::TerrainKind::Water;
                    };
                    // Beyond its ends the ground keeps its own shape.
                    for (std::int32_t along = crossing.from; along <= crossing.to; ++along) {
                        CAPTURE(thin, bank, along);
                        const std::int32_t up = height(bank, along) - height(track, along);
                        if (thin || !wet(along)) {
                            CHECK(up <= 6);
                        } else if (wet(along - 1) && wet(along + 1)) {
                            CHECK(up >= 13);
                        }
                    }
                }
                for (std::int32_t along = crossing.from; along < crossing.to; ++along) {
                    for (std::int32_t line = crossing.firstLine; line < crossing.lastLine; ++line) {
                        const sim::TilePos on = tile(line, along);
                        CHECK(cache.passable(on.x, on.y, sim::Passability::Walk));
                    }
                }
                // The water at the foot of a bank is not drawn up towards it.
                for (std::int32_t along = crossing.from + 1; along < crossing.to; ++along) {
                    for (const auto [beside, beyond] :
                         {std::pair{crossing.firstLine - 1, crossing.firstLine - 2},
                          std::pair{crossing.lastLine + 1, crossing.lastLine + 2}}) {
                        const sim::TilePos inner = tile(beside, along);
                        const sim::TilePos outer = tile(beyond, along);
                        if (terrain.kindAt(inner.x, inner.y) == sim::TerrainKind::Water &&
                            terrain.kindAt(outer.x, outer.y) == sim::TerrainKind::Water) {
                            CAPTURE(along, beside);
                            CHECK(height(beside, along) - height(beyond, along) <= 5);
                        }
                    }
                }
                const std::vector<sim::TilePos> ofNear = walked(near, false);
                const std::vector<sim::TilePos> ofFar = walked(far, false);
                CHECK_FALSE(holds(ofNear, far));
                // Whatever is stepped to off the ford belongs to one of its two banks, or is a scrap of dry
                // ground at the water's edge that leads nowhere.
                constexpr std::size_t kScrap = 24; // tiles
                const auto leadsNowhere = [&](sim::TilePos start) {
                    std::vector<sim::TilePos> found{start};
                    for (std::size_t next = 0; next < found.size() && found.size() <= kScrap; ++next) {
                        const sim::TilePos here = found[next];
                        for (std::int32_t dy = -1; dy <= 1; ++dy) {
                            for (std::int32_t dx = -1; dx <= 1; ++dx) {
                                const sim::TilePos to{here.x + dx, here.y + dy};
                                if (terrain.containsTile(to.x, to.y) && !deck(to) &&
                                    cache.passable(to.x, to.y, sim::Passability::Walk) &&
                                    cache.canStepDiagonal(here, to) && !holds(found, to)) {
                                    found.push_back(to);
                                }
                            }
                        }
                    }
                    return found.size() <= kScrap;
                };
                for (const sim::TilePos on : walked(near, true)) {
                    if (!deck(on)) {
                        continue;
                    }
                    for (std::int32_t dy = -1; dy <= 1; ++dy) {
                        for (std::int32_t dx = -1; dx <= 1; ++dx) {
                            const sim::TilePos off{on.x + dx, on.y + dy};
                            if (terrain.containsTile(off.x, off.y) && !deck(off) &&
                                cache.passable(off.x, off.y, sim::Passability::Walk) &&
                                cache.canStepDiagonal(on, off)) {
                                CAPTURE(off.x, off.y);
                                CHECK((holds(ofNear, off) || holds(ofFar, off) || leadsNowhere(off)));
                            }
                        }
                    }
                }
            }
        }
    }
    CHECK(fords > narrowFords);
    CHECK(narrowFords > 0);
    CHECK(bridges > 0);
}

// A lone vertex or two of water away from any river or pond is drawn as a dark hole in the ground, too
// small to be noticed by any other check.
TEST_CASE("No water is left as a puddle of one or two vertices", "[mapgen]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    for (const GeneratorSettings& settings :
         {GeneratorSettings{.seed = 9, .players = 4, .teams = 2, .size = 141}, kMixedSettings[0],
          kMixedSettings[1], kMixedSettings[2], kMixedSettings[3]}) {
        CAPTURE(settings.seed, settings.players);
        const GenerateResult result = generate(settings, gameData().rules());
        REQUIRE(result.map);
        const sim::Terrain& terrain = result.map->map.terrain;
        const std::int32_t width = terrain.width() + 1;
        const std::int32_t height = terrain.height() + 1;
        std::vector<std::uint8_t> seen(static_cast<std::size_t>(width * height), 0);
        for (std::int32_t start = 0; start < width * height; ++start) {
            if (seen[static_cast<std::size_t>(start)] != 0 ||
                terrain.kindAt(start % width, start / width) != sim::TerrainKind::Water) {
                continue;
            }
            std::vector<std::int32_t> body{start};
            seen[static_cast<std::size_t>(start)] = 1;
            for (std::size_t next = 0; next < body.size(); ++next) {
                const std::int32_t x = body[next] % width;
                const std::int32_t y = body[next] / width;
                for (const auto [dx, dy] :
                     {std::pair{1, 0}, std::pair{-1, 0}, std::pair{0, 1}, std::pair{0, -1}}) {
                    const std::int32_t nx = x + dx;
                    const std::int32_t ny = y + dy;
                    if (nx < 0 || ny < 0 || nx >= width || ny >= height ||
                        seen[static_cast<std::size_t>(ny * width + nx)] != 0 ||
                        terrain.kindAt(nx, ny) != sim::TerrainKind::Water) {
                        continue;
                    }
                    seen[static_cast<std::size_t>(ny * width + nx)] = 1;
                    body.push_back(ny * width + nx);
                }
            }
            CAPTURE(start % width, start / width);
            CHECK(body.size() > 2);
        }
    }
}

TEST_CASE("Tiles have their transitions, woods one tree family, and trees stand clear of water and rock",
          "[mapgen]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const sim::TreeRules& trees = gameData().sim.treeRules;
    for (const GeneratorSettings& settings :
         {GeneratorSettings{.seed = 1, .players = 2}, GeneratorSettings{.seed = 2, .players = 4, .teams = 2},
          GeneratorSettings{.seed = 3, .players = 8, .teams = 2},
          GeneratorSettings{.seed = 5, .players = 6}}) {
        CAPTURE(settings.players);
        const GenerateResult result = generate(settings, gameData().rules());
        REQUIRE(result.map);
        const sim::Terrain& terrain = result.map->map.terrain;
        const auto corners = [&](std::int32_t x, std::int32_t y) {
            return std::array{static_cast<std::uint8_t>(terrain.kindAt(x, y)),
                              static_cast<std::uint8_t>(terrain.kindAt(x + 1, y)),
                              static_cast<std::uint8_t>(terrain.kindAt(x + 1, y + 1)),
                              static_cast<std::uint8_t>(terrain.kindAt(x, y + 1))};
        };
        std::int32_t three = 0;
        std::int32_t unpaired = 0;
        std::int32_t mixed = 0;
        std::int32_t standing = 0; // trees drawn in water, on a shore or in rock
        for (std::int32_t y = 0; y < terrain.height(); ++y) {
            for (std::int32_t x = 0; x < terrain.width(); ++x) {
                auto kinds = corners(x, y);
                std::ranges::sort(kinds);
                const auto count = std::distance(kinds.begin(), std::ranges::unique(kinds).begin());
                // A bridge's tiles carry their own pictures; transitions are between corner kinds.
                const auto& looks = result.map->map.look.looks;
                const auto i = static_cast<std::size_t>(y * terrain.width() + x);
                if (looks.empty() || looks[i].baseTile == data::kNoSavedLook) {
                    // Where two mountains of different rock meet on soft ground, the tile shows all three.
                    std::array<bool, 3> rocks{}; // by metal: stone, iron, gold
                    for (auto kind = kinds.begin(); kind != kinds.begin() + count; ++kind) {
                        using enum sim::TerrainKind;
                        const auto is = static_cast<sim::TerrainKind>(*kind);
                        rocks[0] = rocks[0] || is == Stone;
                        rocks[1] = rocks[1] || is == IronMount || is == Iron;
                        rocks[2] = rocks[2] || is == GoldMount || is == Gold;
                    }
                    const bool meeting = count == 3 && std::ranges::count(rocks, true) == 2 &&
                                         std::find(kinds.begin(), kinds.begin() + count,
                                                   static_cast<std::uint8_t>(sim::TerrainKind::Water)) ==
                                             kinds.begin() + count;
                    three += count > 2 && !meeting ? 1 : 0;
                    unpaired +=
                        count == 2 && gameData().import.transitions.findCombo(kinds[0], kinds[1]) == nullptr
                            ? 1
                            : 0;
                }
                if (trees.startAge(terrain.objectAt(x, y)) == 0) {
                    continue;
                }
                // A tree is drawn standing on the top left vertex of its tile, where four tiles meet.
                bool clear = true;
                for (std::int32_t vy = std::max(y - 1, 0); vy <= y + 1; ++vy) {
                    for (std::int32_t vx = std::max(x - 1, 0); vx <= x + 1; ++vx) {
                        using enum sim::TerrainKind;
                        const sim::TerrainKind kind = terrain.kindAt(vx, vy);
                        clear = clear && kind != Water && kind != CoastSand && kind != Stone &&
                                kind != IronMount && kind != GoldMount && kind != Iron && kind != Gold;
                    }
                }
                standing += clear ? 0 : 1;
                // Trees this close read as one wood.
                for (std::int32_t ny = y; ny <= std::min(y + 3, terrain.height() - 1); ++ny) {
                    for (std::int32_t nx = std::max(x - 3, 0); nx <= std::min(x + 3, terrain.width() - 1);
                         ++nx) {
                        if (trees.startAge(terrain.objectAt(nx, ny)) != 0 &&
                            trees.treeTypeOf(corners(x, y)) != trees.treeTypeOf(corners(nx, ny))) {
                            ++mixed;
                        }
                    }
                }
            }
        }
        CHECK(three == 0);
        CHECK(unpaired == 0);
        CHECK(mixed == 0);
        CHECK(standing == 0);
    }
}

TEST_CASE("Nearly every seed gives an accepted map", "[mapgen][slow]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    struct Case {
        std::int32_t players;
        std::int32_t size; // 0: recommended
    };
    constexpr std::int32_t kSeeds = 6;
    std::int32_t accepted = 0;
    std::int32_t runs = 0;
    std::string failed;
    for (const Case& wanted :
         {Case{2, 0}, Case{3, 0}, Case{4, 0}, Case{5, 0}, Case{6, 0}, Case{7, 0}, Case{8, 0}, Case{9, 0},
          Case{10, 0}, Case{11, 0}, Case{12, 0}, Case{2, 192}, Case{4, 256}, Case{8, 256}}) {
        std::int32_t ofCase = 0;
        for (std::int32_t seed = 0; seed < kSeeds; ++seed) {
            // Free for all and two teams by turns.
            const GeneratorSettings settings{.seed =
                                                 static_cast<std::uint64_t>(500 + wanted.players * 10 + seed),
                                             .players = wanted.players,
                                             .teams = wanted.players > 2 && seed % 2 == 1 ? 2 : 0,
                                             .size = wanted.size};
            const GenerateResult result = generate(settings, gameData().rules());
            ofCase += result.accepted ? 1 : 0;
            for (const std::string& failure : result.report.failures) {
                failed += "\n" + std::to_string(wanted.players) + " players, seed " +
                          std::to_string(settings.seed) + ": " + failure;
            }
        }
        CAPTURE(wanted.players, wanted.size, failed);
        CHECK(ofCase >= kSeeds - 2);
        accepted += ofCase;
        runs += kSeeds;
    }
    WARN("accepted " << accepted << " of " << runs << failed);
    // Over hundreds of seeds about 99 in 100 are accepted; the floor leaves room for the few seeds here to be
    // unluckier than that.
    CHECK(accepted * 100 >= runs * 92);
}

namespace {

    // Per start, the stone tiles within its reach that stonemasons can spend, digging on for as long as
    // any stone opens up, each tile from the walkable tile south of it.
    std::vector<std::int32_t> quarriedStone(const GenerateResult& result) {
        const sim::PassabilityRules rules(gameData().sim.terrainKinds, gameData().sim.mapElements,
                                          gameData().sim.deposits);
        sim::Terrain start = result.map->map.terrain;
        sim::deriveGround(start, rules);
        sim::TerrainState state(start, rules);
        const sim::Terrain& terrain = state.terrain();
        const auto holdsStone = [&](sim::TilePos at) {
            const auto deposit = sim::decodeDeposit(terrain.depositAt(at.x, at.y));
            return deposit && deposit->resource == data::DepositResource::Stone && !deposit->exhausted;
        };
        std::vector<sim::TilePos> stones;
        for (std::int32_t y = 0; y + 1 < terrain.height(); ++y) {
            for (std::int32_t x = 0; x < terrain.width(); ++x) {
                if (holdsStone({x, y})) {
                    stones.push_back({x, y});
                }
            }
        }

        bool dug = true;
        while (dug) {
            dug = false;
            sim::PassabilityCache cache;
            cache.rebuild(terrain, rules);
            std::vector<sim::AreaId> homes;
            for (const Point& home : result.plan.homes) {
                homes.push_back(cache.walkConnectAt(home.x / kSub, home.y / kSub, sim::Passability::Walk));
            }
            for (const sim::TilePos at : stones) {
                const auto stand = cache.walkConnectAt(at.x, at.y + 1, sim::Passability::Walk);
                if (holdsStone(at) && stand != sim::kNoArea &&
                    std::ranges::find(homes, stand) != homes.end()) {
                    dug = sim::digStone(state, at) || dug;
                    state.clearJournals();
                }
            }
        }

        std::vector<std::int32_t> quarried;
        for (const Point& home : result.plan.homes) {
            quarried.push_back(static_cast<std::int32_t>(std::ranges::count_if(stones, [&](sim::TilePos at) {
                const std::int32_t dx = at.x - home.x / kSub;
                const std::int32_t dy = at.y - home.y / kSub;
                return dx * dx + dy * dy <= kStoneReach * kStoneReach && !holdsStone(at);
            })));
        }
        return quarried;
    }

}

// A start's stone is only worth what stonemasons can get at: an outcrop with a ragged south edge, a
// mountain below it or a hill too steep to stand under would leave part of it in the ground for good.
TEST_CASE("Every start can quarry its stone", "[mapgen]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const std::int32_t stone = gameData().numbers.deposits[0].tiles;
    for (const GeneratorSettings& settings :
         {GeneratorSettings{.seed = 11, .players = 4, .teams = 2}, kMixedSettings[1]}) {
        const GenerateResult result = generate(settings, gameData().rules());
        REQUIRE(result.map);
        const std::vector<std::int32_t> quarried = quarriedStone(result);
        for (std::size_t p = 0; p < quarried.size(); ++p) {
            CAPTURE(settings.seed, p);
            CHECK(quarried[p] >= stone * 9 / 10);
        }
    }
}
TEST_CASE("Generated maps meet the conditions of play and take mines on their feet", "[mapgen]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const auto& types = gameData().sim.houseTypes.types;
    for (const GeneratorSettings& settings : kMixedSettings) {
        CAPTURE(settings.players);
        const GenerateResult result = generate(settings, gameData().rules());
        for (const std::string& failure : result.report.failures) {
            UNSCOPED_INFO(failure);
        }
        CHECK(result.accepted);
        REQUIRE(result.map);

        core::Logger& log = content::testing::testLogger();
        const mapdoc::DisplayWorld display(*result.map, gameData().sim, log);
        const sim::BuildQueryInputs inputs;
        for (const std::string_view key : {"iron_mine", "gold_mine"}) {
            const auto type = std::ranges::find(types, key, &data::HouseTypeDefinition::key);
            REQUIRE(type != types.end());
            for (std::size_t p = 0; p < result.plan.homes.size(); ++p) {
                CAPTURE(key, p);
                const std::int32_t hx = result.plan.homes[p].x / kSub;
                const std::int32_t hy = result.plan.homes[p].y / kSub;
                std::int32_t legal = 0;
                for (std::int32_t y = hy - 45; y <= hy + 45; ++y) {
                    for (std::int32_t x = hx - 45; x <= hx + 45; ++x) {
                        legal += sim::checkHousePlan(display.world(), inputs, static_cast<std::uint8_t>(p),
                                                     type->id, x, y)
                                         .valid
                                     ? 1
                                     : 0;
                    }
                }
                // Three mines with a gap between them need at least this many places.
                CHECK(legal >= 3);

                // No place within reach takes a mine that would stand idle: barren rock beside grass offers
                // one unless its foot is broken.
                const data::OreArea area = *gameData().sim.houseEconomy[type->id].oreArea;
                const sim::Terrain& terrain = result.map->map.terrain;
                std::int32_t idle = 0;
                for (std::int32_t y = hy - 45; y <= hy + 45; ++y) {
                    for (std::int32_t x = hx - 45; x <= hx + 45; ++x) {
                        if (!sim::checkHousePlan(display.world(), inputs, static_cast<std::uint8_t>(p),
                                                 type->id, x, y)
                                 .valid) {
                            continue;
                        }
                        const data::FootprintTile below = data::tileBelowEntrance(*type, x, y);
                        bool ore = false;
                        for (std::int32_t oy = below.y - area.top; oy <= below.y + area.bottom; ++oy) {
                            for (std::int32_t ox = below.x - area.left; ox <= below.x + area.right; ++ox) {
                                if (terrain.containsTile(ox, oy)) {
                                    const auto deposit = sim::decodeDeposit(terrain.depositAt(ox, oy));
                                    ore = ore || (deposit && deposit->resource == area.ore);
                                }
                            }
                        }
                        idle += ore ? 0 : 1;
                    }
                }
                CHECK(idle == 0);
            }
        }
    }
}

TEST_CASE("Homes stand off the main feature, which keeps them reachable and enemies apart", "[mapgen]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    std::array<bool, 2> met{}; // by material
    for (std::uint64_t seed = 1; seed <= 6 && !(met[0] && met[1]); ++seed) {
        CAPTURE(seed);
        const GenerateResult result = generate({.seed = seed, .players = 4, .teams = 2}, gameData().rules());
        const Plan& plan = result.plan;
        const Element& element = plan.sketch.element;
        if (element.area.empty()) {
            continue;
        }
        met[static_cast<std::size_t>(element.material)] = true;
        // Acceptance holds that every player walks to every other and no enemy past a closed opening.
        CHECK(result.accepted);
        for (const Point& home : plan.homes) {
            const std::int32_t i = home.y / kSub * (plan.size + 1) + home.x / kSub;
            CHECK(element.area[static_cast<std::size_t>(i)] == 0);
        }
        for (const Border& border : plan.borders) {
            CHECK(plan.regions[static_cast<std::size_t>(border.regionA)].kind != RegionKind::Element);
            CHECK(plan.regions[static_cast<std::size_t>(border.regionB)].kind != RegionKind::Element);
        }
        const GenerateResult again = generate({.seed = seed, .players = 4, .teams = 2}, gameData().rules());
        CHECK(again.plan.homes == plan.homes);
        CHECK(again.plan.sketch.element.area == element.area);
        CHECK(again.plan.regionOf == plan.regionOf);
    }
    CHECK(met[0]);
    CHECK(met[1]);
}

// Water that tops the ground beside it stands over its bank like a dike, with a ditch behind it.
TEST_CASE("Water never stands above the land beside it", "[mapgen]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    for (const GeneratorSettings& settings : kMixedSettings) {
        CAPTURE(settings.players);
        const GenerateResult result = generate(settings, gameData().rules());
        REQUIRE(result.map);
        const sim::Terrain& terrain = result.map->map.terrain;
        std::int32_t over = 0;
        for (std::int32_t y = 0; y <= terrain.height(); ++y) {
            for (std::int32_t x = 0; x <= terrain.width(); ++x) {
                if (terrain.kindAt(x, y) != sim::TerrainKind::Water) {
                    continue;
                }
                for (std::int32_t ny = std::max(y - 1, 0); ny <= std::min(y + 1, terrain.height()); ++ny) {
                    for (std::int32_t nx = std::max(x - 1, 0); nx <= std::min(x + 1, terrain.width()); ++nx) {
                        over += terrain.kindAt(nx, ny) != sim::TerrainKind::Water &&
                                        terrain.heightAt(nx, ny) < terrain.heightAt(x, y)
                                    ? 1
                                    : 0;
                    }
                }
            }
        }
        CHECK(over == 0);
    }
}

// The tile set has no whole picture for water on facing corners, so such a tile is drawn cut.
TEST_CASE("No tile has water on two facing corners alone", "[mapgen]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    for (const GeneratorSettings& settings : kMixedSettings) {
        CAPTURE(settings.players);
        const GenerateResult result = generate(settings, gameData().rules());
        REQUIRE(result.map);
        const sim::Terrain& terrain = result.map->map.terrain;
        const auto wet = [&](std::int32_t x, std::int32_t y) {
            return terrain.kindAt(x, y) == sim::TerrainKind::Water;
        };
        std::int32_t cut = 0;
        for (std::int32_t y = 0; y < terrain.height(); ++y) {
            for (std::int32_t x = 0; x < terrain.width(); ++x) {
                cut += wet(x, y) == wet(x + 1, y + 1) && wet(x + 1, y) == wet(x, y + 1) &&
                               wet(x, y) != wet(x + 1, y)
                           ? 1
                           : 0;
            }
        }
        CHECK(cut == 0);
    }
}
