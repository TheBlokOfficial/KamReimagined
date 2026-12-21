#include "../support/rejoin_key_source.hpp"

#include <kr/host/host.hpp>
#include <kr/host/lobby_room.hpp>
#include <kr/host/peer_router.hpp>
#include <kr/host/start_snapshot_wire.hpp>
#include <kr/net/message.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace {

    using namespace kr::net;
    using kr::host::Host;
    using kr::host::LobbyMap;
    using kr::host::LobbyRoom;
    using kr::host::PeerRouter;
    using kr::host::RouterPhase;

    constexpr PeerId kOwner = 1; // the host's own player
    constexpr PeerId kGuest = 5;
    constexpr PeerId kOther = 6;
    constexpr std::uint32_t kMapHash = 7;

    std::optional<LobbyMap> lookup(std::string_view key) {
        if (key == "Maps/Three") {
            return LobbyMap{
                .hash = kMapHash, .humanLocations = {0, 1, 2}, .blockTeams = false, .blockColors = false};
        }
        return std::nullopt;
    }

    struct Sent {
        PeerId to;
        Message message;
        Lane lane;
    };

    // A transport the test feeds by hand; it records what was sent, on which lane, and every disconnect.
    class FakeTransport final : public Transport {
    public:
        bool send(PeerId to, std::vector<std::byte> bytes, Lane lane) override {
            const auto decoded = decodeMessage(bytes);
            REQUIRE(decoded.has_value());
            sent.push_back({to, *decoded, lane});
            return true;
        }
        std::vector<Received> poll() override { return std::exchange(queued, {}); }
        void disconnect(PeerId to, std::uint32_t data) override { disconnected.emplace_back(to, data); }
        void setPeerTimeout(PeerId, std::uint32_t, std::uint32_t) override {}
        std::uint32_t roundTripMs(PeerId to) const override { return to == kOwner ? 0 : rtt; }

        void feed(PeerId from, ReceivedKind kind) {
            queued.push_back({.from = from, .bytes = {}, .kind = kind});
        }
        void feed(PeerId from, const Message& message) {
            queued.push_back({.from = from, .bytes = encodeMessage(message), .kind = ReceivedKind::Data});
        }

        // The messages of kind T sent to `to`.
        template <typename T> std::vector<std::pair<T, Lane>> sentTo(PeerId to) const {
            std::vector<std::pair<T, Lane>> result;
            for (const Sent& entry : sent) {
                if (entry.to == to && std::holds_alternative<T>(entry.message)) {
                    result.emplace_back(std::get<T>(entry.message), entry.lane);
                }
            }
            return result;
        }

        std::uint32_t rtt = 400;
        std::vector<Received> queued;
        std::vector<Sent> sent;
        std::vector<std::pair<PeerId, std::uint32_t>> disconnected;
    };

    LobbyRequest request(LobbyRequestKind kind, std::uint8_t row = 0, std::uint32_t value = 0,
                         std::string text = {}) {
        return LobbyRequest{.kind = kind, .row = row, .value = value, .text = std::move(text)};
    }

    // The owner (local) and two guests seated and ready on "Maps/Three", RTT sampled for 3 s; then a slotless
    // peer 9 connects and the owner starts.
    struct Fixture {
        explicit Fixture(std::optional<PeerId> local = kOwner)
            : router(room, local, [] { return std::uint64_t{99}; }) {
            room.acceptAnyBuild();
            if (!local) {
                room.setRemoteOwner();
            }
            for (const PeerId peer : {kOwner, kGuest, kOther}) {
                transport.feed(peer, ReceivedKind::Connected);
            }
            transport.feed(kOwner, LobbyJoin{.name = "Owner", .flag = 1});
            transport.feed(kGuest, LobbyJoin{.name = "Guest", .flag = 1});
            transport.feed(kOther, LobbyJoin{.name = "Other", .flag = 1});
            transport.feed(kOwner, request(LobbyRequestKind::SetMap, 0, kMapHash, "Maps/Three"));
            transport.feed(kGuest, request(LobbyRequestKind::SetReady, 1, 1));
            transport.feed(kOther, request(LobbyRequestKind::SetReady, 2, 1));
            router.addEndpoint(transport);
            for (std::uint64_t now = 0; now <= 3000; now += 1000) {
                router.poll(now);
            }
            transport.feed(9, ReceivedKind::Connected);
            router.poll(3500);
        }

        void start(std::uint64_t nowMs = 4000) {
            transport.feed(kOwner, request(LobbyRequestKind::Start));
            router.poll(nowMs);
            REQUIRE(router.phase() == RouterPhase::Start);
        }

        LobbyRoom room{kOwner, lookup, 1, kr::testing::testRejoinKeys()};
        FakeTransport transport;
        PeerRouter router;
    };

    const std::uint32_t kGameInProgress =
        packDisconnectData(DisconnectReason::GameInProgress, kProtocolVersion);

}

