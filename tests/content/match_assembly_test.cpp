// assembleMatch: the one way the command line, the menu and the tests turn a request into a match.
#include "scenario_support.hpp"
#include "test_logger.hpp"

#include <kr/ai/classic_controller.hpp>
#include <kr/content/kr_map.hpp>
#include <kr/content/map_catalog.hpp>
#include <kr/content/match_assembly.hpp>
#include <kr/host/controller_set.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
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

// Events and tile locks have no place in the format; the maps of the Maps folder must have no events, so
// that nothing is left out of the comparison.
TEST_CASE("a Remake map converted to the own format starts the same match",
          "[content][match][kr_map][kam][slow]") {
    const auto* data = scenarioData();
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (data == nullptr || kamDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set or the packs are not built");
    }
    const kr::content::KrMapRules mapRules{.tiles = data->import.tileDefinitions,
                                           .houses = data->sim.houseTypes,
                                           .units = data->sim.unitDefinitions.types,
                                           .wares = data->sim.wares,
                                           .fieldStages = data->sim.fieldStages,
                                           .playerColors = data->import.playerColors};
    const auto missionRules = kr::content::makeMissionRules(data->sim, data->import);
    const fs::path root = fs::temp_directory_path() / "kr_match_converted";
    fs::remove_all(root);
    const auto catalog = kr::content::MapCatalog::scan(fs::path(kamDir) / "Maps", {});
    REQUIRE_FALSE(catalog.maps().empty());

    std::size_t withGoals = 0;
    for (const kr::content::MapEntry& entry : catalog.maps()) {
        INFO(entry.name);
        std::string note;
        auto loaded = kr::content::loadMapFile(entry.mapPath, data->import.transitions, &missionRules, note);
        REQUIRE(loaded.ok());
        REQUIRE(note.empty());
        CHECK(loaded.map->events.events.empty());
        loaded.map->events = {};

        kr::content::MapDocument document{.map = std::move(*loaded.map)};
        // The script's flag, which the loader leaves to assembleMatch.
        document.map.fightMode = entry.fightMode;
        document.meta.title = entry.name;
        document.meta.playableAsSp = entry.texts.playableAsSp;
        document.meta.special = entry.texts.special;
        document.meta.coop = entry.texts.coop;
        document.meta.locations.resize(kr::content::kMaxPlayers);
        const auto issues = kr::content::writeKrMap(root / entry.name, entry.name, document, mapRules);
        for (const auto& issue : issues) {
            UNSCOPED_INFO(issue.where << ": " << issue.message);
        }
        REQUIRE(issues.empty());

        MatchRequest request{.mapPath = entry.mapPath,
                             .generatedWidth = 0,
                             .generatedHeight = 0,
                             .generatedSeed = 0,
                             .seed = kSeed,
                             .hand = std::nullopt,
                             .color = std::nullopt};
        const auto original =
            kr::content::assembleMatch(request, data->sim, data->import, kr::content::testing::testLogger());
        request.mapPath = root / entry.name / (entry.name + ".krmap");
        const auto own =
            kr::content::assembleMatch(request, data->sim, data->import, kr::content::testing::testLogger());
        INFO(original.error << own.error);
        REQUIRE(original.ok());
        REQUIRE(own.ok());
        CHECK(stateHash(own.setup->world) == stateHash(original.setup->world));
        CHECK(own.setup->localHand == original.setup->localHand);
        CHECK(own.setup->mode == original.setup->mode);
        CHECK(own.setup->startTiles == original.setup->startTiles);
        CHECK(own.setup->playerColors == original.setup->playerColors);
        CHECK(own.setup->look.looks == original.setup->look.looks);
        CHECK(own.setup->look.kindSnapshot == original.setup->look.kindSnapshot);
        withGoals += entry.texts.playableAsSp && !entry.texts.special && !entry.texts.coop ? 1 : 0;

        request.slots = {{.kind = kr::content::SlotKind::Human, .location = 0}};
        CHECK_FALSE(
            kr::content::assembleMatch(request, data->sim, data->import, kr::content::testing::testLogger())
                .ok());
    }
    CHECK(withGoals > 0); // the default goals are part of what is compared
    fs::remove_all(root);
}

