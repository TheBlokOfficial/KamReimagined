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
#include <functional>
#include <iterator>
#include <string>
#include <vector>

namespace fs = std::filesystem;

using kr::content::SaveFile;
using kr::content::SaveStatus;
using Bytes = std::vector<std::byte>;

namespace {

    constexpr std::uint64_t kFingerprint = 0x1234'5678'9ABC'DEF0ULL;

    // A small fixed-seed generator, so a failing mutation repeats.
    class Mutator {
    public:
        explicit Mutator(std::uint64_t seed) : m_state(seed) {}

        std::uint64_t next() {
            m_state += 0x9E37'79B9'7F4A'7C15ULL;
            std::uint64_t z = m_state;
            z = (z ^ (z >> 30U)) * 0xBF58'476D'1CE4'E5B9ULL;
            z = (z ^ (z >> 27U)) * 0x94D0'49BB'1331'11EBULL;
            return z ^ (z >> 31U);
        }

        // One to three single-bit flips or byte replacements; now and then the input is cut short or padded.
        Bytes mutate(Bytes bytes) {
            const std::uint64_t changes = 1 + next() % 3;
            for (std::uint64_t i = 0; i < changes && !bytes.empty(); ++i) {
                std::byte& target = bytes[next() % bytes.size()];
                if (next() % 2 == 0) {
                    target ^= static_cast<std::byte>(1U << (next() % 8));
                } else {
                    target = static_cast<std::byte>(next() & 0xFFU);
                }
            }
            switch (next() % 8) {
            case 0:
                bytes.resize(next() % (bytes.size() + 1));
                break;
            case 1:
                bytes.push_back(static_cast<std::byte>(next() & 0xFFU));
                break;
            default:
                break;
            }
            return bytes;
        }

    private:
        std::uint64_t m_state;
    };

    fs::path tempSave(const std::string& name) {
        return fs::temp_directory_path() / ("kr_save_mutation_test_" + name + ".krsave");
    }