TEST_CASE(
    "router runs a start: MatchStart, snapshot on the bulk lane, MatchBegin after every load, then the match",
    "[host]") {
    Fixture fixture;
    fixture.start();
    const MatchStart& start = *fixture.room.matchStart();
    CHECK(start.owner == kOwner);
    CHECK(start.startId == 1);
    CHECK(start.speedTenths == 10);
    CHECK(start.inputDelay == 4); // ceil(10 x (400 + 240) / 2000)
    REQUIRE(start.slots.size() == 3);
    CHECK(start.slots[1].name == "Guest");

    // The slotless peer is disconnected at Start, and a plain join during Start is still refused.
    CHECK(fixture.transport.disconnected ==
          std::vector<std::pair<PeerId, std::uint32_t>>{{9, kGameInProgress}});
    fixture.transport.feed(9, ReceivedKind::Disconnected);
    fixture.transport.feed(12, ReceivedKind::Connected);
    fixture.transport.feed(12, LobbyJoin{.name = "Too late"});
    fixture.router.poll(4100);
    CHECK(fixture.router.phase() == RouterPhase::Start);
    CHECK(fixture.transport.disconnected.back() == std::make_pair(PeerId{12}, kGameInProgress));

    Host host(kr::host::TurnScheduler(start.inputDelay, 0));
    REQUIRE(fixture.router.startMatch(host, MatchSnapshot{.mapKey = "Maps/Three", .mapHash = kMapHash}));
    CHECK_FALSE(fixture.router.startMatch(host, MatchSnapshot{}));
    for (const PeerId peer : {kGuest, kOther}) {
        const auto snapshots = fixture.transport.sentTo<MatchSnapshot>(peer);
        REQUIRE(snapshots.size() == 1);
        CHECK(snapshots[0].first.startId == 1);
        CHECK(snapshots[0].second == Lane::Bulk);
    }
    CHECK(fixture.transport.sentTo<MatchSnapshot>(kOwner).empty());

    // A stale id and a repeated load count nothing.
    fixture.transport.feed(kOther, MatchLoaded{.startId = 0});
    fixture.transport.feed(kGuest, MatchLoaded{.startId = 1});
    fixture.transport.feed(kGuest, MatchLoaded{.startId = 1});
    fixture.router.poll(4200);
    CHECK(fixture.router.phase() == RouterPhase::Start);
    CHECK(fixture.transport.sentTo<MatchBegin>(kGuest).empty());

    fixture.transport.feed(kOther, MatchLoaded{.startId = 1});
    fixture.router.poll(4300);
    REQUIRE(fixture.router.phase() == RouterPhase::Match);
    CHECK(fixture.transport.sentTo<MatchBegin>(kGuest).size() == 1);
    CHECK(fixture.transport.sentTo<MatchBegin>(kOther).size() == 1);
    CHECK(fixture.transport.sentTo<MatchBegin>(kOwner).empty());

    // The guests are paced players of the host, the owner is not registered by the handover.
    static_cast<void>(host.seal(0));
    CHECK_FALSE(host.mayRun(5));
    fixture.transport.feed(kGuest, TickDone{.ticks = 1});
    fixture.transport.feed(kOther, TickDone{.ticks = 1});
    fixture.transport.feed(kGuest, Intent{.clientSeq = 3, .command = kr::sim::SetWareDistribution{}});
    fixture.transport.feed(kOwner, Intent{.clientSeq = 4, .command = kr::sim::SetWareDistribution{}});
    fixture.router.poll(4400);
    CHECK(host.mayRun(5));
    CHECK(host.scheduler().waiting() == 1);

    // A loss in the match goes to the host.
    fixture.transport.feed(kOther, ReceivedKind::Disconnected);
    fixture.router.poll(4500);
    const auto lost = host.takeLostPeers();
    REQUIRE(lost.size() == 1);
    CHECK(lost[0].peer == kOther);
    CHECK(fixture.router.takeAborts().empty());

    fixture.room.reopen(5);
    fixture.router.poll(4600);
    CHECK(fixture.router.phase() == RouterPhase::Lobby);
}

TEST_CASE("router takes a peer that connected during the match as a joiner once the room reopens", "[host]") {
    Fixture fixture;
    fixture.start();
    const auto& start = *fixture.room.matchStart();
    Host host(kr::host::TurnScheduler(start.inputDelay, 0));
    REQUIRE(fixture.router.startMatch(host, MatchSnapshot{}));
    fixture.transport.feed(kGuest, MatchLoaded{.startId = start.startId});
    fixture.transport.feed(kOther, MatchLoaded{.startId = start.startId});
    fixture.router.poll(4100);
    REQUIRE(fixture.router.phase() == RouterPhase::Match);

    fixture.transport.feed(20, ReceivedKind::Connected);
    fixture.router.poll(4200);
    fixture.router.endMatch();
    fixture.room.reopen(5);
    fixture.transport.disconnected.clear();
    fixture.transport.feed(20, LobbyJoin{.name = "Late"});
    fixture.router.poll(4300);
    CHECK(fixture.router.phase() == RouterPhase::Lobby);
    CHECK(fixture.transport.disconnected.empty());
    CHECK(fixture.transport.sentTo<JoinAccepted>(20).size() == 1);
}

