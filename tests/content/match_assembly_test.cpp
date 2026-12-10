// assembleMatch: the one way the command line, the menu and the tests turn a request into a match.
#include "scenario_support.hpp"
#include "test_logger.hpp"

#include <kr/ai/classic_controller.hpp>
#include <kr/content/controller_set.hpp>
#include <kr/content/match_assembly.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <vector>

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
    const auto first =
        kr::content::assembleMatch(request, data->sim, data->import, kr::content::testing::testLogger());
    const auto second =
        kr::content::assembleMatch(request, data->sim, data->import, kr::content::testing::testLogger());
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
    const auto assembled =
        kr::content::assembleMatch(request, data->sim, data->import, kr::content::testing::testLogger());
    INFO(assembled.error);
    REQUIRE(assembled.ok());

    // The loading path of mission_determinism_test.cpp.
    const kr::content::MissionTerrainRules rules = kr::content::makeMissionRules(data->sim, data->import);
    std::string note;
    auto loaded = kr::content::loadMapFile(tsk04Path(), data->import.transitions, &rules, note);
    REQUIRE(loaded.ok());
    REQUIRE(note.empty());
    const kr::sim::World expected =
        kr::content::buildWorld(*loaded.map, data->sim, kSeed, kr::content::testing::testLogger());

    CHECK(stateHash(assembled.setup->world) == stateHash(expected));
    CHECK(assembled.setup->localHand == 0);
    CHECK(assembled.setup->mapName == "TSK04");
    CHECK(assembled.setup->playerColors == loaded.map->playerColors);
}

