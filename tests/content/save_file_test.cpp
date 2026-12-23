#include "scenario_support.hpp"

#include <kr/content/save_file.hpp>
#include <kr/content/scenario.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/core/state_hasher.hpp>
#include <kr/data/pack_file.hpp>
#include <kr/sim/command_codec.hpp>
#include <kr/sim/world_save.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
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

    struct ContainerVersion {
        std::uint32_t version;
        std::uint64_t fingerprint; // containerFingerprint() of that version
    };

    // Append-only: one row per kSaveContainerVersion from 6 on, never edited once committed.
    constexpr std::array kContainerVersions{
        ContainerVersion{6, 0x9B47'9221'EC58'89AFULL},  ContainerVersion{7, 0x7018'BFA5'FF50'E0DBULL},
        ContainerVersion{8, 0x4810'2C09'296F'263EULL},  ContainerVersion{9, 0x3C32'ECBB'B51A'6187ULL},
        ContainerVersion{10, 0xB9A2'2073'64B1'8162ULL}, ContainerVersion{11, 0xCDD4'FB73'7C68'D5E7ULL},
    };

    // A hash of writeSave()'s bytes for a save with every list one entry long and every value set and
    // distinct, so a field added, dropped, resized or moved changes it. The container version bytes are left
    // out, so bumping the version alone does not; the world parts are opaque bytes, covered by the world's
    // own test.
    std::uint64_t containerFingerprint() {
        SaveFile save;
        save.header = {.containerVersion = kr::content::kSaveContainerVersion,
                       .worldVersion = 0x0102'0304U,
                       .rulesFingerprint = 0x1112'1314'1516'1718ULL,
                       .buildId = "build",
                       .saveTime = 0x2122'2324'2526'2728LL,
                       .mapName = "map",
                       .mapPath = "maps/map.map",
                       .mode = kr::content::MissionMode::Fight,
                       .gameTicks = 0x3132'3334U,
                       .localHand = 3};
        std::uint8_t next = 0x40;
        for (kr::data::Rgb8& color : save.session.playerColors) {
            color = {next, static_cast<std::uint8_t>(next + 1), static_cast<std::uint8_t>(next + 2)};
            next = static_cast<std::uint8_t>(next + 3);
        }
        kr::data::TileLook look{.baseTile = 0x0506, .rotation = 1, .blendingLvl = 2};
        for (kr::data::TileLayerLook& layer : look.layers) {
            layer = {.kind = next, .maskImage = 1, .rotation = 2, .corners = 3};
            ++next;
        }
        save.session.look.looks = {look};
        save.session.look.kindSnapshot = {7};
        save.session.look.styles = {0x0B};
        save.session.seed = 0x4142'4344'4546'4748ULL;
        save.session.localHand = 3;
        save.session.mode = kr::content::MissionMode::Fight;
        save.session.lastSaveName = "last";
        save.session.camera = {.centreX = 1.5F, .centreY = 2.5F, .zoom = 0.75F};
        save.session.deletedMessages = {0x5152'5354U};
        save.session.campaignId = "campaign";
        save.session.campaignMission = 9;
        save.session.notices = {{.group = {.slot = 0x6162'6364U, .generation = 0x6566'6768U},
                                 .house = {.slot = 0x6A6B'6C6DU, .generation = 0x6E6F'7071U},
                                 .tile = {.x = 0x0A0B, .y = 0x0C0D},
                                 .text = 0x7374'7576U,
                                 .read = true}};
        save.session.noticesUnseen = true;
        save.session.netMatch = {.mapKey = "mp/map",
                                 .mapHash = 0x7677'7879U,
                                 .speedTenths = 23,
                                 .stateHash = 0xA1A2'A3A4'A5A6'A7A8ULL,
                                 .hands = {{.hand = 3,
                                            .location = 4,
                                            .team = 2,
                                            .color = 7,
                                            .name = "player",
                                            .kind = kr::content::SaveNetHandKind::Human,
                                            .inMatch = true}}};
        save.startSnapshot = {std::byte{0x71}};
        save.commandLog = {sampleLog().back()};
        save.world = {std::byte{0x72}};
        save.controllers = {
            {.assignment =
                 {.hand = 2, .kind = 0x8182'8384U, .setupVersion = 0x8586'8788U, .setup = {std::byte{0x89}}},
             .state = {.kind = 0x9192'9394U, .version = 0x9596'9798U, .bytes = {std::byte{0x99}}}}};
        save.turns = {.delay = 3,
                      .sealedAhead = 2,
                      .sealed = {sampleLog().front()},
                      .waiting = sampleLog().back().commands};

        const fs::path path = tempSave("layout");
        REQUIRE(kr::content::writeSave(path, save));
        std::string bytes = fileBytes(path);
        fs::remove(path);
        REQUIRE(bytes.size() > 8);
        std::fill_n(bytes.begin() + 4, 4, '\0'); // the container version
        kr::core::StateHasher hasher;
        hasher.addBytes(std::as_bytes(std::span(bytes.data(), bytes.size())));
        return hasher.value();
    }

}