TEST_CASE("router waits eight seconds for a rejoin and retires a replaced match link", "[host]") {
    Fixture fixture;
    const auto key = fixture.transport.sentTo<JoinAccepted>(kGuest).at(0).first.rejoinKey;
    fixture.start();
    fixture.transport.feed(16, ReceivedKind::Connected);
    fixture.transport.feed(16, Rejoin{.rejoinKey = key, .nextKey = 0});
    fixture.router.poll(4050);
    CHECK(fixture.transport.sentTo<RejoinRefused>(16).at(0).first.reason == RejoinRefusedReason::NotInMatch);
    const auto& start = *fixture.room.matchStart();
    const auto hand = start.slots[1].hand;
    Host host(kr::host::TurnScheduler(start.inputDelay, 0));
    REQUIRE(fixture.router.startMatch(host, MatchSnapshot{}));
    fixture.transport.feed(kGuest, MatchLoaded{.startId = start.startId});
    fixture.transport.feed(kOther, MatchLoaded{.startId = start.startId});
    fixture.router.poll(4100);
    REQUIRE(fixture.router.phase() == RouterPhase::Match);

    fixture.transport.disconnected.clear();
    fixture.transport.feed(10, ReceivedKind::Connected);
    fixture.transport.feed(11, ReceivedKind::Connected);
    fixture.transport.feed(11, LobbyJoin{.name = "Plain join"});
    fixture.router.poll(5000);
    CHECK(fixture.transport.disconnected ==
          std::vector<std::pair<PeerId, std::uint32_t>>{{11, kGameInProgress}});
    fixture.router.poll(12999);
    CHECK(fixture.transport.disconnected.size() == 1);
    fixture.transport.feed(10, Rejoin{.rejoinKey = key, .nextKey = 0});
    fixture.router.poll(13000);
    REQUIRE(fixture.transport.disconnected.size() == 2);
    CHECK(fixture.transport.disconnected.back() == std::make_pair(PeerId{10}, kGameInProgress));
    CHECK(fixture.transport.sentTo<RejoinAccepted>(10).empty());

    static_cast<void>(host.seal(0));
    fixture.transport.feed(12, ReceivedKind::Connected);
    fixture.transport.feed(12, Rejoin{.rejoinKey = key, .nextKey = 1});
    fixture.transport.feed(kGuest, ReceivedKind::Disconnected);
    fixture.transport.feed(kGuest, Intent{.clientSeq = 3, .command = kr::sim::SetWareDistribution{}});
    fixture.router.poll(14000);
    const auto accepted = fixture.transport.sentTo<RejoinAccepted>(12);
    REQUIRE(accepted.size() == 1);
    CHECK(accepted.front().first.peer == 12);
    CHECK(accepted.front().first.lastIntentSeq == kNoSeq);
    CHECK(fixture.transport.disconnected.back() ==
          std::make_pair(kGuest, packDisconnectData(DisconnectReason::Closed, kProtocolVersion)));
    CHECK(host.slotState(hand) == kr::host::SlotState::Connected);
    CHECK(host.scheduler().waiting() == 0);
    CHECK(host.takeLostPeers().empty());
    CHECK(fixture.router.takeLost().empty());
    const auto status = fixture.router.takeStatus();
    REQUIRE(status.size() == 2);
    CHECK(status[0].hand == hand);
    CHECK(status[0].status == PeerPresence::Lost);
    CHECK(status[1].status == PeerPresence::Returned);
    CHECK(fixture.transport.sentTo<PeerStatus>(kOther).size() == 2);

    // Both remote reports advance the bottom of the ring past the first attempt's nextKey.
    fixture.transport.feed(kOther, TickDone{.ticks = 1});
    for (const auto& [peer, nextKey] :
         {std::pair<PeerId, std::uint64_t>{13, 0}, {14, host.scheduler().firstOpenKey() + 1}}) {
        fixture.transport.feed(peer, ReceivedKind::Connected);
        fixture.transport.feed(peer, Rejoin{.rejoinKey = key, .nextKey = nextKey});
    }
    fixture.router.poll(15000);
    for (const PeerId invalid : {13u, 14u}) {
        const auto replies = fixture.transport.sentTo<RejoinRefused>(invalid);
        REQUIRE(replies.size() == 1);
        CHECK(replies.front().first.reason == RejoinRefusedReason::Unknown);
    }
    CHECK(fixture.router.takeStatus().empty());
    CHECK(host.scheduler().waiting() == 0);
}

