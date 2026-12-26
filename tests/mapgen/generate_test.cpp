#include "game_packs.hpp"

#include <kr/content/kr_map.hpp>
#include <kr/content/match_assembly.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/mapdoc/editor_document.hpp>
#include <kr/mapdoc/map_file.hpp>
#include <kr/mapdoc/new_map.hpp>
#include <kr/mapgen/generate.hpp>

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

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
    for (std::int32_t players = kMinPlayers; players <= kMaxPlayers; ++players) {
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
            }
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
