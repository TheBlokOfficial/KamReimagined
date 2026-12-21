// The per-tick turn gate of a network match: a host (with an AI hand) and a guest, each a world loaded from
// the same start snapshot, must hold the same state at every tick, and the host must never run a tick the
// guest's reports do not allow, however slowly the guest ticks.
#include "../content/scenario_support.hpp"
#include "../support/rejoin_key_source.hpp"
#include "guest_start.hpp"
#include "match_pacer.hpp"

#include <kr/content/match_assembly.hpp>
#include <kr/content/start_snapshot.hpp>
#include <kr/game/autosave.hpp>
#include <kr/host/controller_set.hpp>
#include <kr/host/host.hpp>
#include <kr/host/peer_router.hpp>
#include <kr/host/start_snapshot_wire.hpp>
#include <kr/host/turn_inbox.hpp>
#include <kr/host/turn_save.hpp>
#include <kr/net/loopback.hpp>
#include <kr/net/message.hpp>
#include <kr/sim/command.hpp>
#include <kr/sim/command_codec.hpp>
#include <kr/sim/world_save.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <vector>

namespace {

    using kr::content::testing::scenarioData;
    using kr::content::testing::stateHash;
    using kr::game::MatchPacer;

    constexpr std::uint64_t kSeed = 20240229;
    constexpr std::uint64_t kFingerprint = 0x0123'4567'89AB'CDEFU;
    constexpr std::uint32_t kMapHash = 0x5EED'F00DU;
    constexpr std::uint32_t kDelay = 2;
    constexpr std::uint64_t kTicks = 120;
    constexpr kr::net::PeerId kHostPeer = 0;
    constexpr kr::net::PeerId kOwnPlayer = 1;
    constexpr kr::net::PeerId kGuestPeer = 2;
    constexpr std::uint8_t kSchoolType = 13; // houses.json id

    // One hand's scripted input, found in the start world: its first group walks back and forth, its first
    // house gets a school plan.
    struct HandScript {
        std::uint8_t hand = 0;
        kr::sim::EntityId<kr::sim::Group> group;
        kr::sim::TilePos origin;
        kr::sim::TilePos housePlan;
    };

    std::optional<HandScript> scriptFor(const kr::sim::World& world, std::uint8_t hand) {
        std::optional<HandScript> script;
        world.groups().forEach([&](auto id, const kr::sim::Group& group) {
            if (!script && group.owner == hand && !group.members.empty()) {
                script = HandScript{.hand = hand,
                                    .group = id,
                                    .origin = world.units().get(group.members.front())->tile,
                                    .housePlan = {}};
            }
        });
        bool housed = false;
        world.houses().forEach([&](auto, const kr::sim::House& house) {
            if (script && !housed && house.owner == hand) {
                script->housePlan = {house.x + 6, house.y + 3};
                housed = true;
            }
        });
        return script;
    }

    // What the hand sends before its machine's tick `tick`; nothing on most ticks.
    std::optional<kr::sim::Command> scripted(const HandScript& script, std::uint64_t tick) {
        if (tick == 2) {
            return kr::sim::PlaceHousePlan{kSchoolType, script.housePlan.x, script.housePlan.y};
        }
        if (tick % 9 == 1) {
            const std::int32_t dx = (tick / 9) % 2 == 0 ? 4 : -2;
            return kr::sim::OrderGroupWalk{
                script.group, kr::sim::TilePos{script.origin.x + dx, script.origin.y}, std::nullopt};
        }
        return std::nullopt;
    }

    struct Machine {
        kr::sim::World world;
        kr::host::TurnInbox inbox;
        std::vector<kr::content::CommandLogEntry> log;
        std::uint32_t nextSeq = 0;
        std::uint64_t issuedFor = ~std::uint64_t{0}; // the last tick whose input was sent

        explicit Machine(kr::sim::World loaded) : world(std::move(loaded)), inbox(world.tickCount()) {}
    };

    MatchPacer::TickHooks hooksLogging(Machine& machine) {
        MatchPacer::TickHooks hooks;
        hooks.log = &machine.log;
        return hooks;
    }

    kr::content::LoadStartSnapshotResult loadFrom(const kr::content::StartSnapshot& snapshot) {
        return kr::content::loadStartSnapshot(snapshot, scenarioData()->sim, kFingerprint, kMapHash);
    }

    void send(kr::net::Transport& end, kr::net::PeerId to, Machine& machine, const HandScript& script) {
        if (machine.issuedFor == machine.world.tickCount()) {
            return;
        }
        machine.issuedFor = machine.world.tickCount();
        if (const auto command = scripted(script, machine.world.tickCount())) {
            REQUIRE(end.send(to, kr::net::encodeMessage(
                                     kr::net::Intent{.clientSeq = machine.nextSeq++, .command = *command})));
        }
    }

}