TEST_CASE("an away owner keeps the hand after rejoin and a dropped key stays refused", "[host]") {
    Fixture fixture(std::nullopt);
    const auto key = fixture.transport.sentTo<JoinAccepted>(kOwner).at(0).first.rejoinKey;
    fixture.start();
    const auto& start = *fixture.room.matchStart();
    const auto hand = start.slots[0].hand;
    const auto successor = start.slots[1].hand;
    Host host(kr::host::TurnScheduler(start.inputDelay, 0));
    host.setOwner(kOwner);
    REQUIRE(fixture.router.startMatch(host, MatchSnapshot{}));
    for (const PeerId peer : {kOwner, kGuest, kOther}) {
        fixture.transport.feed(peer, MatchLoaded{.startId = start.startId});
    }
    fixture.router.poll(4100);
    REQUIRE(fixture.router.phase() == RouterPhase::Match);

    fixture.transport.queued.push_back({.from = kOwner,
                                        .bytes = {},
                                        .kind = ReceivedKind::Disconnected,
                                        .reason = DisconnectReason::TimedOut});
    fixture.router.poll(4200);
    CHECK(fixture.room.owner() == kGuest);
    CHECK(fixture.room.seated(kOwner));
    CHECK(host.slotState(hand) == kr::host::SlotState::Away);
    REQUIRE(fixture.transport.sentTo<PeerStatus>(kGuest).size() == 1);
    CHECK(fixture.transport.sentTo<PeerStatus>(kGuest).back().first.owner == successor);
    CHECK(fixture.transport.sentTo<PeerStatus>(kGuest).back().first.status == PeerPresence::Lost);
    CHECK(host.takeLostPeers().empty());

    fixture.transport.feed(12, ReceivedKind::Connected);
    fixture.transport.feed(12, Rejoin{.rejoinKey = key, .nextKey = 0});
    fixture.router.poll(4300);
    CHECK(fixture.room.owner() == kGuest);
    CHECK(host.slotState(hand) == kr::host::SlotState::Connected);
    CHECK_FALSE(host.requestSpeed(12, 12));
    CHECK(host.requestSpeed(kGuest, 12));
    CHECK(fixture.transport.sentTo<PeerStatus>(12).back().first.owner == successor);

    fixture.transport.queued.push_back(
        {.from = 12, .bytes = {}, .kind = ReceivedKind::Disconnected, .reason = DisconnectReason::TimedOut});
    fixture.router.poll(4400);
    REQUIRE(fixture.router.dropPeer(12));
    CHECK_FALSE(fixture.router.dropPeer(12));
    CHECK_FALSE(fixture.room.seated(12));
    CHECK(host.slotState(hand) == kr::host::SlotState::Left);
    REQUIRE(host.takeLostPeers().size() == 1);
    fixture.transport.feed(13, ReceivedKind::Connected);
    fixture.transport.feed(13, Rejoin{.rejoinKey = key, .nextKey = 0});
    fixture.transport.feed(14, ReceivedKind::Connected);
    fixture.transport.feed(14, Rejoin{.rejoinKey = 99, .nextKey = 0});
    fixture.router.poll(4500);
    CHECK(fixture.transport.sentTo<RejoinRefused>(13).at(0).first.reason == RejoinRefusedReason::Dropped);
    CHECK(fixture.transport.sentTo<RejoinRefused>(14).at(0).first.reason == RejoinRefusedReason::Unknown);

    fixture.router.endMatch();
    fixture.room.reopen(5);
    fixture.transport.feed(15, ReceivedKind::Connected);
    fixture.transport.feed(15, Rejoin{.rejoinKey = key, .nextKey = 0});
    fixture.router.poll(4600);
    CHECK(fixture.transport.sentTo<RejoinRefused>(15).at(0).first.reason == RejoinRefusedReason::NotInMatch);
}

