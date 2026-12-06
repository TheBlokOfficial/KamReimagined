#include "scenario_support.hpp"

#include <kr/content/save_file.hpp>
#include <kr/content/scenario.hpp>
#include <kr/sim/command_codec.hpp>
#include <kr/sim/world_save.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <variant>
#include <vector>

namespace fs = std::filesystem;

using kr::content::SaveFile;
using kr::content::SaveStatus;

namespace {

    constexpr std::uint64_t kFingerprint = 0x1234'5678'9ABC'DEF0ULL;

    fs::path tempSave(const std::string& name) {
        return fs::temp_directory_path() / ("kr_save_file_test_" + name + ".krsave");
    }

    std::vector<kr::content::CommandLogEntry> sampleLog() {
        const std::vector<kr::sim::IssuedCommand> first{{.hand = 0, .command = kr::sim::SetDeliveryMode{}}};
        const std::vector<kr::sim::IssuedCommand> second{
            {.hand = 1, .command = kr::sim::SchoolMove{.house = {}, .from = 1, .to = 2}},
            {.hand = 0, .command = kr::sim::SetWoodcutterMode{}}};
        return {{.tick = 0, .commands = kr::sim::encodeCommands(first)},
                {.tick = 17, .commands = kr::sim::encodeCommands(second)}};
    }

    // Every part present but no real world, enough for the container's own checks.
    SaveFile headlessSave() {
        SaveFile save;
        save.header.rulesFingerprint = kFingerprint;
        save.header.mapName = "Test map";
        save.session.look.looks.resize(2);
        save.session.look.kindSnapshot = {1, 2, 3};
        save.startSnapshot = {std::byte{1}, std::byte{2}};
        save.commandLog = sampleLog();
        save.world = {std::byte{3}, std::byte{4}, std::byte{5}};
        return save;
    }

    std::string fileBytes(const fs::path& path) {
        std::ifstream stream(path, std::ios::binary);
        return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    }

    void writeBytes(const fs::path& path, const std::string& bytes) {
        std::ofstream stream(path, std::ios::binary | std::ios::trunc);
        stream.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    }

}