    Bytes fileBytes(const fs::path& path) {
        std::ifstream stream(path, std::ios::binary);
        const std::string text{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
        Bytes bytes(text.size());
        std::transform(text.begin(), text.end(), bytes.begin(),
                       [](char c) { return static_cast<std::byte>(c); });
        return bytes;
    }

    void writeBytes(const fs::path& path, const Bytes& bytes) {
        std::ofstream stream(path, std::ios::binary | std::ios::trunc);
        stream.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    }

    Bytes commandsOf(std::uint8_t hand) {
        const std::vector<kr::sim::IssuedCommand> commands{
            {.hand = hand, .command = kr::sim::SetDeliveryMode{}},
            {.hand = hand, .command = kr::sim::SetWoodcutterMode{}}};
        return kr::sim::encodeCommands(commands);
    }

    // A network save as a dedicated server writes it: no local hand, two human rows, and turns sealed ahead
    // at an input delay above 1, with intents waiting.
    void makeNetwork(SaveFile& save, std::uint64_t tick) {
        save.header.localHand = kr::sim::kNoHand;
        save.session.localHand = kr::sim::kNoHand;
        save.session.netMatch = {.mapKey = "mp/mutation",
                                 .mapHash = 0x0BAD'F00DU,
                                 .speedTenths = 20,
                                 .stateHash = 0x5555'AAAA'5555'AAAAULL,
                                 .hands = {{.hand = 0,
                                            .location = 0,
                                            .team = 1,
                                            .color = 3,
                                            .name = "Host",
                                            .kind = kr::content::SaveNetHandKind::Human,
                                            .inMatch = true},
                                           {.hand = 1,
                                            .location = 1,
                                            .team = 2,
                                            .color = 5,
                                            .name = "Guest",
                                            .kind = kr::content::SaveNetHandKind::Human,
                                            .inMatch = false}}};
        save.turns = {.delay = 3,
                      .sealedAhead = 2,
                      .sealed = {{.tick = tick + 1, .commands = commandsOf(0)},
                                 {.tick = tick + 2, .commands = commandsOf(1)}},
                      .waiting = commandsOf(0)};
    }

    // Every container part present around opaque world bytes, enough for the container's own checks.
    SaveFile headlessSave(bool network) {
        SaveFile save;
        save.header.rulesFingerprint = kFingerprint;
        save.header.mapName = "Mutation";
        save.header.gameTicks = 40;
        save.session.look.looks.resize(2);
        save.session.look.kindSnapshot = {1, 2, 3};
        save.session.deletedMessages = {7, 9};
        save.session.notices = {
            {.group = {.slot = 3, .generation = 1}, .house = {}, .tile = {4, 5}, .text = 180}};
        save.startSnapshot = {std::byte{1}, std::byte{2}};
        save.commandLog = {{.tick = 3, .commands = commandsOf(0)}};
        save.world = {std::byte{3}, std::byte{4}, std::byte{5}};
        save.controllers = {{.assignment = {.hand = 2, .kind = 1, .setupVersion = 0, .setup = {std::byte{7}}},
                             .state = {.kind = 1, .version = 0, .bytes = {std::byte{9}}}}};
        if (network) {
            makeNetwork(save, 40);
        }
        return save;
    }

    // What a reader that accepted a save promises about it, whatever bytes it came from.
    void checkAccepted(const SaveFile& save) {
        CHECK(save.turns.delay >= 1);
        CHECK(save.turns.delay <= kr::content::kMaxSavedTurnDelay);
        CHECK(save.turns.sealedAhead < kr::content::kMaxSavedTurnsAhead);
        CHECK(save.header.localHand == save.session.localHand);
        const auto& hands = save.session.netMatch.hands;
        CHECK(hands.size() <= kr::sim::kMaxPlayers);
        if (save.header.localHand == kr::sim::kNoHand) {
            CHECK_FALSE(hands.empty());
        }
        for (std::size_t i = 0; i < hands.size(); ++i) {
            CHECK(hands[i].hand < kr::sim::kMaxPlayers);
            for (std::size_t j = i + 1; j < hands.size(); ++j) {
                CHECK(hands[i].hand != hands[j].hand);
            }
        }
    }

    // Runs `rounds` mutations of `sample`, each written to `path` and handed to `check`; a check returns
    // false to stop at the first broken promise.
    void mutateFile(const fs::path& path, const Bytes& sample, int rounds,
                    const std::function<bool(const Bytes&)>& check) {
        Mutator mutator(0x5A5E'F11EULL);
        for (int round = 0; round < rounds; ++round) {
            const Bytes mutated = mutator.mutate(sample);
            writeBytes(path, mutated);
            INFO("round " << round << ", " << mutated.size() << " of " << sample.size() << " bytes");
            REQUIRE(check(mutated));
        }
    }

    // The three container readers on one file: a refusal carries no parts, an acceptance carries all of them
    // and agrees with the lighter readers, and an accepted save writes back to the same bytes, so the
    // container has exactly one spelling of a save.
    bool readersAgree(const fs::path& path, const Bytes& bytes) {
        const kr::content::ReadSaveResult full = kr::content::readSave(path, kFingerprint);
        const kr::content::SaveSessionResult session = kr::content::readSaveSession(path, kFingerprint);
        const kr::content::SaveHeaderResult header = kr::content::readSaveHeader(path, kFingerprint);

        const bool sessionOk = session.status == SaveStatus::Ok;
        CHECK(session.header.has_value() == sessionOk);
        CHECK(session.session.has_value() == sessionOk);
        if (header.header.has_value()) {
            CHECK((header.status == SaveStatus::Ok || header.status == SaveStatus::Incompatible));
        }
        CHECK(full.save.has_value() == (full.status == SaveStatus::Ok));
        if (full.status != SaveStatus::Ok) {
            return full.status != SaveStatus::Unreadable && !full.save.has_value();
        }
        CHECK(sessionOk);
        CHECK(header.status == SaveStatus::Ok);
        if (sessionOk) {
            CHECK(session.header->localHand == full.save->header.localHand);
            CHECK(session.header->gameTicks == full.save->header.gameTicks);
            CHECK(session.session->netMatch == full.save->session.netMatch);
        }
        checkAccepted(*full.save);
        const fs::path again = fs::path(path).replace_extension(".again.krsave");
        REQUIRE(kr::content::writeSave(again, *full.save));
        const bool same = fileBytes(again) == bytes;
        fs::remove(again);
        CHECK(same);
        return same;
    }

}

TEST_CASE("A truncated or bit-flipped save container is refused whole or reads back byte for byte",
          "[content][save][slow]") {
    for (const bool network : {false, true}) {
        CAPTURE(network);
        const fs::path path = tempSave(network ? "network" : "solo");
        REQUIRE(kr::content::writeSave(path, headlessSave(network)));
        const Bytes sample = fileBytes(path);
        REQUIRE(readersAgree(path, sample));

        // Every cut, then seeded random flips.
        for (std::size_t length = 0; length < sample.size(); ++length) {
            const Bytes cut(sample.begin(), sample.begin() + static_cast<std::ptrdiff_t>(length));
            writeBytes(path, cut);
            INFO("cut at " << length);
            REQUIRE(kr::content::readSave(path, kFingerprint).status == SaveStatus::Corrupt);
        }
        mutateFile(path, sample, 1500, [&](const Bytes& bytes) { return readersAgree(path, bytes); });
        fs::remove(path);
    }
}

TEST_CASE("A bit-flipped save of a real world is refused whole or loads within its promises",
          "[content][save][kam][slow]") {
    const kr::content::testing::ScenarioData* data = kr::content::testing::scenarioData();
    if (data == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const auto fingerprint =
        kr::content::rulesFingerprint(KR_ASSETS_DIR, kr::content::testing::gamePackDir());
    REQUIRE(fingerprint.has_value());

    kr::content::Scenario scenario = kr::content::testing::loadTestScenario("feed_hungry_warrior");
    const Bytes start = kr::sim::saveWorld(scenario.world);
    kr::content::ScenarioRun run(scenario);
    run.advance(50);
    const std::uint64_t saved = scenario.world.tickCount();

    for (const bool network : {false, true}) {
        CAPTURE(network);
        SaveFile save;
        save.header.rulesFingerprint = *fingerprint;
        save.header.gameTicks = static_cast<std::uint32_t>(saved);
        save.session.look = scenario.look;
        save.session.seed = scenario.world.seed();
        save.startSnapshot = start;
        save.commandLog = {{.tick = saved - 10, .commands = commandsOf(0)}};
        save.world = kr::sim::saveWorld(scenario.world);
        if (network) {
            makeNetwork(save, saved);
        }
        const fs::path path = tempSave(network ? "world_network" : "world_solo");
        REQUIRE(kr::content::writeSave(path, save));
        const Bytes sample = fileBytes(path);
        REQUIRE(kr::content::loadSave(path, data->sim, *fingerprint).status == SaveStatus::Ok);

        mutateFile(path, sample, 300, [&](const Bytes&) {
            const kr::content::LoadSaveResult loaded = kr::content::loadSave(path, data->sim, *fingerprint);
            const bool ok = loaded.status == SaveStatus::Ok;
            CHECK(loaded.save.has_value() == ok);
            CHECK(loaded.world.has_value() == ok);
            if (!ok) {
                return loaded.status != SaveStatus::Unreadable && !loaded.save && !loaded.world;
            }
            checkAccepted(*loaded.save);
            const std::uint64_t tick = loaded.world->tickCount();
            for (const kr::content::CommandLogEntry& entry : loaded.save->commandLog) {
                CHECK(entry.tick < tick);
            }
            for (const kr::content::CommandLogEntry& entry : loaded.save->turns.sealed) {
                CHECK(entry.tick > tick);
                CHECK(entry.tick <= tick + loaded.save->turns.sealedAhead);
            }
            return true;
        });
        fs::remove(path);
    }
}

TEST_CASE("A bit-flipped world blob is refused without touching the world it was loaded into",
          "[content][save][kam]") {
    if (kr::content::testing::scenarioData() == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    kr::content::Scenario scenario = kr::content::testing::loadTestScenario("feed_hungry_warrior");
    kr::content::ScenarioRun run(scenario);
    run.advance(50);
    const Bytes sample = kr::sim::saveWorld(scenario.world);
    // The target is the same match further on, so anything a failed load applied would show in its hash.
    run.advance(50);
    const std::uint64_t before = kr::content::testing::stateHash(scenario.world);
    const Bytes targetBytes = kr::sim::saveWorld(scenario.world);

    Mutator mutator(0xB17'F11BULL);
    int refused = 0;
    for (int round = 0; round < 600; ++round) {
        const Bytes mutated = mutator.mutate(sample);
        INFO("round " << round);
        const kr::core::ReadError error = kr::sim::loadWorld(mutated, scenario.world);
        if (error == kr::core::ReadError::None) {
            // Accepted: put the target back for the next round.
            REQUIRE(kr::sim::loadWorld(targetBytes, scenario.world) == kr::core::ReadError::None);
            continue;
        }
        ++refused;
        REQUIRE(kr::content::testing::stateHash(scenario.world) == before);
        REQUIRE(kr::sim::saveWorld(scenario.world) == targetBytes);
    }
    CHECK(refused > 0);
}