TEST_CASE("The save container layout matches its version", "[content][save]") {
    const std::uint64_t fingerprint = containerFingerprint();
    INFO("The save container layout changed (fingerprint 0x"
         << std::hex << fingerprint << std::dec
         << "): bump content::kSaveContainerVersion and append a row with the new fingerprint; never edit an "
            "existing row.");

    CHECK(kContainerVersions.back().version == kr::content::kSaveContainerVersion);
    CHECK(kContainerVersions.back().fingerprint == fingerprint);
    for (std::size_t row = 0; row < kContainerVersions.size(); ++row) {
        CHECK(kContainerVersions[row].version == kContainerVersions.front().version + row);
        for (std::size_t other = row + 1; other < kContainerVersions.size(); ++other) {
            CHECK(kContainerVersions[row].fingerprint != kContainerVersions[other].fingerprint);
        }
    }
}

TEST_CASE("A save round-trips its header, session, log and world", "[content][save]") {
    using kr::content::testing::stateHash;
    const kr::content::testing::ScenarioData* data = kr::content::testing::scenarioData();
    if (data == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const auto fingerprint =
        kr::content::rulesFingerprint(KR_ASSETS_DIR, kr::content::testing::gamePackDir());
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
    CHECK(session.netMatch.hands.empty());
    CHECK(loaded.save->commandLog == save.commandLog);
    CHECK(loaded.save->startSnapshot == save.startSnapshot);

    save.header.localHand = kr::sim::kNoHand;
    save.session.localHand = kr::sim::kNoHand;
    save.session.netMatch = {.mapKey = "network/feed",
                             .mapHash = 0x1234'5678U,
                             .speedTenths = 20,
                             .stateHash = stateHash(scenario.world),
                             .hands = {{.hand = 2, .name = "Player", .inMatch = true}}};
    save.turns = {.delay = 32,
                  .sealedAhead = 63,
                  .sealed = {{.tick = scenario.world.tickCount() + 63, .commands = sampleLog()[0].commands}},
                  .waiting = {}};
    REQUIRE(kr::content::writeSave(path, save));
    const auto server = kr::content::loadSave(path, data->sim, *fingerprint);
    REQUIRE(server.status == SaveStatus::Ok);
    CHECK(server.save->header.localHand == kr::sim::kNoHand);
    CHECK(server.save->session.localHand == kr::sim::kNoHand);
    CHECK(server.save->session.netMatch == save.session.netMatch);
    CHECK(stateHash(*server.world) == server.save->session.netMatch.stateHash);
    CHECK(server.save->turns == save.turns);
    fs::remove(path);
}

TEST_CASE("A save round-trips the network metadata for every saved hand", "[content][save]") {
    const fs::path path = tempSave("network");
    SaveFile save = headlessSave();
    save.session.netMatch = {.mapKey = "network/map",
                             .mapHash = 0x89AB'CDEFU,
                             .speedTenths = 30,
                             .stateHash = 0xF123'4567'89AB'CDEFULL,
                             .hands = {}};
    for (const int count : {2, 12}) {
        CAPTURE(count);
        save.session.netMatch.hands.clear();
        for (std::uint8_t hand = 0; hand < count; ++hand) {
            save.session.netMatch.hands.push_back({.hand = hand,
                                                   .location = static_cast<std::uint8_t>(count - hand - 1),
                                                   .team = static_cast<std::uint8_t>(hand % 2 + 1),
                                                   .color = static_cast<std::uint8_t>(hand + 1),
                                                   .name = "Player " + std::to_string(hand),
                                                   .kind = kr::content::SaveNetHandKind::Human,
                                                   .inMatch = hand % 2 == 0});
        }
        REQUIRE(kr::content::writeSave(path, save));
        const auto read = kr::content::readSave(path, kFingerprint);
        REQUIRE(read.status == SaveStatus::Ok);
        CHECK(read.save->session.netMatch == save.session.netMatch);
        const auto metadata = kr::content::readSaveSession(path, kFingerprint);
        REQUIRE(metadata.status == SaveStatus::Ok);
        CHECK(metadata.header->mapName == save.header.mapName);
        CHECK(metadata.session->netMatch == save.session.netMatch);
    }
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

// docs/design/multiplayer.md "Scheduler invariants": the host's turns sealed ahead and its waiting intents
// come back as written, and a section the host cannot have written is refused.
TEST_CASE("A save round-trips the host's turns sealed ahead", "[content][save]") {
    const fs::path path = tempSave("turns");
    SaveFile save = headlessSave();
    save.turns = {.delay = 4,
                  .sealedAhead = 3,
                  .sealed = {{.tick = 41, .commands = sampleLog().front().commands},
                             {.tick = 43, .commands = sampleLog().back().commands}},
                  .waiting = sampleLog().back().commands};
    REQUIRE(kr::content::writeSave(path, save));
    const auto read = kr::content::readSave(path, kFingerprint);
    REQUIRE(read.status == SaveStatus::Ok);
    CHECK(read.save->turns == save.turns);

    const auto refused = [&](kr::content::SavedTurns turns) {
        SaveFile bad = headlessSave();
        bad.turns = std::move(turns);
        REQUIRE(kr::content::writeSave(path, bad));
        return kr::content::readSave(path, kFingerprint).status == SaveStatus::Corrupt;
    };
    CHECK(refused({.delay = 0, .sealedAhead = 0, .sealed = {}, .waiting = {}}));
    CHECK(refused(
        {.delay = kr::content::kMaxSavedTurnDelay + 1, .sealedAhead = 0, .sealed = {}, .waiting = {}}));
    CHECK(refused({.delay = 32, .sealedAhead = 64, .sealed = {}, .waiting = {}}));
    // More turns with commands than turns sealed.
    CHECK(refused({.delay = 2, .sealedAhead = 1, .sealed = sampleLog(), .waiting = {}}));
    CHECK(refused({.delay = 2, .sealedAhead = 0, .sealed = {}, .waiting = {std::byte{1}}}));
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

// The message log survives a load (Remake saves it per hand): group and house ids, tiles, texts, read flags
// and the icon flash.
TEST_CASE("A save round-trips its message log", "[content][save]") {
    const fs::path path = tempSave("notices");
    SaveFile save = headlessSave();
    using kr::content::SavedNotice;
    const auto group = [](std::uint32_t slot, std::uint32_t generation, kr::sim::TilePos tile,
                          std::uint32_t text, bool read) {
        return SavedNotice{.group = {.slot = slot, .generation = generation},
                           .house = {},
                           .tile = tile,
                           .text = text,
                           .read = read};
    };
    const auto house = [](std::uint32_t slot, std::uint32_t generation, kr::sim::TilePos tile,
                          std::uint32_t text, bool read) {
        return SavedNotice{.group = {},
                           .house = {.slot = slot, .generation = generation},
                           .tile = tile,
                           .text = text,
                           .read = read};
    };
    save.session.notices = {group(3, 7, {12, 40}, 180, true), group(0, 0, {0, 0}, 0, false),
                            house(5, 2, {30, 31}, 988, false), house(6, 1, {7, 8}, 829, true),
                            group(9, 1, {255, 1}, 180, false)};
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

    // Older layouts are incompatible, including v9 whose commands are numbered differently.
    const std::string current = fileBytes(path);
    REQUIRE(current[4] == static_cast<char>(kr::content::kSaveContainerVersion));
    for (const char older : {char{10}, char{9}, char{8}, char{7}, char{6}, char{5}}) {
        std::string bytes = current;
        bytes[4] = older;
        writeBytes(path, bytes);
        CHECK(kr::content::readSaveHeader(path, kFingerprint).status == SaveStatus::Incompatible);
        CHECK(kr::content::readSaveSession(path, kFingerprint).status == SaveStatus::Incompatible);
        CHECK(kr::content::readSave(path, kFingerprint).status == SaveStatus::Incompatible);
    }

    // An entry naming both a group and a house is damaged.
    save.session.notices = {{.group = {.slot = 1, .generation = 1},
                             .house = {.slot = 2, .generation = 1},
                             .tile = {1, 1},
                             .text = 180,
                             .read = false}};
    REQUIRE(kr::content::writeSave(path, save));
    CHECK(kr::content::readSave(path, kFingerprint).status == SaveStatus::Corrupt);
    fs::remove(path);
}

TEST_CASE("A save round-trips its tile styles and refuses an unknown one", "[content][save]") {
    SaveFile save = headlessSave();
    save.session.look.styles = {0, kr::data::makeTileStyle(2, false)};
    const fs::path path = tempSave("styles");
    REQUIRE(kr::content::writeSave(path, save));
    const auto read = kr::content::readSave(path, kFingerprint);
    REQUIRE(read.status == SaveStatus::Ok);
    CHECK(read.save->session.look.styles == save.session.look.styles);

    save.session.look.styles = {5};
    REQUIRE(kr::content::writeSave(path, save));
    CHECK(kr::content::readSave(path, kFingerprint).status == SaveStatus::Corrupt);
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
    const auto fingerprint =
        kr::content::rulesFingerprint(KR_ASSETS_DIR, kr::content::testing::gamePackDir());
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

TEST_CASE("The rules fingerprint follows the raw defines payloads", "[content][save]") {
    const fs::path packDir = kr::content::testing::gamePackDir();
    if (packDir.empty()) {
        SKIP("KR_KAM_REMAKE_DIR is not set or the packs are not built");
    }
    const auto fingerprint = kr::content::rulesFingerprint(KR_ASSETS_DIR, packDir);
    REQUIRE(fingerprint.has_value());
    CHECK(kr::content::rulesFingerprint(KR_ASSETS_DIR, packDir) == fingerprint);

    const kr::data::PackResult defines = kr::data::readPack(packDir / "defines.krpk");
    REQUIRE(defines.ok());
    const fs::path dir = fs::temp_directory_path() / "kr_save_file_test_packs";
    fs::create_directories(dir);

    // Re-packs defines.krpk into `dir` with one byte of entry `changed` flipped (none when empty).
    const auto repacked = [&](std::string_view changed) {
        kr::data::PackWriter writer;
        for (const kr::data::PackEntry& entry : defines.pack.entries) {
            kr::data::PackPayloadResult payload =
                kr::data::readPackPayload(defines.pack, entry.name, entry.kind);
            REQUIRE(payload.ok());
            REQUIRE_FALSE(payload.bytes.empty());
            if (entry.name == changed) {
                payload.bytes.back() ^= std::byte{1};
            }
            writer.addRaw(entry.name, entry.kind, payload.bytes);
        }
        const std::vector<std::byte> bytes = writer.finish();
        std::ofstream stream(dir / "defines.krpk", std::ios::binary | std::ios::trunc);
        stream.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        stream.close();
        return kr::content::rulesFingerprint(KR_ASSETS_DIR, dir);
    };

    CHECK(repacked("") == fingerprint);
    CHECK(repacked("palette") == fingerprint); // the palette feeds drawing, not the rules
    for (const std::string_view name : {"mapelem", "houses", "units", "tiles"}) {
        INFO(name);
        const auto changed = repacked(name);
        REQUIRE(changed.has_value());
        CHECK(*changed != *fingerprint);
    }
    fs::remove_all(dir);
}

TEST_CASE("Every data file loadSimData reads is in the rules fingerprint", "[content][save][slow]") {
    const fs::path packDir = kr::content::testing::gamePackDir();
    if (packDir.empty()) {
        SKIP("KR_KAM_REMAKE_DIR is not set or the packs are not built");
    }
    const fs::path dir = fs::temp_directory_path() / "kr_save_file_test_data";
    fs::remove_all(dir);
    fs::copy(KR_ASSETS_DIR, dir, fs::copy_options::recursive);
    REQUIRE(kr::content::loadSimData(dir, packDir).ok());
    const auto baseline = kr::content::rulesFingerprint(dir, packDir);
    REQUIRE(baseline.has_value());

    // These feed the UI and drawing only, not the rules (see rulesInputs).
    const std::array<std::string, 2> exempt = {"houses/build_menu.json", "houses/market.json"};
    std::vector<fs::path> files;
    for (const fs::directory_entry& entry : fs::recursive_directory_iterator(dir)) {
        if (entry.is_regular_file() && entry.path().extension() == ".json") {
            files.push_back(entry.path());
        }
    }
    std::ranges::sort(files);
    for (const fs::path& file : files) {
        const std::string relative = fs::relative(file, dir).generic_string();
        if (std::ranges::find(exempt, relative) != exempt.end()) {
            continue;
        }
        INFO(relative);
        std::string original;
        {
            std::ifstream in(file, std::ios::binary);
            original.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
        }
        {
            std::ofstream out(file, std::ios::binary | std::ios::trunc);
            out << "{";
        }
        // A file the load rejects once it is broken is one the rules depend on.
        const bool read = !kr::content::loadSimData(dir, packDir).ok();
        if (read) {
            CHECK(kr::content::rulesFingerprint(dir, packDir) != baseline);
        }
        std::ofstream out(file, std::ios::binary | std::ios::trunc);
        out << original;
    }
    fs::remove_all(dir);
}