// ADR-0030 S1a, TSK01's script: hands 1-4 are SET_AI_PLAYER; hand 2 lists ten SET_AI_DEFENSE lines, the
// first `55 24 3 1 5 0`, and TROUP_PARAM 1 12 4.
TEST_CASE("a campaign mission's computer hands are Ai with their AI setups", "[content][match][ai]") {
    const auto* data = scenarioData();
    if (data == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    MatchRequest request;
    request.mapPath = fs::path(std::getenv("KR_KAM_REMAKE_DIR")) / "Campaigns" / "The Shattered Kingdom" /
                      "TSK01" / "TSK01.map";
    request.seed = kSeed;
    const auto assembled =
        kr::content::assembleMatch(request, data->sim, data->import, kr::content::testing::testLogger());
    INFO(assembled.error);
    REQUIRE(assembled.ok());
    const kr::content::MatchSetup& setup = *assembled.setup;
    CHECK(setup.localHand == 0);
    for (std::uint8_t hand = 0; hand < 6; ++hand) {
        const bool ai = hand >= 1 && hand <= 4;
        CHECK(setup.aiSetups[hand].has_value() == ai);
        CHECK((setup.world.handController(hand) == kr::sim::HandController::Ai) == ai);
        CHECK(setup.world.fog().knowsAll(hand) == ai); // ADR-0030 "Fog": the AI never consults fog
    }
    REQUIRE(setup.aiSetups[2].has_value());
    const kr::data::AiSetup& hand2 = *setup.aiSetups[2];
    CHECK(hand2.startX == 82);
    CHECK(hand2.startY == 21);
    CHECK(hand2.troops[1] == kr::data::AiTroopParams{.groupSize = 12, .unitsPerRow = 4});
    REQUIRE(hand2.defence.size() == 10);
    CHECK(hand2.defence.front() ==
          kr::data::AiDefencePosition{.x = 55,
                                      .y = 24,
                                      .direction = 3,
                                      .groupType = kr::data::UnitGroupType::AntiHorse,
                                      .radius = 5,
                                      .backLine = false});
    CHECK(hand2.defence.back().backLine);

    // The local choice wins: --hand on a computer hand makes it human, with a warning.
    request.hand = 2;
    const auto chosen =
        kr::content::assembleMatch(request, data->sim, data->import, kr::content::testing::testLogger());
    REQUIRE(chosen.ok());
    CHECK(chosen.setup->localHand == 2);
    CHECK_FALSE(chosen.setup->aiSetups[2].has_value());
    CHECK(chosen.setup->world.handController(2) == kr::sim::HandController::Human);
    CHECK(std::ranges::any_of(chosen.setup->notes, [](const std::string& note) {
        return note.find("--hand 2") != std::string::npos;
    }));
}

// ADR-0030 S1a-3, TSK19: the computer hands' first cycles send idle groups to their defence positions as
// Ai walk orders; the position map survives a state round trip, and the same seed gives the same world.
TEST_CASE("a campaign mission's AI hands walk idle groups to their defence positions",
          "[content][match][ai]") {
    const auto* data = scenarioData();
    if (data == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    MatchRequest request;
    request.mapPath = fs::path(std::getenv("KR_KAM_REMAKE_DIR")) / "Campaigns" / "The Shattered Kingdom" /
                      "TSK19" / "TSK19.map";
    request.seed = kSeed;
    const auto run = [&](kr::content::ControllerSet& controllers) {
        auto assembled =
            kr::content::assembleMatch(request, data->sim, data->import, kr::content::testing::testLogger());
        INFO(assembled.error);
        REQUIRE(assembled.ok());
        controllers = std::make_shared<std::vector<kr::ai::Assignment>>(
            kr::content::makeControllers(assembled.setup->aiSetups, data->sim.aiTactics));
        REQUIRE_FALSE(controllers->empty());
        kr::sim::World world = std::move(assembled.setup->world);
        const kr::content::CommandSource source = kr::content::controllerSource(controllers);
        for (int tick = 0; tick < 2 * 27; ++tick) {
            source(world);
            world.tick();
        }
        return world;
    };
    kr::content::ControllerSet controllers;
    const kr::sim::World world = run(controllers);

    int aiWalks = 0;
    world.groups().forEachAlive([&](kr::sim::EntityId<kr::sim::Group>, const kr::sim::Group& group) {
        aiWalks += group.orderKind == kr::sim::GroupOrderKind::Ai ? 1 : 0;
    });
    CHECK(aiWalks > 0);

    bool held = false;
    for (const kr::ai::Assignment& assignment : *controllers) {
        const auto& controller = static_cast<const kr::ai::ClassicController&>(*assignment.controller);
        held = held || std::ranges::any_of(controller.positionGroups(), [](auto id) { return !id.empty(); });
        const auto restored =
            kr::ai::restoreController(kr::ai::classicControllerFactory(data->sim.aiTactics),
                                      controller.kind(), controller.setupVersion(), controller.saveSetup(),
                                      controller.kind(), controller.stateVersion(), controller.saveState());
        REQUIRE(restored);
        CHECK(static_cast<const kr::ai::ClassicController&>(*restored).positionGroups() ==
              controller.positionGroups());
    }
    CHECK(held);

    kr::content::ControllerSet again;
    CHECK(stateHash(run(again)) == stateHash(world));
}

TEST_CASE("a map path that cannot be read is an error naming it", "[content][match]") {
    const auto* data = scenarioData();
    if (data == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    MatchRequest request;
    request.mapPath = fs::path("no_such_dir") / "missing.map";
    const auto assembled =
        kr::content::assembleMatch(request, data->sim, data->import, kr::content::testing::testLogger());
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

// ADR-0031 E2: loadMapFile reads <eventsDir>/<campaign>/<map>.events.json. The file is written here in the
// shape of TSK04's import output (one `time >= 10` event messaging hand 0, text 0); the first tick it holds
// is 10 (mission-script-timing.md Q1).
TEST_CASE("a campaign mission's events file reaches its world and fires in tick 10", "[content][match]") {
    const auto* data = scenarioData();
    if (data == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const fs::path eventsDir = fs::temp_directory_path() / "kr_events_e2_test";
    fs::create_directories(eventsDir / "The Shattered Kingdom");
    kr::data::MissionEvents file;
    file.events.push_back({.when = kr::data::makeTimeCondition(kr::data::EventOp::AtLeast, 10),
                           .actions = {kr::data::MessageAction{.hand = 0, .text = 0}},
                           .on = std::nullopt});
    {
        std::ofstream out(eventsDir / "The Shattered Kingdom" / "TSK04.events.json");
        out << kr::data::writeMissionEvents(file);
    }
    kr::content::MissionTerrainRules rules = kr::content::makeMissionRules(data->sim, data->import);
    rules.eventsDir = eventsDir;
    std::string note;
    auto loaded = kr::content::loadMapFile(tsk04Path(), data->import.transitions, &rules, note);
    fs::remove_all(eventsDir);
    REQUIRE(loaded.ok());
    REQUIRE(loaded.map->events.events.size() == 1);
    kr::sim::World world =
        kr::content::buildWorld(*loaded.map, data->sim, kSeed, kr::content::testing::testLogger());
    for (int tick = 0; tick < 9; ++tick) {
        world.tick();
    }
    CHECK(world.messageLog(0).empty());
    world.tick();
    REQUIRE(world.messageLog(0).size() == 1);
    CHECK(world.messageLog(0).front().tick == 10);
    CHECK(world.messageLog(0).front().text == 0);
}

// ADR-0031 E4: an events file is made from the same mission, so a group tile no group stands on is a load
// error, not a walk that silently does nothing (mission-events.md "References").
TEST_CASE("an events file naming a group tile without a group fails the load", "[content][match]") {
    const auto* data = scenarioData();
    if (data == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const fs::path eventsDir = fs::temp_directory_path() / "kr_events_e4_test";
    fs::create_directories(eventsDir / "The Shattered Kingdom");
    kr::data::MissionEvents file;
    file.events.push_back({.when = kr::data::makeTimeCondition(kr::data::EventOp::AtLeast, 10),
                           .actions = {kr::data::WalkAction{.group = {0, 0}, .to = {1, 1}, .facing = {}}},
                           .on = std::nullopt});
    {
        std::ofstream out(eventsDir / "The Shattered Kingdom" / "TSK04.events.json");
        out << kr::data::writeMissionEvents(file);
    }
    kr::content::MissionTerrainRules rules = kr::content::makeMissionRules(data->sim, data->import);
    rules.eventsDir = eventsDir;
    std::string note;
    const auto loaded = kr::content::loadMapFile(tsk04Path(), data->import.transitions, &rules, note);
    fs::remove_all(eventsDir);
    CHECK_FALSE(loaded.ok());
    CHECK(loaded.error.find("no group has a member on tile [0, 0]") != std::string::npos);
}

// Without unit definitions a misspelt house key in a condition still fails the load, instead of the whole
// events list being dropped later with a warning.
TEST_CASE("an events file with an unknown house key fails the load without unit definitions",
          "[content][match]") {
    const auto* data = scenarioData();
    if (data == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const fs::path eventsDir = fs::temp_directory_path() / "kr_events_nounits_test";
    fs::create_directories(eventsDir / "The Shattered Kingdom");
    {
        std::ofstream out(eventsDir / "The Shattered Kingdom" / "TSK04.events.json");
        out << R"({"version":1,"events":[{"when":{"count":{"hand":0,"houses":["no_such_house"],"op":">=","n":1}},)"
               R"("do":[{"message":{"hand":0,"text":0}}]}]})";
    }
    kr::content::MissionTerrainRules rules = kr::content::makeMissionRules(data->sim, data->import);
    rules.eventsDir = eventsDir;
    rules.units = nullptr;
    std::string note;
    const auto loaded = kr::content::loadMapFile(tsk04Path(), data->import.transitions, &rules, note);
    fs::remove_all(eventsDir);
    CHECK_FALSE(loaded.ok());
    CHECK(loaded.error.find("unknown house type 'no_such_house'") != std::string::npos);
}
