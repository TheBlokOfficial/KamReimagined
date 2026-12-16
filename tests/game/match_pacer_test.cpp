// The per-tick turn gate of a network match: a host (with an AI hand) and a guest, each a world loaded from
// the same start snapshot, must hold the same state at every tick, and the host must never run a tick the
// guest's reports do not allow, however slowly the guest ticks.
#include "../content/scenario_support.hpp"
#include "match_pacer.hpp"

#include <kr/content/match_assembly.hpp>
#include <kr/content/start_snapshot.hpp>
#include <kr/host/controller_set.hpp>
#include <kr/host/host.hpp>
#include <kr/host/turn_inbox.hpp>
#include <kr/net/loopback.hpp>
#include <kr/net/message.hpp>
#include <kr/sim/command.hpp>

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
