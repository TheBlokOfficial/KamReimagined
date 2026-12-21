#include "scenario_support.hpp"

#include <kr/content/save_file.hpp>
#include <kr/content/scenario.hpp>
#include <kr/sim/command_codec.hpp>
#include <kr/sim/world_save.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace fs = std::filesystem;

using kr::content::SaveFile;
using kr::content::SaveStatus;

namespace {

    constexpr std::uint64_t kFingerprint = 0x1234'5678'9ABC'DEF0ULL;
    constexpr std::size_t kPreambleSize = 8; // magic and container version
    constexpr std::size_t kSessionBlock = 1;
    constexpr std::size_t kControllerBlock = 5;
    constexpr std::size_t kBlockCount = 7; // header, session, snapshot, log, world, controllers, turns

    fs::path tempSave(const std::string& name) {
        return fs::temp_directory_path() / ("kr_save_bounds_test_" + name + ".krsave");
    }

    std::vector<kr::content::CommandLogEntry> logAt(std::uint64_t tick) {
        const std::vector<kr::sim::IssuedCommand> commands{
            {.hand = 0, .command = kr::sim::SetDeliveryMode{}}};
        return {{.tick = tick, .commands = kr::sim::encodeCommands(commands)}};
    }

    kr::content::SavedController controllerOn(std::uint8_t hand) {
        return {.assignment = {.hand = hand, .kind = 1, .setupVersion = 0, .setup = {std::byte{7}}},
                .state = {.kind = 1, .version = 0, .bytes = {std::byte{9}}}};
    }

    // Every block present, the session with a message-id list and a notice that are easy to find.
    SaveFile fullSave() {
        SaveFile save;
        save.header.rulesFingerprint = kFingerprint;
        save.header.mapName = "Bounds";
        save.session.look.looks.resize(2);
        save.session.look.kindSnapshot = {1, 2, 3};
        save.session.deletedMessages = {0x1111'1111U, 0x2222'2222U};
        save.session.notices = {{.group = {.slot = 0x3333'3333U, .generation = 1},
                                 .house = {},
                                 .tile = {4, 5},
                                 .text = 180,
                                 .read = false}};
        save.startSnapshot = {std::byte{1}, std::byte{2}};
        save.commandLog = logAt(3);
        save.world = {std::byte{3}, std::byte{4}, std::byte{5}};
        save.controllers = {controllerOn(1)};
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

    std::string le32(std::uint32_t value) {
        std::string bytes(4, '\0');
        for (std::size_t i = 0; i < 4; ++i) {
            bytes[i] = static_cast<char>((value >> (8 * i)) & 0xFFU);
        }
        return bytes;
    }

    std::uint32_t readLe32(const std::string& bytes, std::size_t at) {
        std::uint32_t value = 0;
        for (std::size_t i = 0; i < 4; ++i) {
            value |= static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[at + i])) << (8 * i);
        }
        return value;
    }

    // Offset of the u32 length in front of block `index` (blocks are length-prefixed, back to back).
    std::size_t blockStart(const std::string& bytes, std::size_t index) {
        std::size_t at = kPreambleSize;
        for (std::size_t i = 0; i < index; ++i) {
            at += 4 + readLe32(bytes, at);
        }
        return at;
    }

    void patch(std::string& bytes, std::size_t at, std::uint32_t value) {
        bytes.replace(at, 4, le32(value));
    }

    SaveStatus readStatus(const fs::path& path) {
        return kr::content::readSave(path, kFingerprint).status;
    }

}