TEST_CASE("router returns the match to the lobby keeping its peers, and empties an Away row", "[host]") {
    Fixture fixture;
    fixture.start();
    Host host(kr::host::TurnScheduler(fixture.room.matchStart()->inputDelay, 0));
    REQUIRE(fixture.router.startMatch(host, MatchSnapshot{}));
    fixture.transport.feed(kGuest, MatchLoaded{.startId = 1});
    fixture.transport.feed(kOther, MatchLoaded{.startId = 1});
    fixture.router.poll(4100);
    REQUIRE(fixture.router.phase() == RouterPhase::Match);
    static_cast<void>(host.seal(0));
    fixture.transport.queued.push_back({.from = kOther,
                                        .bytes = {},
                                        .kind = ReceivedKind::Disconnected,
                                        .reason = DisconnectReason::TimedOut});
    fixture.router.poll(4200);
    const auto otherSlot = std::ranges::find(fixture.room.matchStart()->slots, kOther, &MatchStartSlot::peer);
    REQUIRE(otherSlot != fixture.room.matchStart()->slots.end());
    REQUIRE(host.slotState(otherSlot->hand) == kr::host::SlotState::Away);
    const auto owner = fixture.room.owner();
    fixture.transport.disconnected.clear();
    fixture.transport.sent.clear();

    fixture.router.endMatch(kr::host::KeepPeers{}, ReturnToLobby{});
    fixture.room.reopen(5);
    CHECK(fixture.room.owner() == owner);
    CHECK(fixture.room.seated(kGuest));
    CHECK_FALSE(fixture.room.seated(kOther));
    CHECK(fixture.transport.disconnected.empty());

    // The guest hears ReturnToLobby first, then the room state that seats it, not ready.
    CHECK(fixture.transport.sentTo<ReturnToLobby>(kGuest).size() == 1);
    const auto states = fixture.transport.sentTo<LobbyStateMsg>(kGuest);
    REQUIRE_FALSE(states.empty());
    bool seatedNotReady = false;
    for (const LobbySlotState& slot : states.back().first.state.slots) {
        seatedNotReady =
            seatedNotReady || (slot.kind == LobbySlotKind::Human && slot.peer == kGuest && !slot.ready);
    }
    CHECK(seatedNotReady);

    // What the guest still sends from the match reaches nothing.
    fixture.transport.feed(kGuest, TickDone{.ticks = 50});
    fixture.transport.feed(kGuest, Intent{.clientSeq = 3, .command = kr::sim::SetWareDistribution{}});
    fixture.router.poll(4300);
    CHECK(fixture.router.phase() == RouterPhase::Lobby);
    CHECK(host.scheduler().waiting() == 0);
    CHECK_FALSE(host.mayRun(50));
}

TEST_CASE("a passed return vote leaves the room in save mode with every kept peer on the hand it played",
          "[host]") {
    Fixture fixture;
    fixture.start();
    Host host(kr::host::TurnScheduler(fixture.room.matchStart()->inputDelay, 0));
    REQUIRE(fixture.router.startMatch(host, MatchSnapshot{}));
    fixture.transport.feed(kGuest, MatchLoaded{.startId = 1});
    fixture.transport.feed(kOther, MatchLoaded{.startId = 1});
    fixture.router.poll(4100);
    REQUIRE(fixture.router.phase() == RouterPhase::Match);
    static_cast<void>(host.seal(0));

    kr::host::LobbySave paused{.name = "paused",
                               .tick = 40,
                               .mapKey = "Maps/Three",
                               .mapHash = kMapHash,
                               .speedTenths = 10,
                               .inputDelay = 4};
    for (const MatchStartSlot& slot : fixture.room.matchStart()->slots) {
        paused.hands.push_back({.hand = slot.hand,
                                .location = slot.location,
                                .name = slot.name,
                                .team = slot.team,
                                .color = slot.color,
                                .inMatch = true});
    }
    fixture.transport.sent.clear();
    fixture.transport.disconnected.clear(); // the slotless peer refused at Start

    fixture.router.endMatch(kr::host::KeepPeers{}, ReturnToLobby{.saveName = "paused", .tick = 40});
    fixture.room.reopen(5);
    REQUIRE(fixture.room.enterSaveMode(paused));

    CHECK(fixture.transport.sentTo<ReturnToLobby>(kGuest).back().first.saveName == "paused");
    CHECK(fixture.transport.sentTo<ReturnToLobby>(kGuest).back().first.tick == 40);
    const LobbyState& state = fixture.transport.sentTo<LobbyStateMsg>(kGuest).back().first.state;
    CHECK(state.saveName == "paused");
    CHECK(state.saveTick == 40);
    std::size_t seated = 0;
    for (const LobbySavedHand& hand : paused.hands) {
        for (const LobbySlotState& slot : state.slots) {
            if (slot.kind == LobbySlotKind::Human && slot.name == hand.name) {
                ++seated;
                CHECK(slot.location == hand.location);
                CHECK(slot.ready == (slot.peer == kOwner));
            }
        }
    }
    CHECK(seated == 3);
    CHECK(fixture.transport.disconnected.empty());
}

TEST_CASE("a return vote that cannot be carried out fails for every peer and the match goes on", "[host]") {
    Fixture fixture;
    fixture.start();
    Host host(kr::host::TurnScheduler(fixture.room.matchStart()->inputDelay, 0));
    REQUIRE(fixture.router.startMatch(host, MatchSnapshot{}));
    fixture.transport.feed(kGuest, MatchLoaded{.startId = 1});
    fixture.transport.feed(kOther, MatchLoaded{.startId = 1});
    fixture.router.poll(4100);
    REQUIRE(fixture.router.phase() == RouterPhase::Match);
    fixture.transport.sent.clear();

    fixture.router.failReturnVote();
    for (const PeerId peer : {kGuest, kOther}) {
        REQUIRE(fixture.transport.sentTo<VoteState>(peer).size() == 1);
        CHECK(fixture.transport.sentTo<VoteState>(peer).front().first.outcome == VoteOutcome::Failed);
    }
    const auto local = fixture.router.takeVoteStates();
    REQUIRE(local.size() == 1);
    CHECK(local.front().outcome == VoteOutcome::Failed);
    CHECK(fixture.router.phase() == RouterPhase::Match);
}