TEST_CASE("a host with an AI hand and a guest hold the same state at every tick and the host never outruns "
          "the guest",
          "[game][net][determinism]") {
    const auto* data = scenarioData();
    const char* remakeDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (data == nullptr || remakeDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set or the packs are not built");
    }
    // The guest ticks once every `guestPeriod` rounds: 1 keeps up, 3 lags behind and gates the host.
    const std::uint64_t guestPeriod = GENERATE(std::uint64_t{1}, std::uint64_t{3});
    INFO("guest period " << guestPeriod);

    kr::content::MatchRequest request;
    request.mapPath =
        std::filesystem::path(remakeDir) / "Campaigns" / "The Shattered Kingdom" / "TSK19" / "TSK19.map";
    request.seed = kSeed;
    auto assembled =
        kr::content::assembleMatch(request, data->sim, data->import, kr::content::testing::testLogger());
    INFO(assembled.error);
    REQUIRE(assembled.ok());
    const kr::content::StartSnapshot snapshot =
        kr::content::packStartSnapshot(*assembled.setup, kFingerprint, "TSK19", kMapHash);
    auto hostLoad = loadFrom(snapshot);
    auto guestLoad = loadFrom(snapshot);
    REQUIRE(hostLoad.ok());
    REQUIRE(guestLoad.ok());
    Machine host(std::move(*hostLoad.world));
    Machine guest(std::move(*guestLoad.world));
    REQUIRE(stateHash(host.world) == stateHash(guest.world));

    // The host's own player is the mission's human hand; the guest plays another hand the mission has.
    const std::uint8_t hostHand = assembled.setup->localHand;
    std::optional<HandScript> hostScript = scriptFor(host.world, hostHand);
    std::optional<HandScript> guestScript;
    std::uint8_t guestHand = hostHand;
    // A mission has one human hand, so the guest takes over a computer hand that has a group: the controller
    // and the guest then both command it, which the turns must order the same on both machines.
    for (std::uint8_t hand = 0; hand < kr::content::kMaxPlayers && !guestScript; ++hand) {
        if (hand != hostHand) {
            guestScript = scriptFor(host.world, hand);
            guestHand = hand;
        }
    }
    REQUIRE(hostScript);
    REQUIRE(guestScript);

    auto ownLink = kr::net::makeLoopbackPair(kHostPeer, kOwnPlayer);
    auto guestLink = kr::net::makeLoopbackPair(kHostPeer, kGuestPeer);
    kr::host::Host hostSide(kr::host::TurnScheduler(kDelay, host.world.tickCount()));
    hostSide.addPeer(*ownLink.first, kOwnPlayer, hostHand);
    hostSide.addPeer(*guestLink.first, kGuestPeer, guestHand, true);
    hostSide.setControllers(kr::host::makeControllers(assembled.setup->aiSetups, data->sim.aiTactics));
    REQUIRE(hostSide.savedControllers().size() > 0);
    hostSide.runControllers(host.world); // before the first tick of a new match

    MatchPacer hostPacer = MatchPacer::forHost(hostSide, host.inbox, *ownLink.first, *ownLink.second);
    MatchPacer guestPacer = MatchPacer::forPeer(guest.inbox, *guestLink.second, kHostPeer);

    std::vector<std::uint64_t> hostHashes{stateHash(host.world)};
    std::uint64_t gated = 0;
    std::uint64_t compared = 0;
    for (std::uint64_t round = 0; guest.world.tickCount() < kTicks; ++round) {
        REQUIRE(round < kTicks * 20);

        send(*ownLink.second, kHostPeer, host, *hostScript);
        const std::uint64_t hostTick = host.world.tickCount();
        hostPacer.deliverTurns(hostTick, false);
        if (hostPacer.mayTick(hostTick)) {
            // The guest has reported at most as many ticks as it has run: the host may be D ticks ahead.
            CHECK(hostTick <= guest.world.tickCount() + kDelay);
            hostPacer.runTick(host.world, hooksLogging(host));
            hostHashes.push_back(stateHash(host.world));
        } else {
            ++gated;
        }
        // The lobby's router reads the guest's endpoint and feeds the host.
        hostSide.poll(*guestLink.first);

        if (round % guestPeriod != 0) {
            continue;
        }
        for (const kr::net::Received& received : guestLink.second->poll()) {
            REQUIRE(received.kind == kr::net::ReceivedKind::Data);
            const auto message = kr::net::decodeMessage(received.bytes);
            REQUIRE(message);
            if (auto* bundle = std::get_if<kr::net::TurnBundle>(&*message)) {
                static_cast<void>(guestPacer.pushTurn(*bundle));
            }
        }
        send(*guestLink.second, kHostPeer, guest, *guestScript);
        const std::uint64_t guestTick = guest.world.tickCount();
        if (guestPacer.mayTick(guestTick)) {
            REQUIRE(guestTick < hostHashes.size());
            guestPacer.runTick(guest.world, hooksLogging(guest));
            CHECK(guest.world.tickCount() <= host.world.tickCount());
            CHECK(stateHash(guest.world) == hostHashes[guest.world.tickCount()]);
            ++compared;
        }
    }

    CHECK(compared == kTicks);
    CHECK(host.log.size() >= guest.log.size());
    CHECK(std::equal(guest.log.begin(), guest.log.end(), host.log.begin()));
    CHECK(stateHash(host.world) != hostHashes.front());
    if (guestPeriod > 1) {
        CHECK(gated > 0); // the lagging guest did hold the host back
    }
}

namespace {

    // A host and one paced guest over loopback, both worlds from the same scenario file; the guest ticks
    // once every `guestPeriod` rounds and stops ticking when the host's DesyncNotice reaches it.
    struct DesyncRun {
        Machine host;
        Machine guest;
        kr::net::LoopbackPair ownLink = kr::net::makeLoopbackPair(kHostPeer, kOwnPlayer);
        kr::net::LoopbackPair guestLink = kr::net::makeLoopbackPair(kHostPeer, kGuestPeer);
        kr::host::Host hostSide;
        MatchPacer hostPacer;
        MatchPacer guestPacer;
        std::optional<kr::net::DesyncNotice> guestNotice;
        std::uint64_t guestHashes = 0;

        static kr::sim::World worldOf(kr::content::Scenario&& scenario) { return std::move(scenario.world); }

        DesyncRun()
            : host(worldOf(kr::content::testing::loadTestScenario("ai_cycle_tick_per_hand"))),
              guest(worldOf(kr::content::testing::loadTestScenario("ai_cycle_tick_per_hand"))),
              hostSide(kr::host::TurnScheduler(kDelay, host.world.tickCount())),
              hostPacer(MatchPacer::forHost(hostSide, host.inbox, *ownLink.first, *ownLink.second)),
              guestPacer(MatchPacer::forPeer(guest.inbox, *guestLink.second, kHostPeer)) {
            REQUIRE(stateHash(host.world) == stateHash(guest.world));
            hostSide.addPeer(*ownLink.first, kOwnPlayer, 0);
            hostSide.addPeer(*guestLink.first, kGuestPeer, 1, true);
        }

        // One round: the host first, then, every `guestPeriod`-th round, the guest.
        void round(std::uint64_t index, std::uint64_t guestPeriod, std::uint64_t forgedTick) {
            const std::uint64_t hostTick = host.world.tickCount();
            hostPacer.deliverTurns(hostTick, false);
            if (hostPacer.mayTick(hostTick)) {
                hostPacer.runTick(host.world, {});
            }
            hostSide.poll(*guestLink.first);
            if (index % guestPeriod != 0) {
                return;
            }
            for (const kr::net::Received& received : guestLink.second->poll()) {
                const auto message = kr::net::decodeMessage(received.bytes);
                REQUIRE(message);
                if (auto* bundle = std::get_if<kr::net::TurnBundle>(&*message)) {
                    static_cast<void>(guestPacer.pushTurn(*bundle));
                } else if (const auto* notice = std::get_if<kr::net::DesyncNotice>(&*message)) {
                    guestNotice = *notice;
                }
            }
            if (guestNotice || !guestPacer.mayTick(guest.world.tickCount())) {
                return;
            }
            MatchPacer::TickHooks hooks;
            hooks.hashOverride = [&](std::uint64_t ticks, std::uint64_t hash) {
                ++guestHashes;
                return ticks == forgedTick ? hash ^ 1U : hash;
            };
            guestPacer.runTick(guest.world, hooks);
        }
    };

}

TEST_CASE("a guest hash that differs at one tick freezes the host and the guest at that tick",
          "[game][net][determinism]") {
    DesyncRun run;
    constexpr std::uint64_t kForged = 30;
    for (std::uint64_t index = 0; index < 400; ++index) {
        run.round(index, 1, kForged);
    }
    REQUIRE(run.hostSide.desynced());
    const std::vector<kr::net::DesyncNotice> found = run.hostSide.takeDesyncs();
    REQUIRE(found.size() == 1);
    CHECK(found.front().ticks == kForged);
    CHECK(found.front().peer == kGuestPeer);
    CHECK(found.front().hostHash != found.front().peerHash);
    CHECK(found.front().peerHash == (found.front().hostHash ^ 1U));

    // The guest was told the same and stopped; neither world ran on, though rounds went by.
    REQUIRE(run.guestNotice);
    CHECK(run.guestNotice->ticks == kForged);
    CHECK(run.guestNotice->hostHash == found.front().hostHash);
    CHECK(run.guestNotice->peerHash == found.front().peerHash);
    CHECK_FALSE(run.hostPacer.mayTick(run.host.world.tickCount()));
    CHECK(run.host.world.tickCount() >= kForged);
    CHECK(run.host.world.tickCount() <= kForged + kDelay + 1);
    CHECK(run.guest.world.tickCount() >= kForged);
    CHECK(run.guest.world.tickCount() <= run.host.world.tickCount());
}