TEST_CASE("A save round-trips its header, session, log and world", "[content][save]") {
    using kr::content::testing::stateHash;
    const kr::content::testing::ScenarioData* data = kr::content::testing::scenarioData();
    if (data == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const auto fingerprint = kr::content::rulesFingerprint(KR_ASSETS_DIR, std::getenv("KR_KAM_REMAKE_DIR"));
    REQUIRE(fingerprint.has_value());

    kr::content::Scenario scenario = kr::content::testing::loadTestScenario("feed_hungry_warrior");
    SaveFile save;
    save.startSnapshot = kr::sim::saveWorld(scenario.world);
    kr::content::ScenarioRun run(scenario);
    run.advance(50);
    save.world = kr::sim::saveWorld(scenario.world);
    save.header = {.rulesFingerprint = *fingerprint,
                   .buildId = "build 1",
                   .saveTime = 1'800'000'000,
                   .mapName = "Feed",
                   .mapPath = "maps/Feed/Feed.map",
                   .gameTicks = scenario.world.tickCount(),
                   .localHand = 2};
    save.session.playerColors[3] = {10, 20, 30};
    save.session.look = scenario.look;
    save.session.seed = scenario.world.seed();
    save.session.localHand = 2;
    save.session.lastSaveName = "autosave01";
    save.session.camera = {.centreX = 12.5F, .centreY = 7.25F, .zoom = 1.5F};
    save.session.deletedMessages = {1, 4};
    save.commandLog = sampleLog();

    const fs::path path = tempSave("round_trip");
    REQUIRE(kr::content::writeSave(path, save));

    const auto header = kr::content::readSaveHeader(path, *fingerprint);
    REQUIRE(header.status == SaveStatus::Ok);
    REQUIRE(header.header.has_value());
    CHECK(header.header->buildId == "build 1");
    CHECK(header.header->saveTime == 1'800'000'000);
    CHECK(header.header->mapName == "Feed");
    CHECK(header.header->mapPath == "maps/Feed/Feed.map");
    CHECK(header.header->gameTicks == 50);
    CHECK(header.header->localHand == 2);

    auto loaded = kr::content::loadSave(path, data->sim, *fingerprint);
    REQUIRE(loaded.status == SaveStatus::Ok);
    REQUIRE(loaded.world.has_value());
    CHECK(loaded.world->tickCount() == scenario.world.tickCount());
    CHECK(stateHash(*loaded.world) == stateHash(scenario.world));
    const kr::content::SaveSession& session = loaded.save->session;
    CHECK(session.playerColors[3] == kr::data::Rgb8{10, 20, 30});
    CHECK(session.look.looks == scenario.look.looks);
    CHECK(session.look.kindSnapshot == scenario.look.kindSnapshot);
    CHECK(session.seed == scenario.world.seed());
    CHECK(session.lastSaveName == "autosave01");
    CHECK(session.camera.centreX == 12.5F);
    CHECK(session.camera.zoom == 1.5F);
    CHECK(session.deletedMessages == std::vector<std::uint32_t>{1, 4});
    CHECK(loaded.save->commandLog == save.commandLog);
    CHECK(loaded.save->startSnapshot == save.startSnapshot);
    fs::remove(path);
}

TEST_CASE("The header keeps the build id and the mission mode", "[content][save]") {
    for (const kr::content::MissionMode mode :
         {kr::content::MissionMode::Build, kr::content::MissionMode::Fight}) {
        const fs::path path = tempSave("header_mode");
        SaveFile save = headlessSave();
        save.header.buildId = "0.0.1";
        save.header.mode = mode;
        save.session.mode = mode;
        REQUIRE(kr::content::writeSave(path, save));
        const auto header = kr::content::readSaveHeader(path, kFingerprint);
        REQUIRE(header.header.has_value());
        CHECK(header.header->buildId == "0.0.1");
        CHECK(header.header->mode == mode);
        fs::remove(path);
    }
}

TEST_CASE("A save of other rules or another world version is incompatible", "[content][save]") {
    const fs::path path = tempSave("incompatible");
    SaveFile save = headlessSave();
    REQUIRE(kr::content::writeSave(path, save));
    CHECK(kr::content::readSaveHeader(path, kFingerprint).status == SaveStatus::Ok);
    CHECK(kr::content::readSave(path, kFingerprint).status == SaveStatus::Ok);

    // The header is still there for the Load list's red row.
    const auto otherRules = kr::content::readSaveHeader(path, kFingerprint + 1);
    CHECK(otherRules.status == SaveStatus::Incompatible);
    CHECK(otherRules.header.has_value());
    CHECK(kr::content::readSave(path, kFingerprint + 1).status == SaveStatus::Incompatible);

    save.header.worldVersion = kr::sim::kWorldSaveVersion - 1;
    REQUIRE(kr::content::writeSave(path, save));
    CHECK(kr::content::readSaveHeader(path, kFingerprint).status == SaveStatus::Incompatible);
    CHECK(kr::content::readSave(path, kFingerprint).status == SaveStatus::Incompatible);
    fs::remove(path);
}

TEST_CASE("A truncated or foreign save fails cleanly", "[content][save]") {
    const fs::path path = tempSave("truncated");
    REQUIRE(kr::content::writeSave(path, headlessSave()));
    const std::string whole = fileBytes(path);
    REQUIRE(kr::content::readSave(path, kFingerprint).save->commandLog == sampleLog());

    for (const std::size_t length : {std::size_t{0}, std::size_t{5}, std::size_t{14}}) {
        writeBytes(path, whole.substr(0, length));
        CHECK(kr::content::readSaveHeader(path, kFingerprint).status == SaveStatus::Corrupt);
        CHECK(kr::content::readSave(path, kFingerprint).status == SaveStatus::Corrupt);
    }
    // Only the tail is missing: the header still lists, the save does not load.
    writeBytes(path, whole.substr(0, whole.size() - 1));
    CHECK(kr::content::readSaveHeader(path, kFingerprint).status == SaveStatus::Ok);
    CHECK(kr::content::readSave(path, kFingerprint).status == SaveStatus::Corrupt);

    std::string foreign = whole;
    foreign[0] = 'X';
    writeBytes(path, foreign);
    CHECK(kr::content::readSaveHeader(path, kFingerprint).status == SaveStatus::Corrupt);
    fs::remove(path);

    CHECK(kr::content::readSaveHeader(path, kFingerprint).status == SaveStatus::Unreadable);
}

// ADR-0030 "State": the AI controllers' parts are opaque bytes the container keeps as written.
TEST_CASE("A save round-trips its AI controller parts", "[content][save]") {
    const fs::path path = tempSave("controllers");
    SaveFile save = headlessSave();
    save.controllers = {
        {.assignment = {.hand = 2, .kind = 7, .setupVersion = 3, .setup = {std::byte{9}, std::byte{8}}},
         .state = {.kind = 7, .version = 5, .bytes = {std::byte{1}, std::byte{0}, std::byte{255}}}},
        {.assignment = {.hand = kr::sim::kMaxPlayers - 1, .kind = 1, .setupVersion = 0, .setup = {}},
         .state = {.kind = 2, .version = 0, .bytes = {}}}};
    REQUIRE(kr::content::writeSave(path, save));
    const auto read = kr::content::readSave(path, kFingerprint);
    REQUIRE(read.status == SaveStatus::Ok);
    CHECK(read.save->controllers == save.controllers);
    CHECK(read.save->world == save.world);

    save.controllers[1].assignment.hand = kr::sim::kMaxPlayers;
    REQUIRE(kr::content::writeSave(path, save));
    CHECK(kr::content::readSave(path, kFingerprint).status == SaveStatus::Corrupt);

    // A container of the version before the controller parts is not read at all.
    save.controllers.clear();
    REQUIRE(kr::content::writeSave(path, save));
    std::string bytes = fileBytes(path);
    REQUIRE(bytes[4] == static_cast<char>(kr::content::kSaveContainerVersion));
    bytes[4] = static_cast<char>(1);
    writeBytes(path, bytes);
    CHECK(kr::content::readSaveHeader(path, kFingerprint).status == SaveStatus::Incompatible);
    CHECK(kr::content::readSave(path, kFingerprint).status == SaveStatus::Incompatible);
    fs::remove(path);
}

// A campaign mission saved mid-game and loaded later must still unlock the next mission when won.
TEST_CASE("A save round-trips its campaign and mission", "[content][save]") {
    const fs::path path = tempSave("campaign");
    SaveFile save = headlessSave();
    save.session.campaignId = "TSK";
    save.session.campaignMission = 13;
    REQUIRE(kr::content::writeSave(path, save));
    const auto read = kr::content::readSave(path, kFingerprint);
    REQUIRE(read.status == SaveStatus::Ok);
    CHECK(read.save->session.campaignId == "TSK");
    CHECK(read.save->session.campaignMission == 13);

    save.session.campaignId.clear();
    save.session.campaignMission = 0;
    REQUIRE(kr::content::writeSave(path, save));
    const auto plain = kr::content::readSave(path, kFingerprint);
    REQUIRE(plain.status == SaveStatus::Ok);
    CHECK(plain.save->session.campaignId.empty());
    fs::remove(path);
}

// The message log survives a load (Remake saves it per hand): ids, tiles, read flags and the icon flash.
TEST_CASE("A save round-trips its message log", "[content][save]") {
    const fs::path path = tempSave("notices");
    SaveFile save = headlessSave();
    save.session.notices = {{.group = {.slot = 3, .generation = 7}, .tile = {12, 40}, .read = true},
                            {.group = {.slot = 0, .generation = 0}, .tile = {0, 0}, .read = false},
                            {.group = {.slot = 9, .generation = 1}, .tile = {255, 1}, .read = false}};
    save.session.noticesUnseen = true;
    REQUIRE(kr::content::writeSave(path, save));
    const auto read = kr::content::readSave(path, kFingerprint);
    REQUIRE(read.status == SaveStatus::Ok);
    CHECK(read.save->session.notices == save.session.notices);
    CHECK(read.save->session.noticesUnseen);
    CHECK(read.save->session.campaignMission == save.session.campaignMission);

    save.session.notices.clear();
    save.session.noticesUnseen = false;
    REQUIRE(kr::content::writeSave(path, save));
    const auto empty = kr::content::readSave(path, kFingerprint);
    REQUIRE(empty.status == SaveStatus::Ok);
    CHECK(empty.save->session.notices.empty());
    CHECK_FALSE(empty.save->session.noticesUnseen);

    // A save from before the message log is not read at all.
    std::string bytes = fileBytes(path);
    REQUIRE(bytes[4] == static_cast<char>(6));
    bytes[4] = static_cast<char>(5);
    writeBytes(path, bytes);
    CHECK(kr::content::readSaveHeader(path, kFingerprint).status == SaveStatus::Incompatible);
    CHECK(kr::content::readSave(path, kFingerprint).status == SaveStatus::Incompatible);
    fs::remove(path);
}

// The local hand indexes per-hand state on the first frame, so a hand past the last player is a damaged save.
TEST_CASE("A save with a local hand past the last player is corrupt", "[content][save]") {
    const fs::path path = tempSave("local_hand");
    SaveFile save = headlessSave();
    save.header.localHand = kr::sim::kMaxPlayers - 1;
    save.session.localHand = kr::sim::kMaxPlayers - 1;
    REQUIRE(kr::content::writeSave(path, save));
    CHECK(kr::content::readSave(path, kFingerprint).status == SaveStatus::Ok);

    save.header.localHand = kr::sim::kMaxPlayers;
    REQUIRE(kr::content::writeSave(path, save));
    CHECK(kr::content::readSaveHeader(path, kFingerprint).status == SaveStatus::Corrupt);
    CHECK(kr::content::readSave(path, kFingerprint).status == SaveStatus::Corrupt);

    save.header.localHand = 0;
    save.session.localHand = kr::sim::kMaxPlayers;
    REQUIRE(kr::content::writeSave(path, save));
    CHECK(kr::content::readSaveHeader(path, kFingerprint).status == SaveStatus::Ok);
    CHECK(kr::content::readSave(path, kFingerprint).status == SaveStatus::Corrupt);
    fs::remove(path);
}

// Active pause (deviation #59): orders given while no tick runs wait in the world's queue (which a save
// keeps) and are logged and applied at the first tick after the resume, as if they were given at that tick.
TEST_CASE("Orders issued during a pause run at the resume tick, in issue order", "[content][save]") {
    using kr::content::testing::stateHash;
    const kr::content::testing::ScenarioData* data = kr::content::testing::scenarioData();
    if (data == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    constexpr std::uint32_t kPauseTick = 30;
    constexpr std::uint32_t kTicks = 80;

    const auto play = [&](bool pauseFirst) {
        kr::content::Scenario scenario = kr::content::testing::loadTestScenario("build_road_work");
        kr::content::ScenarioRun run(scenario);
        std::vector<kr::content::CommandLogEntry> log;
        for (std::uint32_t i = 0; i < kPauseTick; ++i) {
            run.issueDue(scenario.world);
            kr::content::appendCommandLog(scenario.world, log);
            scenario.world.tick();
        }
        scenario.world.enqueue(0, kr::sim::SetDeliveryMode{});
        scenario.world.enqueue(0, kr::sim::SetWoodcutterMode{});
        kr::sim::World resumed = kr::content::makeRulesWorld(data->sim);
        kr::sim::World& world = pauseFirst ? resumed : scenario.world;
        if (pauseFirst) {
            // The pause: no tick runs and the log is not touched; the queue is all that holds the orders.
            REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(scenario.world), resumed) ==
                    kr::core::ReadError::None);
            REQUIRE(resumed.pendingCommands().size() == 2);
        }
        for (std::uint32_t i = kPauseTick; i < kTicks; ++i) {
            kr::content::appendCommandLog(world, log);
            world.tick();
        }
        return std::pair{stateHash(world), log};
    };

    const auto direct = play(false);
    const auto paused = play(true);
    CHECK(paused.first == direct.first);
    CHECK(paused.second == direct.second);
    const auto atResume = std::ranges::find(paused.second, kPauseTick, &kr::content::CommandLogEntry::tick);
    REQUIRE(atResume != paused.second.end());
    const auto logged = kr::sim::decodeCommands(atResume->commands);
    REQUIRE(logged.has_value());
    REQUIRE(logged->size() == 2);
    CHECK(std::holds_alternative<kr::sim::SetDeliveryMode>(logged->front().command));
}
TEST_CASE("A start snapshot and the command log replay to the same world", "[content][save]") {
    using kr::content::testing::stateHash;
    const kr::content::testing::ScenarioData* data = kr::content::testing::scenarioData();
    if (data == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const auto fingerprint = kr::content::rulesFingerprint(KR_ASSETS_DIR, std::getenv("KR_KAM_REMAKE_DIR"));
    REQUIRE(fingerprint.has_value());

    constexpr std::uint32_t kTicks = 100;
    constexpr std::uint32_t kMidTick = 50;

    kr::content::Scenario scenario = kr::content::testing::loadTestScenario("build_road_work");
    SaveFile save;
    save.header.rulesFingerprint = *fingerprint;
    save.session.look = scenario.look;
    save.startSnapshot = kr::sim::saveWorld(scenario.world); // before any order is issued

    kr::content::ScenarioRun run(scenario);
    std::uint64_t midHash = 0;
    for (std::uint32_t i = 0; i < kTicks; ++i) {
        if (i == kMidTick) {
            midHash = stateHash(scenario.world);
        }
        run.issueDue(scenario.world);
        kr::content::appendCommandLog(scenario.world, save.commandLog);
        scenario.world.tick();
    }
    save.world = kr::sim::saveWorld(scenario.world);
    save.header.gameTicks = scenario.world.tickCount();
    REQUIRE_FALSE(save.commandLog.empty()); // the scenario's tick-0 order is recorded
    CHECK(save.commandLog.front().tick == 0);

    const fs::path path = tempSave("replay");
    REQUIRE(kr::content::writeSave(path, save));
    auto read = kr::content::readSave(path, *fingerprint);
    REQUIRE(read.status == SaveStatus::Ok);
    REQUIRE(read.save.has_value());
    REQUIRE(read.save->commandLog == save.commandLog);

    kr::sim::World replay = kr::content::makeRulesWorld(data->sim);
    REQUIRE(kr::sim::loadWorld(read.save->startSnapshot, replay) == kr::core::ReadError::None);
    std::size_t next = 0;
    for (std::uint32_t i = 0; i < kTicks; ++i) {
        if (i == kMidTick) {
            CHECK(stateHash(replay) == midHash);
        }
        if (next < read.save->commandLog.size() && read.save->commandLog[next].tick == replay.tickCount()) {
            const auto commands = kr::sim::decodeCommands(read.save->commandLog[next].commands);
            REQUIRE(commands.has_value());
            for (const kr::sim::IssuedCommand& issued : *commands) {
                replay.enqueue(issued.hand, issued.command);
            }
            ++next;
        }
        replay.tick();
    }
    CHECK(next == read.save->commandLog.size());
    CHECK(replay.tickCount() == scenario.world.tickCount());
    CHECK(stateHash(replay) == stateHash(scenario.world));
    fs::remove(path);
}