TEST_CASE("a mission request builds the world the mission loader builds", "[content][match]") {
    const auto* data = scenarioData();
    if (data == nullptr || std::getenv("KR_KAM_REMAKE_DIR") == nullptr) {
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
    if (data == nullptr || std::getenv("KR_KAM_REMAKE_DIR") == nullptr) {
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
    if (data == nullptr || std::getenv("KR_KAM_REMAKE_DIR") == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    MatchRequest request;
    request.mapPath = fs::path(std::getenv("KR_KAM_REMAKE_DIR")) / "Campaigns" / "The Shattered Kingdom" /
                      "TSK19" / "TSK19.map";
    request.seed = kSeed;
    const auto run = [&](kr::host::ControllerSet& controllers) {
        auto assembled =
            kr::content::assembleMatch(request, data->sim, data->import, kr::content::testing::testLogger());
        INFO(assembled.error);
        REQUIRE(assembled.ok());
        controllers = std::make_shared<std::vector<kr::ai::Assignment>>(
            kr::host::makeControllers(assembled.setup->aiSetups, data->sim.aiTactics));
        REQUIRE_FALSE(controllers->empty());
        kr::sim::World world = std::move(assembled.setup->world);
        const kr::content::CommandSource source = kr::host::controllerSource(controllers);
        for (int tick = 0; tick < 2 * 27; ++tick) {
            source(world);
            world.tick();
        }
        return world;
    };
    kr::host::ControllerSet controllers;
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

    kr::host::ControllerSet again;
    CHECK(stateHash(run(again)) == stateHash(world));
}

namespace {

    fs::path mpMapPath(const std::string& name) {
        return fs::path(std::getenv("KR_KAM_REMAKE_DIR")) / "MapsMP" / name / (name + ".map");
    }

    // The hands `hand`'s Victory goals ask about (the count node after the root Any).
    std::vector<std::uint8_t> victoryTargets(const kr::sim::World& world, std::uint8_t hand) {
        std::vector<std::uint8_t> targets;
        for (const kr::sim::Goal& goal : world.goals(hand)) {
            if (goal.kind == kr::sim::GoalKind::Victory && goal.nodes.size() > 1) {
                targets.push_back(goal.nodes[1].hand);
            }
        }
        std::ranges::sort(targets);
        return targets;
    }

    bool placed(const kr::sim::World& world, std::uint8_t hand) {
        return kr::sim::hasHousesOrUnits(world.handStats(hand));
    }

}

// Remake's MultiplayerRig on Across the Desert (6 locations, build, no script alliances): Human slots 0 and 2
// on team 1, 1 on team 2, 3 Open, 4 and 5 without a slot.
TEST_CASE("a lobby start gives allies no Victory goal on each other and none on a dropped location",
          "[content][match][lobby]") {
    const auto* data = scenarioData();
    if (data == nullptr || std::getenv("KR_KAM_REMAKE_DIR") == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    using kr::content::SlotKind;
    MatchRequest request;
    request.mapPath = mpMapPath("Across the Desert");
    request.seed = kSeed;
    request.slots = {{.kind = SlotKind::Human, .location = 0, .team = 1},
                     {.kind = SlotKind::Human, .location = 1, .team = 2},
                     {.kind = SlotKind::Human, .location = 2, .team = 1},
                     {.kind = SlotKind::Open, .location = 3, .team = 0}};
    const auto assembled =
        kr::content::assembleMatch(request, data->sim, data->import, kr::content::testing::testLogger());
    INFO(assembled.error);
    REQUIRE(assembled.ok());
    const kr::sim::World& world = assembled.setup->world;
    CHECK(assembled.setup->localHand == 0);
    for (std::uint8_t hand = 0; hand < 6; ++hand) {
        CHECK(world.handController(hand) == kr::sim::HandController::Human);
        CHECK_FALSE(assembled.setup->aiSetups[hand].has_value());
        CHECK(placed(world, hand) == (hand <= 2));
    }
    CHECK(world.alliance(0, 2) == kr::sim::Alliance::Ally);
    CHECK(world.alliance(2, 0) == kr::sim::Alliance::Ally);
    CHECK(victoryTargets(world, 0) == std::vector<std::uint8_t>{1});
    CHECK(victoryTargets(world, 2) == std::vector<std::uint8_t>{1});
    CHECK(victoryTargets(world, 1) == std::vector<std::uint8_t>{0, 2});
    for (std::uint8_t hand = 3; hand < 6; ++hand) {
        CHECK(world.goals(hand).empty());
    }

    // A slot a human cannot take is an error, not a note.
    request.slots.push_back({.kind = SlotKind::Human, .location = 6, .team = 0});
    CHECK_FALSE(
        kr::content::assembleMatch(request, data->sim, data->import, kr::content::testing::testLogger())
            .ok());
}

TEST_CASE("a lobby start gives every Human slot's hand its slot colour", "[content][match][lobby]") {
    const auto* data = scenarioData();
    if (data == nullptr || std::getenv("KR_KAM_REMAKE_DIR") == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    using kr::content::SlotKind;
    const kr::data::Rgb8 first{.r = 1, .g = 2, .b = 3};
    const kr::data::Rgb8 second{.r = 40, .g = 50, .b = 60};
    MatchRequest request;
    request.mapPath = mpMapPath("Across the Desert");
    request.seed = kSeed;
    request.slots = {{.kind = SlotKind::Human, .location = 0, .team = 1, .color = first},
                     {.kind = SlotKind::Human, .location = 2, .team = 2, .color = second},
                     {.kind = SlotKind::Human, .location = 1, .team = 2}};
    const auto assembled =
        kr::content::assembleMatch(request, data->sim, data->import, kr::content::testing::testLogger());
    INFO(assembled.error);
    REQUIRE(assembled.ok());
    CHECK(assembled.setup->playerColors[0] == first);
    CHECK(assembled.setup->playerColors[2] == second);
    CHECK(assembled.setup->playerColors[1] != first);
    CHECK(assembled.setup->playerColors[1] != second);
}

// Red Valley (fight map, preset teams 0-3 vs 4-7, hand 8 a computer-only location enemy to all): the lobby
// teams overwrite the pairs between slots, never the fixed AI's, which still plays and is a Victory target.
TEST_CASE("a lobby start keeps a fixed AI hand as the script set it", "[content][match][lobby]") {
    const auto* data = scenarioData();
    if (data == nullptr || std::getenv("KR_KAM_REMAKE_DIR") == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    using kr::content::SlotKind;
    MatchRequest request;
    request.mapPath = mpMapPath("Red Valley");
    request.seed = kSeed;
    request.hand = 4;
    request.slots = {{.kind = SlotKind::Human, .location = 0, .team = 1},
                     {.kind = SlotKind::Human, .location = 1, .team = 2},
                     {.kind = SlotKind::Human, .location = 4, .team = 1}};
    const auto assembled =
        kr::content::assembleMatch(request, data->sim, data->import, kr::content::testing::testLogger());
    INFO(assembled.error);
    REQUIRE(assembled.ok());
    const kr::sim::World& world = assembled.setup->world;
    CHECK(assembled.setup->localHand == 4);
    CHECK(assembled.setup->mode == kr::content::MissionMode::Fight);
    CHECK(world.handController(8) == kr::sim::HandController::Ai);
    CHECK(placed(world, 8));
    for (const std::uint8_t dropped : std::vector<std::uint8_t>{2, 3, 5, 6, 7}) {
        CHECK_FALSE(placed(world, dropped));
    }
    CHECK(world.alliance(0, 4) == kr::sim::Alliance::Ally);  // the script had them enemies
    CHECK(world.alliance(0, 1) == kr::sim::Alliance::Enemy); // the script had them allies
    for (const std::uint8_t hand : std::vector<std::uint8_t>{0, 1, 4}) {
        CHECK(world.alliance(hand, 8) == kr::sim::Alliance::Enemy);
        CHECK(world.alliance(8, hand) == kr::sim::Alliance::Enemy);
    }
    CHECK(victoryTargets(world, 0) == std::vector<std::uint8_t>{1, 8});
    CHECK(victoryTargets(world, 4) == std::vector<std::uint8_t>{1, 8});
    CHECK(victoryTargets(world, 8) == std::vector<std::uint8_t>{0, 1, 4});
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
    if (data == nullptr || std::getenv("KR_KAM_REMAKE_DIR") == nullptr) {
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
    if (data == nullptr || std::getenv("KR_KAM_REMAKE_DIR") == nullptr) {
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
    if (data == nullptr || std::getenv("KR_KAM_REMAKE_DIR") == nullptr) {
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
    if (data == nullptr || std::getenv("KR_KAM_REMAKE_DIR") == nullptr) {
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