TEST_CASE("hashes that agree over several exchanges, with a lagging guest, never raise a desync",
          "[game][net][determinism]") {
    DesyncRun run;
    for (std::uint64_t index = 0; run.guest.world.tickCount() < 100; ++index) {
        REQUIRE(index < 2000);
        run.round(index, 2, ~std::uint64_t{0});
    }
    CHECK(run.guestHashes == 10);
    CHECK_FALSE(run.hostSide.desynced());
    CHECK(run.hostSide.takeDesyncs().empty());
    CHECK_FALSE(run.guestNotice);
}

namespace {

    // What a hand of the D-change run sends before its machine's tick `tick`: its group walks back and forth.
    void sendWalk(kr::net::Transport& end, Machine& machine, const HandScript& script) {
        const std::uint64_t tick = machine.world.tickCount();
        if (machine.issuedFor == tick) {
            return;
        }
        machine.issuedFor = tick;
        if (tick % 5 == 1) {
            const std::int32_t dx = (tick / 5) % 2 == 0 ? 3 : 0;
            const kr::sim::Command walk = kr::sim::OrderGroupWalk{
                script.group, kr::sim::TilePos{script.origin.x + dx, script.origin.y}, std::nullopt};
            REQUIRE(end.send(kHostPeer, kr::net::encodeMessage(kr::net::Intent{.clientSeq = machine.nextSeq++,
                                                                               .command = walk})));
        }
    }

}

TEST_CASE("a D raised and lowered mid-run keeps every turn on its tick and the host and the guest in step",
          "[game][net][determinism]") {
    constexpr std::uint64_t kRaiseAt = 40;
    constexpr std::uint64_t kLowerAt = 80;
    constexpr std::uint64_t kRun = 140;
    Machine host(DesyncRun::worldOf(kr::content::testing::loadTestScenario("ai_cycle_tick_per_hand")));
    Machine guest(DesyncRun::worldOf(kr::content::testing::loadTestScenario("ai_cycle_tick_per_hand")));
    REQUIRE(stateHash(host.world) == stateHash(guest.world));
    // The scenario's hands 1 and 2 each have a group: the host's player commands one, the guest the other.
    const std::optional<HandScript> hostScript = scriptFor(host.world, 1);
    const std::optional<HandScript> guestScript = scriptFor(guest.world, 2);
    REQUIRE(hostScript);
    REQUIRE(guestScript);

    auto ownLink = kr::net::makeLoopbackPair(kHostPeer, kOwnPlayer);
    auto guestLink = kr::net::makeLoopbackPair(kHostPeer, kGuestPeer);
    kr::host::Host hostSide(kr::host::TurnScheduler(kDelay, host.world.tickCount()));
    hostSide.addPeer(*ownLink.first, kOwnPlayer, 1);
    hostSide.addPeer(*guestLink.first, kGuestPeer, 2, true);
    MatchPacer hostPacer = MatchPacer::forHost(hostSide, host.inbox, *ownLink.first, *ownLink.second);
    MatchPacer guestPacer = MatchPacer::forPeer(guest.inbox, *guestLink.second, kHostPeer);

    std::vector<std::uint64_t> hostHashes{stateHash(host.world)};
    std::uint64_t compared = 0;
    for (std::uint64_t round = 0; guest.world.tickCount() < kRun; ++round) {
        REQUIRE(round < kRun * 20);

        sendWalk(*ownLink.second, host, *hostScript);
        const std::uint64_t hostTick = host.world.tickCount();
        hostPacer.deliverTurns(hostTick, false);
        if (hostPacer.mayTick(hostTick)) {
            // The gate holds with the D of the moment, also right after it shrank.
            CHECK(hostTick <= guest.world.tickCount() + hostSide.scheduler().delay());
            hostPacer.runTick(host.world, hooksLogging(host));
            hostHashes.push_back(stateHash(host.world));
            // Between two ticks, as the session does: 1000 ms gives ceil(10 x 1240 / 2000) = 7, 0 ms gives 2.
            if (host.world.tickCount() == kRaiseAt) {
                CHECK(hostSide.adjustDelay(1000));
                CHECK(hostSide.scheduler().delay() == 7);
            } else if (host.world.tickCount() == kLowerAt) {
                CHECK(hostSide.adjustDelay(0));
                CHECK(hostSide.scheduler().delay() == 2);
            }
        }
        hostSide.poll(*guestLink.first);

        // The guest lags, ticking every other round, so the gate and the sealed horizon both matter.
        if (round % 2 != 0) {
            continue;
        }
        for (const kr::net::Received& received : guestLink.second->poll()) {
            const auto message = kr::net::decodeMessage(received.bytes);
            REQUIRE(message);
            if (auto* bundle = std::get_if<kr::net::TurnBundle>(&*message)) {
                // Keys stay gapless and unique across both changes, so no turn is refused.
                CHECK(guestPacer.pushTurn(*bundle));
            }
        }
        sendWalk(*guestLink.second, guest, *guestScript);
        const std::uint64_t guestTick = guest.world.tickCount();
        if (guestPacer.mayTick(guestTick)) {
            REQUIRE(guestTick < hostHashes.size());
            guestPacer.runTick(guest.world, hooksLogging(guest));
            CHECK(stateHash(guest.world) == hostHashes[guest.world.tickCount()]);
            ++compared;
        }
    }

    CHECK(compared == kRun);
    CHECK(host.log.size() >= guest.log.size());
    CHECK(std::equal(guest.log.begin(), guest.log.end(), host.log.begin()));
    // Commands ran under each D: before the raise, at 7 and after the drop back to 2.
    const auto ranBetween = [&](std::uint64_t from, std::uint64_t to) {
        return std::ranges::any_of(guest.log, [&](const kr::content::CommandLogEntry& entry) {
            return entry.tick >= from && entry.tick < to;
        });
    };
    CHECK(ranBetween(0, kRaiseAt));
    CHECK(ranBetween(kRaiseAt + 7, kLowerAt));
    CHECK(ranBetween(kLowerAt + 7, kRun));
    CHECK_FALSE(hostSide.adjustDelay(0)); // already 2: nothing changes
}

