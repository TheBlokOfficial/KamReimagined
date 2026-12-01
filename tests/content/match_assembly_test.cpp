// assembleMatch: the one way the command line, the menu and the tests turn a request into a match.
#include "scenario_support.hpp"

#include <kr/content/match_assembly.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <cstdlib>
#include <filesystem>

namespace {

    namespace fs = std::filesystem;
    using kr::content::MatchRequest;
    using kr::content::testing::scenarioData;
    using kr::content::testing::stateHash;

    constexpr std::uint64_t kSeed = 20240229; // the seed of mission_determinism_test.cpp

    fs::path tsk04Path() {
        return fs::path(std::getenv("KR_KAM_REMAKE_DIR")) / "Campaigns" / "The Shattered Kingdom" / "TSK04" /
               "TSK04.map";
    }

}

TEST_CASE("the same request and seed give the same world", "[content][match]") {
    const auto* data = scenarioData();
    if (data == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const MatchRequest request{.mapPath = {},
                               .generatedWidth = 64,
                               .generatedHeight = 64,
                               .generatedSeed = 7,
                               .seed = kSeed,
                               .hand = std::nullopt,
                               .color = std::nullopt};
    const auto first = kr::content::assembleMatch(request, data->sim, data->import);
    const auto second = kr::content::assembleMatch(request, data->sim, data->import);
    INFO(first.error);
    REQUIRE(first.ok());
    REQUIRE(second.ok());
    CHECK(stateHash(first.setup->world) == stateHash(second.setup->world));
    CHECK(first.setup->localHand == 0);
    CHECK(first.setup->mapName.empty());
}

TEST_CASE("a mission request builds the world the mission loader builds", "[content][match]") {
    const auto* data = scenarioData();
    if (data == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const MatchRequest request{.mapPath = tsk04Path(),
                               .generatedWidth = 0,
                               .generatedHeight = 0,
                               .generatedSeed = 0,
                               .seed = kSeed,
                               .hand = std::nullopt,
                               .color = std::nullopt};
    const auto assembled = kr::content::assembleMatch(request, data->sim, data->import);
    INFO(assembled.error);
    REQUIRE(assembled.ok());

    // The loading path of mission_determinism_test.cpp.
    const kr::content::MissionTerrainRules rules = kr::content::makeMissionRules(data->sim, data->import);
    std::string note;
    auto loaded = kr::content::loadMapFile(tsk04Path(), data->import.transitions, &rules, note);
    REQUIRE(loaded.ok());
    REQUIRE(note.empty());
    const kr::sim::World expected = kr::content::buildWorld(*loaded.map, data->sim, kSeed);

    CHECK(stateHash(assembled.setup->world) == stateHash(expected));
    CHECK(assembled.setup->localHand == 0);
    CHECK(assembled.setup->mapName == "TSK04");
    CHECK(assembled.setup->playerColors == loaded.map->playerColors);
}

TEST_CASE("a map path that cannot be read is an error naming it", "[content][match]") {
    const auto* data = scenarioData();
    if (data == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    MatchRequest request;
    request.mapPath = fs::path("no_such_dir") / "missing.map";
    const auto assembled = kr::content::assembleMatch(request, data->sim, data->import);
    CHECK_FALSE(assembled.ok());
    CHECK(assembled.error.find("missing.map") != std::string::npos);
}

// ADR-0025 (mission goals), TSK04's script: hand 0 must keep its store/school/barracks/town hall (condition
// 3) and beat hands 1 and 2 (conditions 3 and 4); the file order is kept.
TEST_CASE("a campaign mission's ADD_GOAL and ADD_LOST_GOAL reach the map in file order", "[content][match]") {
    const auto* data = scenarioData();
    if (data == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const kr::content::MissionTerrainRules rules = kr::content::makeMissionRules(data->sim, data->import);
    std::string note;
    const auto loaded = kr::content::loadMapFile(tsk04Path(), data->import.transitions, &rules, note);
    REQUIRE(loaded.ok());
    using kr::content::MissionGoal;
    using kr::content::MissionGoalKind;
    CHECK(
        loaded.map->goals ==
        std::vector<MissionGoal>{{.hand = 0, .kind = MissionGoalKind::Survive, .condition = 3, .target = 0},
                                 {.hand = 0, .kind = MissionGoalKind::Victory, .condition = 3, .target = 1},
                                 {.hand = 0, .kind = MissionGoalKind::Victory, .condition = 3, .target = 2},
                                 {.hand = 0, .kind = MissionGoalKind::Victory, .condition = 4, .target = 1},
                                 {.hand = 0, .kind = MissionGoalKind::Victory, .condition = 4, .target = 2}});
}