TEST_CASE("router ends the match for every guest when the host leaves it", "[host]") {
    Fixture fixture;
    fixture.start();
    Host host(kr::host::TurnScheduler(fixture.room.matchStart()->inputDelay, 0));
    REQUIRE(fixture.router.startMatch(host, MatchSnapshot{}));
    fixture.transport.feed(kGuest, MatchLoaded{.startId = 1});
    fixture.transport.feed(kOther, MatchLoaded{.startId = 1});
    fixture.router.poll(4100);
    REQUIRE(fixture.router.phase() == RouterPhase::Match);
    static_cast<void>(host.seal(0));
    fixture.transport.disconnected.clear();
    fixture.transport.sent.clear();

    // Each guest is told the match is over (Closed reads as the host having quit), and none is seated in the
    // room that reopens behind it.
    fixture.router.endMatch();
    const std::uint32_t closed = packDisconnectData(DisconnectReason::Closed, kProtocolVersion);
    CHECK(fixture.transport.disconnected ==
          std::vector<std::pair<PeerId, std::uint32_t>>{{kGuest, closed}, {kOther, closed}});
    CHECK_FALSE(fixture.room.seated(kGuest));
    CHECK_FALSE(fixture.room.seated(kOther));
    fixture.router.endMatch();
    CHECK(fixture.transport.disconnected.size() == 2);

    // What the guests still send on their way out reaches neither the old match nor the reopened room.
    fixture.room.reopen(5);
    fixture.transport.feed(kGuest, TickDone{.ticks = 50});
    fixture.transport.feed(kOther, Intent{.clientSeq = 3, .command = kr::sim::SetWareDistribution{}});
    fixture.router.poll(4200);
    CHECK(fixture.router.phase() == RouterPhase::Lobby);
    CHECK(fixture.transport.sentTo<LobbyStateMsg>(kGuest).empty());
    CHECK(fixture.transport.sentTo<LobbyStateMsg>(kOther).empty());
    CHECK(host.scheduler().waiting() == 0);
    CHECK_FALSE(host.mayRun(50));

    fixture.transport.feed(kGuest, ReceivedKind::Disconnected);
    fixture.transport.feed(kOther, ReceivedKind::Disconnected);
    fixture.router.poll(4300);
    CHECK(host.takeLostPeers().empty());
    CHECK(fixture.router.takeLost().size() == 2);
}

TEST_CASE("router drops a stalling peer: kicked, unhooked from the gate once, its hand leaves", "[host]") {
    Fixture fixture;
    fixture.start();
    Host host(kr::host::TurnScheduler(fixture.room.matchStart()->inputDelay, 0));
    REQUIRE(fixture.router.startMatch(host, MatchSnapshot{}));
    fixture.transport.feed(kGuest, MatchLoaded{.startId = 1});
    fixture.transport.feed(kOther, MatchLoaded{.startId = 1});
    fixture.router.poll(4100);
    REQUIRE(fixture.router.phase() == RouterPhase::Match);
    static_cast<void>(host.seal(0));
    fixture.transport.feed(kGuest, TickDone{.ticks = 1});
    fixture.router.poll(4200);
    REQUIRE_FALSE(host.mayRun(5));
    REQUIRE(host.waitedPeers(5).size() == 1);
    fixture.transport.disconnected.clear();

    CHECK(fixture.router.dropPeer(kOther));
    CHECK(fixture.transport.disconnected ==
          std::vector<std::pair<PeerId, std::uint32_t>>{
              {kOther, packDisconnectData(DisconnectReason::Kicked, kProtocolVersion)}});
    CHECK(host.mayRun(5));
    CHECK(host.waitedPeers(5).empty());
    CHECK_FALSE(fixture.room.seated(kOther));
    CHECK(host.takeLostPeers().size() == 1);
    const auto status = fixture.router.takeStatus();
    REQUIRE(status.size() == 1);
    CHECK(status[0].status == PeerPresence::Left);
    CHECK(status[0].dropped);
    CHECK_FALSE(fixture.router.dropPeer(kOther));
    CHECK_FALSE(fixture.router.dropPeer(kOwner));

    // The transport's own report adds no second loss, so the hand is sealed out of the match only once.
    fixture.transport.feed(kOther, ReceivedKind::Disconnected);
    fixture.router.poll(4300);
    CHECK(host.takeLostPeers().empty());
    CHECK(fixture.router.takeLost().size() == 1);
}