TEST_CASE("A multiplayer host save preserves the live and replayed turns through 600 more ticks",
          "[game][net][save][determinism]") {
    const auto* data = scenarioData();
    const char* remakeDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (data == nullptr || remakeDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set or the packs are not built");
    }
    constexpr std::uint32_t kSaveDelay = 3;
    constexpr std::uint64_t kSaveTick = 8;
    constexpr std::uint64_t kLastTick = kSaveTick + 600;
    constexpr std::string_view kMapName = "Across the Desert";
    const bool gated = GENERATE(true, false);
    CAPTURE(gated);

    auto scenario = kr::content::testing::loadTestScenario("ai_cycle_tick_per_hand");
    kr::content::SaveFile save;
    save.header.rulesFingerprint = kFingerprint;
    save.header.gameTicks = kSaveTick;
    save.header.localHand = 1;
    save.session.localHand = 1;
    save.session.look = std::move(scenario.look);
    save.session.seed = scenario.world.seed();
    save.startSnapshot = kr::sim::saveWorld(scenario.world);
    Machine host(std::move(scenario.world));
    Machine guest(DesyncRun::worldOf(kr::content::testing::loadTestScenario("ai_cycle_tick_per_hand")));
    const auto hostScript = scriptFor(host.world, 1);
    const auto guestScript = scriptFor(guest.world, 2);
    REQUIRE(hostScript);
    REQUIRE(guestScript);

    auto ownLink = kr::net::makeLoopbackPair(kHostPeer, kOwnPlayer);
    auto guestLink = kr::net::makeLoopbackPair(kHostPeer, kGuestPeer);
    kr::host::Host hostSide(kr::host::TurnScheduler(kSaveDelay, host.world.tickCount()));
    hostSide.addPeer(*ownLink.first, kOwnPlayer, 1);
    hostSide.addPeer(*guestLink.first, kGuestPeer, 2, true);
    auto hostPacer = MatchPacer::forHost(hostSide, host.inbox, *ownLink.first, *ownLink.second);
    auto guestPacer = MatchPacer::forPeer(guest.inbox, *guestLink.second, kHostPeer);
    const auto dir = std::filesystem::temp_directory_path() / "SavesMP";
    const auto path = dir / (std::string(kr::game::kPausedSaveName) + ".krsave");
    std::vector<std::uint64_t> hostHashes{stateHash(host.world)};
    std::size_t compared = 0;
    bool saved = false;
    for (std::uint64_t round = 0; guest.world.tickCount() < kLastTick; ++round) {
        REQUIRE(round < 3 * kLastTick);
        const std::uint64_t tick = host.world.tickCount();
        hostSide.poll(*guestLink.first);
        if (tick == kSaveTick && !saved) {
            REQUIRE(hostSide.mayRun(tick) == !gated);
            // Both players have sent a fresh intent. The local end is polled by the save, while the
            // guest's packet is still waiting for the router when the file is written.
            REQUIRE(ownLink.second->send(
                kHostPeer,
                kr::net::encodeMessage(kr::net::Intent{
                    .clientSeq = host.nextSeq++, .command = kr::sim::OrderGroupHalt{hostScript->group}})));
            REQUIRE(guestLink.second->send(
                kHostPeer,
                kr::net::encodeMessage(kr::net::Intent{
                    .clientSeq = guest.nextSeq++, .command = kr::sim::OrderGroupHalt{guestScript->group}})));
            hostPacer.sealForSave(host.world, {});
            CHECK(host.world.tickCount() == tick);
            CHECK(hostPacer.mayTick(tick) == !gated);
            REQUIRE_FALSE(host.world.pendingCommands().empty());
            save.commandLog = host.log;
            save.world = kr::sim::saveWorld(host.world);
            save.turns = kr::host::saveTurns(hostSide.scheduler(), host.inbox, tick);
            save.session.netMatch = {.mapKey = std::string(kMapName),
                                     .mapHash = kMapHash,
                                     .stateHash = stateHash(host.world),
                                     .hands = {{.hand = 1, .location = 1, .name = "Host", .inMatch = true},
                                               {.hand = 2, .location = 2, .name = "Guest", .inMatch = true}}};
            REQUIRE(kr::game::writeNamedSave(dir, std::string(kr::game::kPausedSaveName), save));
            saved = true;
        }
        if (tick < kLastTick) {
            sendWalk(*ownLink.second, host, *hostScript);
            hostPacer.deliverTurns(tick, false);
            if (hostPacer.mayTick(tick)) {
                hostPacer.runTick(host.world, hooksLogging(host));
                hostHashes.push_back(stateHash(host.world));
            }
        }
        for (const kr::net::Received& received : guestLink.second->poll()) {
            const auto message = kr::net::decodeMessage(received.bytes);
            REQUIRE(message);
            REQUIRE(std::holds_alternative<kr::net::TurnBundle>(*message));
            REQUIRE(guestPacer.pushTurn(std::get<kr::net::TurnBundle>(*message)));
        }
        const std::uint64_t guestTick = guest.world.tickCount();
        if (gated && !saved && guestTick == kSaveTick - kSaveDelay - 1) {
            continue;
        }
        // Leave T+1 empty while the host intent sent at T seals into T+2.
        if (guestTick != kSaveTick - 2) {
            sendWalk(*guestLink.second, guest, *guestScript);
        }
        if (guestPacer.mayTick(guestTick)) {
            guestPacer.runTick(guest.world, hooksLogging(guest));
            if (guest.world.tickCount() > kSaveTick && guest.world.tickCount() % 10 == 0) {
                REQUIRE(guest.world.tickCount() < hostHashes.size());
                CHECK(stateHash(guest.world) == hostHashes[guest.world.tickCount()]);
                ++compared;
            }
        }
    }
    REQUIRE(saved);
    CHECK(compared == 60);
    hostSide.poll(*guestLink.first);
    CHECK_FALSE(hostSide.desynced());
    CHECK(host.log == guest.log);

    auto loaded = kr::content::loadSave(path, data->sim, kFingerprint);
    REQUIRE(loaded.status == kr::content::SaveStatus::Ok);
    auto& replay = *loaded.world;
    CHECK(loaded.save->session.netMatch.stateHash == stateHash(replay));
    CHECK(loaded.save->turns.delay == kSaveDelay);
    CHECK(loaded.save->turns.sealedAhead == kSaveDelay - 1);
    const auto loggedAtSave =
        std::ranges::lower_bound(host.log, kSaveTick, {}, &kr::content::CommandLogEntry::tick);
    REQUIRE(loggedAtSave != host.log.end());
    REQUIRE(loggedAtSave->tick == kSaveTick);
    CHECK(kr::sim::encodeCommands(replay.pendingCommands()) == loggedAtSave->commands);
    std::size_t cursor = static_cast<std::size_t>(loggedAtSave - host.log.begin());
    auto restored = kr::host::restoreTurns(loaded.save->turns, kSaveTick);
    for (std::uint64_t tick = kSaveTick; tick < kLastTick; ++tick) {
        if (tick > kSaveTick) {
            REQUIRE(kr::content::enqueueLoggedCommands(replay, host.log, cursor));
            if (tick <= kSaveTick + loaded.save->turns.sealedAhead) {
                const auto turn = restored.inbox.take(tick);
                REQUIRE(turn);
                CHECK(kr::sim::encodeCommands(replay.pendingCommands()) ==
                      kr::sim::encodeCommands(turn->commands));
            }
        }
        replay.tick();
        if (replay.tickCount() % 10 == 0) {
            CHECK(stateHash(replay) == hostHashes[replay.tickCount()]);
        }
    }
    CHECK(cursor == host.log.size());
    CHECK(stateHash(replay) == hostHashes.back());

    auto ownerLobby = kr::net::makeLoopbackPair(kHostPeer, kOwnPlayer);
    auto guestLobby = kr::net::makeLoopbackPair(kHostPeer, kGuestPeer);
    kr::host::LobbyRoom room(kOwnPlayer, {}, kSeed, kr::testing::testRejoinKeys());
    room.acceptAnyBuild();
    kr::host::PeerRouter router(room, kOwnPlayer);
    REQUIRE(room.addPeer(*ownerLobby.first, kOwnPlayer));
    REQUIRE(room.addPeer(*guestLobby.first, kGuestPeer));
    router.addLocal(*ownerLobby.first, kOwnPlayer);
    router.addLocal(*guestLobby.first, kGuestPeer);
    const auto sendToRoom = [](kr::net::Transport& transport, const kr::net::Message& message) {
        REQUIRE(transport.send(kHostPeer, kr::net::encodeMessage(message)));
    };
    sendToRoom(*ownerLobby.second, kr::net::LobbyJoin{.name = "Host"});
    sendToRoom(*guestLobby.second, kr::net::LobbyJoin{.name = "Guest"});
    router.poll(0);
    const kr::host::LobbySave description =
        kr::host::describeSave(std::string(kr::game::kPausedSaveName), *loaded.save);
    room.setOfferedSaves({description.name});
    sendToRoom(*ownerLobby.second,
               kr::net::LobbyRequest{.kind = kr::net::LobbyRequestKind::SetSave, .text = description.name});
    router.poll(1);
    REQUIRE(room.takeSaveRequest() == description.name);
    REQUIRE(room.enterSaveMode(description));
    sendToRoom(*guestLobby.second,
               kr::net::LobbyRequest{.kind = kr::net::LobbyRequestKind::SetReady, .value = 1});
    router.poll(2);
    sendToRoom(*ownerLobby.second, kr::net::LobbyRequest{.kind = kr::net::LobbyRequestKind::Start});
    router.poll(3);
    REQUIRE(router.phase() == kr::host::RouterPhase::Start);
    REQUIRE(room.matchStart());
    CHECK(room.matchStart()->inputDelay == kSaveDelay);

    const bool badHash = GENERATE(false, true);
    if (badHash) {
        save.session.netMatch.stateHash ^= 1U;
        REQUIRE(kr::game::writeNamedSave(dir, std::string(kr::game::kPausedSaveName), save));
        const auto bad =
            kr::host::loadSavedMatchStart(path, description, *room.matchStart(), {}, data->sim, kFingerprint);
        REQUIRE_FALSE(bad.match);
        CHECK(bad.failure == kr::net::StartFailedReason::StateHash);
        router.abortStart(bad.failure);
        CHECK(router.phase() == kr::host::RouterPhase::Lobby);
        REQUIRE_FALSE(room.started());
        bool aborted = false;
        for (const auto& packet : guestLobby.second->poll()) {
            const auto message = kr::net::decodeMessage(packet.bytes);
            REQUIRE(message);
            CHECK_FALSE(std::holds_alternative<kr::net::MatchSnapshot>(*message));
            if (const auto* refusal = std::get_if<kr::net::StartAborted>(&*message)) {
                aborted = true;
                CHECK(refusal->failure == kr::net::StartFailedReason::StateHash);
            }
        }
        CHECK(aborted);
        return;
    }

    auto resume =
        kr::host::loadSavedMatchStart(path, description, *room.matchStart(), {}, data->sim, kFingerprint);
    REQUIRE(resume.match);
    auto& resumed = *resume.match;
    Machine resumedHost(std::move(resumed.world));
    CHECK(stateHash(resumedHost.world) == save.session.netMatch.stateHash);
    resumedHost.inbox = std::move(resumed.turns.inbox);
    resumedHost.log = std::move(resumed.save.commandLog);
    kr::host::Host continuedHost(std::move(resumed.turns.scheduler));
    continuedHost.restoreTurnHistory(resumedHost.inbox);
    CHECK(continuedHost.ringLowKey() == kSaveTick + 1);
    continuedHost.addPeer(*ownLink.first, kOwnPlayer, 1);
    REQUIRE(router.startMatch(continuedHost, std::move(resumed.snapshot)));
    std::optional<kr::net::MatchStart> guestStart;
    std::optional<kr::net::MatchSnapshot> guestSnapshot;
    for (const auto& packet : guestLobby.second->poll()) {
        auto message = kr::net::decodeMessage(packet.bytes);
        REQUIRE(message);
        if (auto* start = std::get_if<kr::net::MatchStart>(&*message)) {
            guestStart = std::move(*start);
        } else if (auto* snapshot = std::get_if<kr::net::MatchSnapshot>(&*message)) {
            guestSnapshot = std::move(*snapshot);
        }
    }
    REQUIRE(guestStart);
    REQUIRE(guestSnapshot);
    REQUIRE(guestSnapshot->turns.size() == 2);
    CHECK(guestSnapshot->turns[0].commands.empty());
    CHECK(guestSnapshot->turns[1].commands.size() == 1);
    const kr::content::MapEntry map{.name = std::string(kMapName),
                                    .mapPath = std::filesystem::path(remakeDir) / "MapsMP" / kMapName /
                                               (std::string(kMapName) + ".map"),
                                    .texts = {},
                                    .locations = {}};
    auto guestLoad = kr::game::loadGuestStart(
        *guestStart, *guestSnapshot, kGuestPeer, std::span(&map, 1), [](const auto&) { return kMapHash; },
        data->sim, data->import, kFingerprint, kr::content::testing::testLogger());
    INFO(guestLoad.detail);
    REQUIRE(guestLoad.match);
    Machine resumedGuest(std::move(guestLoad.match->world));
    resumedGuest.inbox = std::move(guestLoad.match->inbox);
    CHECK(stateHash(resumedGuest.world) == save.session.netMatch.stateHash);
    sendToRoom(*guestLobby.second, kr::net::MatchLoaded{.startId = guestStart->startId});
    router.poll(4);
    REQUIRE(router.phase() == kr::host::RouterPhase::Match);
    CHECK(continuedHost.mayRun(kSaveTick + kSaveDelay));
    REQUIRE_FALSE(continuedHost.mayRun(kSaveTick + kSaveDelay + 1));

    auto resumedPacer =
        MatchPacer::forHost(continuedHost, resumedHost.inbox, *ownLink.first, *ownLink.second);
    auto resumedGuestPacer = MatchPacer::forPeer(resumedGuest.inbox, *guestLobby.second, kHostPeer);
    std::vector<std::uint64_t> resumedHashes;
    for (std::uint64_t tick = kSaveTick; tick < kLastTick; ++tick) {
        router.poll(5 + tick);
        sendWalk(*ownLink.second, resumedHost, *hostScript);
        sendWalk(*guestLobby.second, resumedGuest, *guestScript);
        resumedPacer.deliverTurns(tick, false);
        REQUIRE(resumedPacer.mayTick(tick));
        resumedPacer.runTick(resumedHost.world, hooksLogging(resumedHost));
        for (const auto& packet : guestLobby.second->poll()) {
            auto message = kr::net::decodeMessage(packet.bytes);
            REQUIRE(message);
            if (auto* turn = std::get_if<kr::net::TurnBundle>(&*message)) {
                REQUIRE(resumedGuestPacer.pushTurn(std::move(*turn)));
            }
        }
        REQUIRE(resumedGuestPacer.mayTick(tick));
        resumedGuestPacer.runTick(resumedGuest.world, hooksLogging(resumedGuest));
        if (resumedHost.world.tickCount() % 10 == 0) {
            const std::uint64_t hash = stateHash(resumedHost.world);
            CHECK(stateHash(resumedGuest.world) == hash);
            resumedHashes.push_back(hash);
        }
    }
    router.poll(5 + kLastTick);
    CHECK_FALSE(continuedHost.desynced());
    REQUIRE(resumedGuest.log.size() >= 2);
    CHECK(resumedGuest.log[0].tick == kSaveTick);
    CHECK(resumedGuest.log[0].commands == loggedAtSave->commands);
    CHECK(resumedGuest.log[1].tick == kSaveTick + 2);
    CHECK(resumedGuest.log[1].commands == loaded.save->turns.sealed.front().commands);
    REQUIRE(std::equal(resumedGuest.log.begin(), resumedGuest.log.end(),
                       resumedHost.log.begin() + static_cast<std::ptrdiff_t>(loaded.save->commandLog.size()),
                       resumedHost.log.end()));

    auto resumedReplay = kr::content::loadSave(path, data->sim, kFingerprint);
    REQUIRE(resumedReplay.world);
    cursor = loaded.save->commandLog.size() + 1; // turn T is already in the saved world's queue
    std::size_t sample = 0;
    while (resumedReplay.world->tickCount() < kLastTick) {
        REQUIRE(kr::content::enqueueLoggedCommands(*resumedReplay.world, resumedHost.log, cursor));
        resumedReplay.world->tick();
        if (resumedReplay.world->tickCount() % 10 == 0) {
            CHECK(stateHash(*resumedReplay.world) == resumedHashes.at(sample++));
        }
    }
    CHECK(sample == 60);
}