TEST_CASE("A count in the session or controller block past the bytes left makes the save corrupt",
          "[content][save]") {
    const fs::path path = tempSave("counts");
    REQUIRE(kr::content::writeSave(path, fullSave()));
    const std::string whole = fileBytes(path);
    REQUIRE(readStatus(path) == SaveStatus::Ok);
    REQUIRE(blockStart(whole, kBlockCount) == whole.size());

    const std::size_t session = blockStart(whole, kSessionBlock) + 4;
    const std::size_t sessionEnd = session + readLe32(whole, session - 4);
    // The count sits right in front of its first element, which is distinctive.
    const auto countBefore = [&](std::uint32_t firstElement) {
        const std::string needle = le32(firstElement);
        const std::size_t found = whole.find(needle, session);
        REQUIRE(found != std::string::npos);
        REQUIRE(found < sessionEnd);
        REQUIRE(readLe32(whole, found - 4) >= 1);
        return found - 4;
    };
    const std::size_t deletedAt = countBefore(0x1111'1111U);
    const std::size_t noticesAt = countBefore(0x3333'3333U);
    REQUIRE(readLe32(whole, deletedAt) == 2);
    REQUIRE(readLe32(whole, noticesAt) == 1);
    const std::size_t controllersAt = blockStart(whole, kControllerBlock) + 4;
    REQUIRE(readLe32(whole, controllersAt) == 1);

    for (const std::size_t at : {deletedAt, noticesAt, controllersAt}) {
        for (const std::uint32_t count : {0xFFFF'FFFFU, 0x8000'0000U, 0x0100'0000U}) {
            CAPTURE(at, count);
            std::string bytes = whole;
            patch(bytes, at, count);
            writeBytes(path, bytes);
            CHECK(readStatus(path) == SaveStatus::Corrupt);
        }
    }
    // One element more than the block holds also ends in a failed read, not in an invented element.
    std::string more = whole;
    patch(more, controllersAt, 2);
    writeBytes(path, more);
    CHECK(readStatus(path) == SaveStatus::Corrupt);
    fs::remove(path);
}

TEST_CASE("A save cut anywhere, with a block length past the file or with trailing bytes, is corrupt",
          "[content][save]") {
    const fs::path path = tempSave("cuts");
    REQUIRE(kr::content::writeSave(path, fullSave()));
    const std::string whole = fileBytes(path);
    REQUIRE(readStatus(path) == SaveStatus::Ok);

    for (std::size_t length = 0; length < whole.size(); ++length) {
        writeBytes(path, whole.substr(0, length));
        INFO("cut at " << length << " of " << whole.size());
        REQUIRE(readStatus(path) == SaveStatus::Corrupt);
    }
    // Cut exactly at every block boundary.
    for (std::size_t block = 1; block < kBlockCount; ++block) {
        writeBytes(path, whole.substr(0, blockStart(whole, block)));
        CHECK(readStatus(path) == SaveStatus::Corrupt);
    }
    for (std::size_t block = 0; block < kBlockCount; ++block) {
        CAPTURE(block);
        std::string bytes = whole;
        patch(bytes, blockStart(whole, block), 0xFFFF'FFFFU);
        writeBytes(path, bytes);
        CHECK(readStatus(path) == SaveStatus::Corrupt);
    }
    writeBytes(path, whole + '\0');
    CHECK(readStatus(path) == SaveStatus::Corrupt);
    fs::remove(path);
}

TEST_CASE("Two controllers for one hand make the save corrupt", "[content][save]") {
    const fs::path path = tempSave("duplicate_hand");
    SaveFile save = fullSave();
    save.controllers = {controllerOn(1), controllerOn(2)};
    REQUIRE(kr::content::writeSave(path, save));
    CHECK(readStatus(path) == SaveStatus::Ok);

    save.controllers = {controllerOn(1), controllerOn(2), controllerOn(1)};
    REQUIRE(kr::content::writeSave(path, save));
    CHECK(readStatus(path) == SaveStatus::Corrupt);

    save.controllers = {controllerOn(0), controllerOn(0)};
    REQUIRE(kr::content::writeSave(path, save));
    CHECK(readStatus(path) == SaveStatus::Corrupt);
    fs::remove(path);
}

TEST_CASE("The save metadata reader needs only the header and session blocks", "[content][save]") {
    const fs::path path = tempSave("metadata");
    SaveFile save = fullSave();
    save.session.netMatch.hands = {{.hand = 5, .name = "Player", .inMatch = true}};
    REQUIRE(kr::content::writeSave(path, save));
    const std::string whole = fileBytes(path);
    const std::size_t session = blockStart(whole, kSessionBlock);
    const std::size_t sessionEnd = blockStart(whole, kSessionBlock + 1);
    writeBytes(path, whole.substr(0, sessionEnd));
    const auto metadata = kr::content::readSaveSession(path, kFingerprint);
    REQUIRE(metadata.status == SaveStatus::Ok);
    CHECK(metadata.header->mapName == save.header.mapName);
    CHECK(metadata.session->netMatch == save.session.netMatch);
    CHECK(readStatus(path) == SaveStatus::Corrupt);
    CHECK(kr::content::readSaveSession(path, kFingerprint + 1).status == SaveStatus::Incompatible);

    for (const std::size_t cut : {session, session + 3, sessionEnd - 1}) {
        CAPTURE(cut);
        writeBytes(path, whole.substr(0, cut));
        CHECK(kr::content::readSaveSession(path, kFingerprint).status == SaveStatus::Corrupt);
    }
    std::string corrupt = whole;
    patch(corrupt, session, 0xFFFF'FFFFU);
    writeBytes(path, corrupt);
    CHECK(kr::content::readSaveSession(path, kFingerprint).status == SaveStatus::Corrupt);
    fs::remove(path);
    CHECK(kr::content::readSaveSession(path, kFingerprint).status == SaveStatus::Unreadable);
}

TEST_CASE("Malformed saved network hand rows make the save corrupt", "[content][save]") {
    const fs::path path = tempSave("network_rows");
    SaveFile save = fullSave();
    auto& hands = save.session.netMatch.hands;
    hands = {{.hand = 5, .name = "Player", .inMatch = true}};
    const auto checkCorrupt = [&] {
        CHECK(kr::content::readSaveSession(path, kFingerprint).status == SaveStatus::Corrupt);
        CHECK(readStatus(path) == SaveStatus::Corrupt);
    };

    REQUIRE(kr::content::writeSave(path, save));
    std::string bytes = fileBytes(path);
    // The last byte of a session with network hands is its final in-match flag.
    bytes[blockStart(bytes, kSessionBlock + 1) - 1] = char{2};
    writeBytes(path, bytes);
    checkCorrupt();

    SECTION("too many rows") {
        hands.resize(kr::sim::kMaxPlayers + 1);
    }
    SECTION("a repeated hand") {
        hands.push_back(hands.front());
    }
    SECTION("an out-of-range hand") {
        hands.front().hand = kr::sim::kMaxPlayers;
    }
    SECTION("the no-hand sentinel in a row") {
        hands.front().hand = kr::sim::kNoHand;
    }
    SECTION("an unknown hand kind") {
        hands.front().kind = static_cast<kr::content::SaveNetHandKind>(1);
    }
    REQUIRE(kr::content::writeSave(path, save));
    checkCorrupt();
    fs::remove(path);
}

TEST_CASE("The no-hand sentinel is valid only for a save with network hands", "[content][save]") {
    const fs::path path = tempSave("server_hand");
    SaveFile save = fullSave();
    save.header.localHand = kr::sim::kNoHand;
    REQUIRE(kr::content::writeSave(path, save));
    CHECK(kr::content::readSaveHeader(path, kFingerprint).status == SaveStatus::Corrupt);
    CHECK(kr::content::readSaveSession(path, kFingerprint).status == SaveStatus::Corrupt);
    CHECK(readStatus(path) == SaveStatus::Corrupt);

    save.header.localHand = 0;
    save.session.localHand = kr::sim::kNoHand;
    REQUIRE(kr::content::writeSave(path, save));
    CHECK(kr::content::readSaveSession(path, kFingerprint).status == SaveStatus::Corrupt);
    CHECK(readStatus(path) == SaveStatus::Corrupt);

    save.header.localHand = kr::sim::kNoHand;
    save.session.netMatch.hands = {{.hand = 5, .name = "Player", .inMatch = true}};
    REQUIRE(kr::content::writeSave(path, save));
    const auto header = kr::content::readSaveHeader(path, kFingerprint);
    REQUIRE(header.status == SaveStatus::Ok);
    CHECK(header.header->localHand == kr::sim::kNoHand);
    const auto metadata = kr::content::readSaveSession(path, kFingerprint);
    REQUIRE(metadata.status == SaveStatus::Ok);
    CHECK(metadata.session->localHand == kr::sim::kNoHand);
    CHECK(readStatus(path) == SaveStatus::Ok);

    SECTION("header and session naming different hands") {
        save.session.localHand = 2;
        REQUIRE(kr::content::writeSave(path, save));
        CHECK(kr::content::readSaveSession(path, kFingerprint).status == SaveStatus::Corrupt);
        CHECK(readStatus(path) == SaveStatus::Corrupt);
    }
    fs::remove(path);
}

// A log entry of tick T holds what was queued before tick T ran, so a save at tick N has only entries below
// N.
TEST_CASE("A command log entry at or past the saved tick makes loadSave fail", "[content][save]") {
    const kr::content::testing::ScenarioData* data = kr::content::testing::scenarioData();
    if (data == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const auto fingerprint =
        kr::content::rulesFingerprint(KR_ASSETS_DIR, kr::content::testing::gamePackDir());
    REQUIRE(fingerprint.has_value());

    kr::content::Scenario scenario = kr::content::testing::loadTestScenario("feed_hungry_warrior");
    kr::content::ScenarioRun run(scenario);
    run.advance(50);
    const std::uint64_t saved = scenario.world.tickCount();
    REQUIRE(saved == 50);

    SaveFile save;
    save.header.rulesFingerprint = *fingerprint;
    save.header.gameTicks = static_cast<std::uint32_t>(saved);
    save.session.look = scenario.look;
    save.session.seed = scenario.world.seed();
    save.startSnapshot = kr::sim::saveWorld(scenario.world);
    save.world = kr::sim::saveWorld(scenario.world);

    const fs::path path = tempSave("log_tick");
    const auto status = [&](std::vector<kr::content::CommandLogEntry> log) {
        save.commandLog = std::move(log);
        REQUIRE(kr::content::writeSave(path, save));
        return kr::content::loadSave(path, data->sim, *fingerprint).status;
    };
    CHECK(status({}) == SaveStatus::Ok);
    CHECK(status(logAt(saved - 1)) == SaveStatus::Ok);
    CHECK(status(logAt(saved)) == SaveStatus::Corrupt);
    CHECK(status(logAt(saved + 1)) == SaveStatus::Corrupt);
    // The container alone still reads: it is the world check that rejects the history.
    CHECK(kr::content::readSave(path, *fingerprint).status == SaveStatus::Ok);
    fs::remove(path);
}