TEST_CASE("router relays chat in the match to Connected handed-over humans and refuses the rest", "[host]") {
    Fixture fixture;
    fixture.start();
    Host host(kr::host::TurnScheduler(fixture.room.matchStart()->inputDelay, 0));
    REQUIRE(fixture.router.startMatch(host, MatchSnapshot{}));
    fixture.transport.feed(kGuest, MatchLoaded{.startId = 1});
    fixture.transport.feed(kOther, MatchLoaded{.startId = 1});
    fixture.router.poll(4100);
    REQUIRE(fixture.router.phase() == RouterPhase::Match);
    const auto lines = [&](PeerId peer) { return fixture.transport.sentTo<LobbyChatLine>(peer).size(); };

    fixture.transport.feed(kGuest, LobbyChatPost{.mode = LobbyChatMode::All, .text = "hi"});
    fixture.router.poll(5000);
    for (const PeerId peer : {kOwner, kGuest, kOther}) {
        CHECK(lines(peer) == 1);
    }

    // The same peer inside 250 ms is refused; a whisper later reaches the target and the sender, naming the
    // target row on both copies.
    fixture.transport.feed(kGuest, LobbyChatPost{.mode = LobbyChatMode::All, .text = "again"});
    fixture.router.poll(5100);
    CHECK(lines(kOwner) == 1);
    fixture.transport.feed(kGuest, LobbyChatPost{.mode = LobbyChatMode::Whisper, .target = 2, .text = "w"});
    fixture.router.poll(5300);
    CHECK(lines(kOwner) == 1);
    CHECK(lines(kGuest) == 2);
    REQUIRE(lines(kOther) == 2);
    CHECK(fixture.transport.sentTo<LobbyChatLine>(kOther).back().first.target == 2);
    CHECK(fixture.transport.sentTo<LobbyChatLine>(kGuest).back().first.target == 2);

    // An Away peer gets nothing and cannot post; a whisper to it is refused.
    fixture.transport.queued.push_back({.from = kOther,
                                        .bytes = {},
                                        .kind = ReceivedKind::Disconnected,
                                        .reason = DisconnectReason::TimedOut});
    fixture.router.poll(5400);
    fixture.transport.feed(kGuest, LobbyChatPost{.mode = LobbyChatMode::Whisper, .target = 2, .text = "x"});
    fixture.transport.feed(kOther, LobbyChatPost{.mode = LobbyChatMode::All, .text = "y"});
    fixture.router.poll(6000);
    CHECK(lines(kOther) == 2);
    CHECK(lines(kGuest) == 2);
    fixture.transport.feed(kGuest, LobbyChatPost{.mode = LobbyChatMode::All, .text = "z"});
    fixture.router.poll(7000);
    CHECK(lines(kOwner) == 2);
    CHECK(lines(kOther) == 2);

    // A peer that is not handed over is refused.
    fixture.transport.feed(9, LobbyChatPost{.mode = LobbyChatMode::All, .text = "q"});
    fixture.router.poll(8000);
    CHECK(lines(kOwner) == 2);
}

TEST_CASE("router aborts a start for everyone when a joiner fails to load it", "[host]") {
    Fixture fixture;
    fixture.start();
    Host host;
    REQUIRE(fixture.router.startMatch(host, MatchSnapshot{}));
    fixture.transport.sent.clear();

    fixture.transport.feed(kGuest, StartFailed{.startId = 0, .reason = StartFailedReason::Decode});
    fixture.router.poll(4100);
    CHECK(fixture.router.phase() == RouterPhase::Start);

    fixture.transport.feed(kGuest, StartFailed{.startId = 1, .reason = StartFailedReason::StateHash});
    fixture.router.poll(4200);
    CHECK(fixture.router.phase() == RouterPhase::Lobby);
    CHECK_FALSE(fixture.room.started());
    for (const PeerId peer : {kGuest, kOther}) {
        const auto aborted = fixture.transport.sentTo<StartAborted>(peer);
        REQUIRE(aborted.size() == 1);
        CHECK(aborted[0].first.row == 1);
        CHECK(aborted[0].first.reason == StartAbortedReason::PeerFailed);
        CHECK(aborted[0].first.failure == StartFailedReason::StateHash);
        CHECK(fixture.transport.sentTo<LobbyStateMsg>(peer).size() == 1); // the one reopen broadcast
    }
    CHECK(fixture.room.seated(kGuest));
    const auto aborts = fixture.router.takeAborts();
    REQUIRE(aborts.size() == 1);
    CHECK(aborts[0].peer == kGuest);

    // The next start has the next id, and a reply to the aborted one does not count.
    fixture.transport.feed(kGuest, request(LobbyRequestKind::SetReady, 1, 1));
    fixture.transport.feed(kOther, request(LobbyRequestKind::SetReady, 2, 1));
    fixture.start(4500);
    CHECK(fixture.room.matchStart()->startId == 2);
    REQUIRE(fixture.router.startMatch(host, MatchSnapshot{}));
    fixture.transport.feed(kGuest, MatchLoaded{.startId = 1});
    fixture.transport.feed(kOther, MatchLoaded{.startId = 2});
    fixture.router.poll(5000);
    CHECK(fixture.router.phase() == RouterPhase::Start);
}