TEST_CASE("A guest's saves load, keep turn T and continue with that guest as host",
          "[game][net][save][determinism]") {
    const auto* data = scenarioData();
    const char* remakeDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (data == nullptr || remakeDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set or the packs are not built");
    }
    constexpr std::uint32_t kSaveDelay = 20;
    constexpr std::uint64_t kRunOn = 200;
    constexpr std::string_view kMapName = "Across the Desert";
    const auto dir = std::filesystem::temp_directory_path() / "SavesMP";
    const std::string name = "guest";
    const auto path = dir / (name + ".krsave");

    auto scenario = kr::content::testing::loadTestScenario("ai_cycle_tick_per_hand");
    kr::content::SaveFile save;
    save.header.rulesFingerprint = kFingerprint;
    save.header.localHand = 2;
    save.session.localHand = 2;
    save.session.look = std::move(scenario.look);
    save.session.seed = scenario.world.seed();
    save.startSnapshot = kr::sim::saveWorld(scenario.world);
    Machine host(std::move(scenario.world));
    Machine guest(DesyncRun::worldOf(kr::content::testing::loadTestScenario("ai_cycle_tick_per_hand")));
    const auto hostScript = scriptFor(host.world, 1);
    const auto guestScript = scriptFor(guest.world, 2);
    REQUIRE(hostScript);
    REQUIRE(guestScript);
    const auto writeGuestSave = [&](Machine& writer, kr::content::SavedTurns turns) {
        save.header.gameTicks = writer.world.tickCount();
        save.commandLog = writer.log;
        save.world = kr::sim::saveWorld(writer.world);
        save.turns = std::move(turns);
        save.session.netMatch = {.mapKey = std::string(kMapName),
                                 .mapHash = kMapHash,
                                 .stateHash = stateHash(writer.world),
                                 .hands = {{.hand = 1, .location = 1, .name = "Host", .inMatch = true},
                                           {.hand = 2, .location = 2, .name = "Guest", .inMatch = true}}};
        REQUIRE(kr::game::writeNamedSave(dir, name, save));
        auto loaded = kr::content::loadSave(path, data->sim, kFingerprint);
        REQUIRE(loaded.status == kr::content::SaveStatus::Ok);
        CHECK(loaded.save->session.netMatch.stateHash == stateHash(*loaded.world));
        return loaded;
    };

    {
        // A guest that holds no turn for its tick saves the world as is.
        auto lone = kr::net::makeLoopbackPair(kHostPeer, kGuestPeer);
        Machine idle(DesyncRun::worldOf(kr::content::testing::loadTestScenario("ai_cycle_tick_per_hand")));
        auto idlePacer = MatchPacer::forPeer(idle.inbox, *lone.second, kHostPeer);
        for (std::uint64_t key = 0; key < 5; ++key) {
            REQUIRE(idlePacer.pushTurn({.key = key, .commands = {}, .ackSeqs = {}}));
            idlePacer.runTick(idle.world, hooksLogging(idle));
        }
        idlePacer.enqueueDueTurn(idle.world, {});
        CHECK(idle.inbox.nextKey() == 5);
        const auto loaded = writeGuestSave(idle, kr::host::saveGuestTurns(idle.inbox, kSaveDelay, 5));
        CHECK(loaded.world->tickCount() == 5);
        CHECK(loaded.world->pendingCommands().empty());
        CHECK(loaded.save->turns.delay == kSaveDelay);
        CHECK(loaded.save->turns.sealedAhead == 0);
        CHECK(loaded.save->turns.sealed.empty());
    }

    // Lockstep until the guest's next turn has commands, then the guest stops and the host runs the D
    // ticks the gate allows, so the guest is at least D ticks behind.
    auto ownLink = kr::net::makeLoopbackPair(kHostPeer, kOwnPlayer);
    auto guestLink = kr::net::makeLoopbackPair(kHostPeer, kGuestPeer);
    kr::host::Host hostSide(kr::host::TurnScheduler(kSaveDelay, host.world.tickCount()));
    hostSide.addPeer(*ownLink.first, kOwnPlayer, 1);
    hostSide.addPeer(*guestLink.first, kGuestPeer, 2, true);
    auto hostPacer = MatchPacer::forHost(hostSide, host.inbox, *ownLink.first, *ownLink.second);
    auto guestPacer = MatchPacer::forPeer(guest.inbox, *guestLink.second, kHostPeer);
    std::vector<std::uint64_t> hostHashes{stateHash(host.world)};
    bool stopped = false;
    for (std::uint64_t round = 0;; ++round) {
        REQUIRE(round < 400);
        hostSide.poll(*guestLink.first);
        sendWalk(*ownLink.second, host, *hostScript);
        const std::uint64_t hostTick = host.world.tickCount();
        hostPacer.deliverTurns(hostTick, false);
        const bool hostRan = hostPacer.mayTick(hostTick);
        if (hostRan) {
            hostPacer.runTick(host.world, hooksLogging(host));
            hostHashes.push_back(stateHash(host.world));
        }
        for (const kr::net::Received& received : guestLink.second->poll()) {
            const auto message = kr::net::decodeMessage(received.bytes);
            REQUIRE(message);
            REQUIRE(guestPacer.pushTurn(std::get<kr::net::TurnBundle>(*message)));
        }
        const std::uint64_t guestTick = guest.world.tickCount();
        const auto& kept = guest.inbox.keptBundles();
        const auto due = kept.find(guestTick);
        stopped = stopped || (guestTick > 0 && due != kept.end() && !due->second.commands.empty());
        if (!stopped) {
            sendWalk(*guestLink.second, guest, *guestScript);
            REQUIRE(guestPacer.mayTick(guestTick));
            guestPacer.runTick(guest.world, hooksLogging(guest));
        } else if (!hostRan) {
            break;
        }
    }
    const std::uint64_t saveTick = guest.world.tickCount();
    const std::uint64_t ahead = host.world.tickCount() - saveTick;
    CHECK(ahead >= kSaveDelay);
    REQUIRE(guest.inbox.kept() == ahead + kSaveDelay); // the host sealed through its tick + D - 1
    const auto dueTurn = guest.inbox.keptBundles().at(saveTick);
    std::size_t laterTurnsWithCommands = 0;
    for (const auto& [key, bundle] : guest.inbox.keptBundles()) {
        laterTurnsWithCommands += key > saveTick && !bundle.commands.empty() ? 1 : 0;
    }

    // The save of GameSession::sealForSave() and savedTurns() on a guest.
    guestPacer.enqueueDueTurn(guest.world, {});
    REQUIRE(guest.world.tickCount() == saveTick);
    auto loaded = writeGuestSave(guest, kr::host::saveGuestTurns(guest.inbox, kSaveDelay, saveTick));
    CHECK(loaded.save->turns.delay == kSaveDelay);
    CHECK(loaded.save->turns.sealedAhead == ahead + kSaveDelay - 1);
    CHECK(loaded.save->turns.sealed.size() == laterTurnsWithCommands);
    CHECK(loaded.save->turns.waiting.empty());
    CHECK(kr::sim::encodeCommands(loaded.world->pendingCommands()) ==
          kr::sim::encodeCommands(dueTurn.commands));

    // The guest hosts the save; the old host joins and takes its hand by name.
    auto ownerLobby = kr::net::makeLoopbackPair(kHostPeer, kOwnPlayer);
    auto joinerLobby = kr::net::makeLoopbackPair(kHostPeer, kGuestPeer);
    kr::host::LobbyRoom room(kOwnPlayer, {}, kSeed, kr::testing::testRejoinKeys());
    room.acceptAnyBuild();
    kr::host::PeerRouter router(room, kOwnPlayer);
    REQUIRE(room.addPeer(*ownerLobby.first, kOwnPlayer));
    REQUIRE(room.addPeer(*joinerLobby.first, kGuestPeer));
    router.addLocal(*ownerLobby.first, kOwnPlayer);
    router.addLocal(*joinerLobby.first, kGuestPeer);
    const auto sendToRoom = [](kr::net::Transport& transport, const kr::net::Message& message) {
        REQUIRE(transport.send(kHostPeer, kr::net::encodeMessage(message)));
    };
    sendToRoom(*ownerLobby.second, kr::net::LobbyJoin{.name = "Guest"});
    sendToRoom(*joinerLobby.second, kr::net::LobbyJoin{.name = "Host"});
    router.poll(0);
    const kr::host::LobbySave description = kr::host::describeSave(name, *loaded.save);
    room.setOfferedSaves({description.name});
    REQUIRE(room.enterSaveMode(description));
    sendToRoom(*joinerLobby.second,
               kr::net::LobbyRequest{.kind = kr::net::LobbyRequestKind::SetReady, .value = 1});
    router.poll(1);
    sendToRoom(*ownerLobby.second, kr::net::LobbyRequest{.kind = kr::net::LobbyRequestKind::Start});
    router.poll(2);
    REQUIRE(router.phase() == kr::host::RouterPhase::Start);
    REQUIRE(room.matchStart());
    CHECK(room.matchStart()->inputDelay == kSaveDelay);

    auto resume =
        kr::host::loadSavedMatchStart(path, description, *room.matchStart(), {}, data->sim, kFingerprint);
    REQUIRE(resume.match);
    auto& resumed = *resume.match;
    Machine newHost(std::move(resumed.world));
    newHost.inbox = std::move(resumed.turns.inbox);
    newHost.log = std::move(resumed.save.commandLog);
    kr::host::Host continuedHost(std::move(resumed.turns.scheduler));
    continuedHost.restoreTurnHistory(newHost.inbox);
    auto newOwnLink = kr::net::makeLoopbackPair(kHostPeer, kOwnPlayer);
    continuedHost.addPeer(*newOwnLink.first, kOwnPlayer, 2);
    REQUIRE(router.startMatch(continuedHost, std::move(resumed.snapshot)));
    std::optional<kr::net::MatchStart> joinerStart;
    std::optional<kr::net::MatchSnapshot> joinerSnapshot;
    for (const auto& packet : joinerLobby.second->poll()) {
        auto message = kr::net::decodeMessage(packet.bytes);
        REQUIRE(message);
        if (auto* start = std::get_if<kr::net::MatchStart>(&*message)) {
            joinerStart = std::move(*start);
        } else if (auto* snapshot = std::get_if<kr::net::MatchSnapshot>(&*message)) {
            joinerSnapshot = std::move(*snapshot);
        }
    }
    REQUIRE(joinerStart);
    REQUIRE(joinerSnapshot);
    CHECK(joinerSnapshot->turns.size() == loaded.save->turns.sealedAhead);
    const kr::content::MapEntry map{.name = std::string(kMapName),
                                    .mapPath = std::filesystem::path(remakeDir) / "MapsMP" / kMapName /
                                               (std::string(kMapName) + ".map"),
                                    .texts = {},
                                    .locations = {}};
    auto joinerLoad = kr::game::loadGuestStart(
        *joinerStart, *joinerSnapshot, kGuestPeer, std::span(&map, 1), [](const auto&) { return kMapHash; },
        data->sim, data->import, kFingerprint, kr::content::testing::testLogger());
    INFO(joinerLoad.detail);
    REQUIRE(joinerLoad.match);
    CHECK(joinerLoad.match->localHand == 1);
    Machine joiner(std::move(joinerLoad.match->world));
    joiner.inbox = std::move(joinerLoad.match->inbox);
    sendToRoom(*joinerLobby.second, kr::net::MatchLoaded{.startId = joinerStart->startId});
    router.poll(3);
    REQUIRE(router.phase() == kr::host::RouterPhase::Match);

    // The saved turns reach past the old host's last tick, so up to it the resumed match must equal the
    // one the old host ran.
    auto newHostPacer =
        MatchPacer::forHost(continuedHost, newHost.inbox, *newOwnLink.first, *newOwnLink.second);
    auto joinerPacer = MatchPacer::forPeer(joiner.inbox, *joinerLobby.second, kHostPeer);
    std::size_t compared = 0;
    for (std::uint64_t tick = saveTick; tick < saveTick + kRunOn; ++tick) {
        router.poll(4 + tick);
        sendWalk(*newOwnLink.second, newHost, *guestScript);
        sendWalk(*joinerLobby.second, joiner, *hostScript);
        newHostPacer.deliverTurns(tick, false);
        REQUIRE(newHostPacer.mayTick(tick));
        newHostPacer.runTick(newHost.world, hooksLogging(newHost));
        for (const auto& packet : joinerLobby.second->poll()) {
            auto message = kr::net::decodeMessage(packet.bytes);
            REQUIRE(message);
            if (auto* turn = std::get_if<kr::net::TurnBundle>(&*message)) {
                REQUIRE(joinerPacer.pushTurn(std::move(*turn)));
            }
        }
        REQUIRE(joinerPacer.mayTick(tick));
        joinerPacer.runTick(joiner.world, hooksLogging(joiner));
        const std::uint64_t hash = stateHash(newHost.world);
        CHECK(stateHash(joiner.world) == hash);
        if (newHost.world.tickCount() < hostHashes.size()) {
            CHECK(hash == hostHashes[newHost.world.tickCount()]);
            ++compared;
        }
    }
    router.poll(4 + saveTick + kRunOn);
    CHECK_FALSE(continuedHost.desynced());
    CHECK(compared == ahead);
    REQUIRE_FALSE(joiner.log.empty());
    CHECK(joiner.log.front().tick == saveTick);
    CHECK(joiner.log.front().commands == kr::sim::encodeCommands(dueTurn.commands));
}