TEST_CASE("router aborts a start when a slot peer is lost, not when a slotless one is", "[host]") {
    Fixture fixture;
    fixture.start();
    fixture.transport.sent.clear();
    fixture.transport.feed(9, ReceivedKind::Disconnected);
    fixture.router.poll(4100);
    CHECK(fixture.router.phase() == RouterPhase::Start);
    CHECK(fixture.transport.sent.empty());

    fixture.transport.feed(kOther, ReceivedKind::Disconnected);
    fixture.router.poll(4200);
    CHECK(fixture.router.phase() == RouterPhase::Lobby);
    const auto aborted = fixture.transport.sentTo<StartAborted>(kGuest);
    REQUIRE(aborted.size() == 1);
    CHECK(aborted[0].first.row == 2);
    CHECK(aborted[0].first.reason == StartAbortedReason::PeerLost);
    CHECK(fixture.transport.sentTo<StartAborted>(kOther).empty());
    CHECK(fixture.transport.sentTo<LobbyStateMsg>(kGuest).size() == 1);
    CHECK_FALSE(fixture.room.seated(kOther));
    const auto lost = fixture.router.takeLost();
    REQUIRE(lost.size() == 2);
    CHECK_FALSE(lost[0].removedFromRoom); // the slotless peer the room had already dropped
    CHECK(lost[1].removedFromRoom);
}

TEST_CASE("router waits for a stand-in's load but never hands it over to the match", "[host]") {
    LobbyRoom room{kOwner, lookup, 1, kr::testing::testRejoinKeys()};
    room.acceptAnyBuild();
    FakeTransport transport;
    FakeTransport standInEnd;
    PeerRouter router{room, kOwner, [] { return std::uint64_t{99}; }};
    router.addEndpoint(transport);
    REQUIRE(room.addPeer(standInEnd, kGuest));
    router.addStandIn(standInEnd, kGuest);
    transport.feed(kOwner, ReceivedKind::Connected);
    transport.feed(kOwner, LobbyJoin{.name = "Owner", .flag = 1});
    standInEnd.feed(kGuest, LobbyJoin{.name = "Guest", .flag = 1});
    router.poll(0);
    transport.feed(kOwner, request(LobbyRequestKind::SetMap, 0, kMapHash, "Maps/Three"));
    standInEnd.feed(kGuest, request(LobbyRequestKind::SetReady, 1, 1));
    router.poll(500);
    transport.feed(kOwner, request(LobbyRequestKind::Start));
    router.poll(1000);
    REQUIRE(room.state().slots[1].peer == kGuest);
    REQUIRE(router.phase() == RouterPhase::Start);

    Host host(kr::host::TurnScheduler(room.matchStart()->inputDelay, 0));
    REQUIRE(router.startMatch(host, MatchSnapshot{}));
    CHECK(router.phase() == RouterPhase::Start);
    CHECK(standInEnd.sentTo<MatchSnapshot>(kGuest).size() == 1);
    standInEnd.feed(kGuest, MatchLoaded{.startId = 1});
    router.poll(1100);
    REQUIRE(router.phase() == RouterPhase::Match);
    CHECK(standInEnd.sentTo<MatchBegin>(kGuest).size() == 1);

    // Not a peer of the host: no turn goes to it and the host runs on without its TickDone.
    static_cast<void>(host.seal(0));
    CHECK(standInEnd.sentTo<TurnBundle>(kGuest).empty());
    CHECK(host.mayRun(50));
    CHECK_FALSE(host.multiplayer());
}

TEST_CASE("start snapshot survives the wire form", "[host]") {
    kr::content::StartSnapshot snapshot{.rulesFingerprint = 11,
                                        .mapKey = "Maps/Three",
                                        .mapHash = kMapHash,
                                        .mode = kr::content::MissionMode::Fight,
                                        .playerColors = {},
                                        .startTiles = {},
                                        .stateHash = 0x1234,
                                        .world = {std::byte{1}, std::byte{2}}};
    snapshot.playerColors[2] = {.r = 0x12, .g = 0x34, .b = 0x56};
    snapshot.startTiles[2] = kr::sim::TilePos{.x = 0, .y = 17};
    const auto decoded = decodeMessage(encodeMessage(kr::host::toMatchSnapshot(snapshot, 3, 2)));
    REQUIRE(decoded.has_value());
    const MatchSnapshot& message = std::get<MatchSnapshot>(*decoded);
    CHECK(message.startId == 3);
    const auto back = kr::host::toStartSnapshot(message);
    REQUIRE(back.has_value());
    CHECK(back->rulesFingerprint == 11);
    CHECK(back->mapKey == "Maps/Three");
    CHECK(back->mode == kr::content::MissionMode::Fight);
    CHECK(back->playerColors == snapshot.playerColors);
    CHECK(back->startTiles == snapshot.startTiles);
    CHECK(back->stateHash == 0x1234);
    CHECK(back->world == snapshot.world);

    MatchSnapshot badMode = message;
    badMode.mode = 2;
    CHECK_FALSE(kr::host::toStartSnapshot(badMode).has_value());
}