// A guest whose link drops before the first turn arrives saves at tick 0 with no turn at all. The resumed
// match waits for turn 1 on every machine, as on any resume, so it runs instead of stalling on a turn 0
// nobody seals.
TEST_CASE("A guest's save at tick 0 without a turn resumes in step", "[game][net][save][determinism]") {
    const auto* data = scenarioData();
    const char* remakeDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (data == nullptr || remakeDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set or the packs are not built");
    }
    constexpr std::uint32_t kSaveDelay = 3;
    constexpr std::uint64_t kRunOn = 50;
    constexpr std::string_view kMapName = "Across the Desert";
    const auto dir = std::filesystem::temp_directory_path() / "SavesMP";
    const std::string name = "guest_tick0";
    const auto path = dir / (name + ".krsave");

    auto scenario = kr::content::testing::loadTestScenario("ai_cycle_tick_per_hand");
    const auto hostScript = scriptFor(scenario.world, 1);
    const auto guestScript = scriptFor(scenario.world, 2);
    REQUIRE(hostScript);
    REQUIRE(guestScript);
    const kr::host::TurnInbox empty(0);
    kr::content::SaveFile save;
    save.header.rulesFingerprint = kFingerprint;
    save.header.gameTicks = 0;
    save.header.localHand = 2;
    save.session.localHand = 2;
    save.session.seed = scenario.world.seed();
    save.startSnapshot = kr::sim::saveWorld(scenario.world);
    save.world = save.startSnapshot;
    save.turns = kr::host::saveGuestTurns(empty, kSaveDelay, 0);
    save.session.netMatch = {.mapKey = std::string(kMapName),
                             .mapHash = kMapHash,
                             .stateHash = stateHash(scenario.world),
                             .hands = {{.hand = 1, .location = 1, .name = "Host", .inMatch = true},
                                       {.hand = 2, .location = 2, .name = "Guest", .inMatch = true}}};
    save.session.look = std::move(scenario.look);
    REQUIRE(save.turns.sealedAhead == 0);
    REQUIRE(kr::game::writeNamedSave(dir, name, save));
    auto loaded = kr::content::loadSave(path, data->sim, kFingerprint);
    REQUIRE(loaded.status == kr::content::SaveStatus::Ok);

    auto ownerLobby = kr::net::makeLoopbackPair(kHostPeer, kOwnPlayer);
    auto joinerLobby = kr::net::makeLoopbackPair(kHostPeer, kGuestPeer);
    kr::host::LobbyRoom room(kOwnPlayer, {}, kSeed, kr::testing::testRejoinKeys());
    room.acceptAnyBuild();
    kr::host::PeerRouter router(room, kOwnPlayer);
    REQUIRE(room.addPeer(*ownerLobby.first, kOwnPlayer));
    REQUIRE(room.addPeer(*joinerLobby.first, kGuestPeer));
    router.addLocal(*ownerLobby.first, kOwnPlayer);
    router.addLocal(*joinerLobby.first, kGuestPeer);
    const auto sendToRoom = [](kr::net::Transport& transport, const kr::net::Message& message) {
        REQUIRE(transport.send(kHostPeer, kr::net::encodeMessage(message)));
    };
    sendToRoom(*ownerLobby.second, kr::net::LobbyJoin{.name = "Guest"});
    sendToRoom(*joinerLobby.second, kr::net::LobbyJoin{.name = "Host"});
    router.poll(0);
    const kr::host::LobbySave description = kr::host::describeSave(name, *loaded.save);
    room.setOfferedSaves({description.name});
    REQUIRE(room.enterSaveMode(description));
    sendToRoom(*joinerLobby.second,
               kr::net::LobbyRequest{.kind = kr::net::LobbyRequestKind::SetReady, .value = 1});
    router.poll(1);
    sendToRoom(*ownerLobby.second, kr::net::LobbyRequest{.kind = kr::net::LobbyRequestKind::Start});
    router.poll(2);
    REQUIRE(room.matchStart());

    auto resume =
        kr::host::loadSavedMatchStart(path, description, *room.matchStart(), {}, data->sim, kFingerprint);
    REQUIRE(resume.match);
    auto& resumed = *resume.match;
    CHECK(resumed.snapshot.firstKey == 1);
    Machine newHost(std::move(resumed.world));
    newHost.inbox = std::move(resumed.turns.inbox);
    kr::host::Host continuedHost(std::move(resumed.turns.scheduler));
    continuedHost.restoreTurnHistory(newHost.inbox);
    auto newOwnLink = kr::net::makeLoopbackPair(kHostPeer, kOwnPlayer);
    continuedHost.addPeer(*newOwnLink.first, kOwnPlayer, 2);
    REQUIRE(router.startMatch(continuedHost, std::move(resumed.snapshot)));
    std::optional<kr::net::MatchStart> joinerStart;
    std::optional<kr::net::MatchSnapshot> joinerSnapshot;
    for (const auto& packet : joinerLobby.second->poll()) {
        auto message = kr::net::decodeMessage(packet.bytes);
        REQUIRE(message);
        if (auto* start = std::get_if<kr::net::MatchStart>(&*message)) {
            joinerStart = std::move(*start);
        } else if (auto* snapshot = std::get_if<kr::net::MatchSnapshot>(&*message)) {
            joinerSnapshot = std::move(*snapshot);
        }
    }
    REQUIRE(joinerStart);
    REQUIRE(joinerSnapshot);
    const kr::content::MapEntry map{.name = std::string(kMapName),
                                    .mapPath = std::filesystem::path(remakeDir) / "MapsMP" / kMapName /
                                               (std::string(kMapName) + ".map"),
                                    .texts = {},
                                    .locations = {}};
    auto joinerLoad = kr::game::loadGuestStart(
        *joinerStart, *joinerSnapshot, kGuestPeer, std::span(&map, 1), [](const auto&) { return kMapHash; },
        data->sim, data->import, kFingerprint, kr::content::testing::testLogger());
    INFO(joinerLoad.detail);
    REQUIRE(joinerLoad.match);
    Machine joiner(std::move(joinerLoad.match->world));
    joiner.inbox = std::move(joinerLoad.match->inbox);
    CHECK(joiner.inbox.nextKey() == newHost.inbox.nextKey());
    sendToRoom(*joinerLobby.second, kr::net::MatchLoaded{.startId = joinerStart->startId});
    router.poll(3);
    REQUIRE(router.phase() == kr::host::RouterPhase::Match);

    auto newHostPacer =
        MatchPacer::forHost(continuedHost, newHost.inbox, *newOwnLink.first, *newOwnLink.second);
    auto joinerPacer = MatchPacer::forPeer(joiner.inbox, *joinerLobby.second, kHostPeer);
    for (std::uint64_t tick = 0; tick < kRunOn; ++tick) {
        router.poll(4 + tick);
        sendWalk(*newOwnLink.second, newHost, *guestScript);
        sendWalk(*joinerLobby.second, joiner, *hostScript);
        newHostPacer.deliverTurns(tick, false);
        REQUIRE(newHostPacer.mayTick(tick));
        newHostPacer.runTick(newHost.world, hooksLogging(newHost));
        for (const auto& packet : joinerLobby.second->poll()) {
            auto message = kr::net::decodeMessage(packet.bytes);
            REQUIRE(message);
            if (auto* turn = std::get_if<kr::net::TurnBundle>(&*message)) {
                REQUIRE(joinerPacer.pushTurn(std::move(*turn)));
            }
        }
        REQUIRE(joinerPacer.mayTick(tick));
        joinerPacer.runTick(joiner.world, hooksLogging(joiner));
        CHECK(stateHash(joiner.world) == stateHash(newHost.world));
    }
    router.poll(4 + kRunOn);
    CHECK_FALSE(continuedHost.desynced());
    CHECK(joiner.log == newHost.log);
    CHECK_FALSE(joiner.log.empty());
}
