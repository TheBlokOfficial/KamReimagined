#include "fake_transport.hpp"
#include "join_flow.hpp"
#include "rejoin_key_source.hpp"
#include "remote_lobby.hpp"

#include <kr/host/lobby_room.hpp>
#include <kr/host/turn_inbox.hpp>
#include <kr/net/message.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace {

    using namespace kr;
    using net::PeerId;

    constexpr PeerId kHost = 7;
    constexpr PeerId kGuestId = 5; // the id the host's room knows the guest by
    constexpr PeerId kOwner = 1;

    using kr::testing::FakeTransport;

    struct Joiner {
        explicit Joiner(std::uint64_t nowMs = 0) {
            auto fake = std::make_unique<FakeTransport>();
            transport = fake.get();
            flow = std::make_unique<game::JoinFlow>(
                std::move(fake), kHost, net::LobbyJoin{.name = "Guest", .flag = 3, .label = "r1"}, nowMs);
        }

        FakeTransport* transport = nullptr; // owned by the flow, or by the link once taken
        std::unique_ptr<game::JoinFlow> flow;
    };

    net::LobbyState seatedState(std::uint32_t version, PeerId guest = kGuestId) {
        net::LobbyState state;
        state.version = version;
        state.owner = kOwner;
        state.slots.resize(4);
        state.slots[0] = {.kind = net::LobbySlotKind::Human, .peer = kOwner, .name = "Owner"};
        state.slots[2] = {.kind = net::LobbySlotKind::Human, .peer = guest, .name = "Guest"};
        return state;
    }

    game::JoinError errorOf(const Joiner& joiner) {
        REQUIRE(joiner.flow->state() == game::JoinState::Failed);
        REQUIRE(joiner.flow->error().has_value());
        return *joiner.flow->error();
    }

}

TEST_CASE("a join sends its LobbyJoin on Connected and is joined by the first state that seats it",
          "[game][join]") {
    Joiner joiner;
    joiner.flow->poll(0);
    CHECK(joiner.transport->sent.empty());

    joiner.transport->feed(kHost, net::ReceivedKind::Connected);
    joiner.flow->poll(10);
    REQUIRE(joiner.transport->sentOf<net::LobbyJoin>().size() == 1);
    CHECK(joiner.transport->sentOf<net::LobbyJoin>()[0].name == "Guest");

    // A state that does not seat the guest, and one before JoinAccepted, are not the answer.
    joiner.transport->feedMessage(kHost, net::LobbyStateMsg{.state = seatedState(1)});
    joiner.flow->poll(20);
    CHECK(joiner.flow->state() == game::JoinState::Connecting);

    joiner.transport->feedMessage(kHost, net::JoinAccepted{.peer = kGuestId, .rejoinKey = 1});
    joiner.transport->feedMessage(kHost, net::LobbyStateMsg{.state = seatedState(2, 99)});
    joiner.flow->poll(30);
    CHECK(joiner.flow->state() == game::JoinState::Connecting);

    joiner.transport->feedMessage(kHost, net::LobbyStateMsg{.state = seatedState(3)});
    joiner.transport->feedMessage(kHost, net::LobbyStateMsg{.state = seatedState(4)});
    joiner.flow->poll(40);
    CHECK(joiner.flow->state() == game::JoinState::Joined);

    std::optional<game::JoinedLink> link = joiner.flow->takeLink();
    REQUIRE(link.has_value());
    CHECK(link->self == kGuestId);
    CHECK(link->host == kHost);
    CHECK(link->state.version == 3);
    CHECK(link->backlog.size() == 1); // the later state stays for the lobby
    CHECK_FALSE(joiner.flow->takeLink().has_value());
}

TEST_CASE("a password request pauses the timeout; the answer sends the join again and restarts it",
          "[game][join]") {
    Joiner joiner(1000);
    joiner.transport->feed(kHost, net::ReceivedKind::Connected);
    joiner.transport->feedMessage(kHost, net::PasswordRequired{});
    joiner.flow->poll(1100);
    CHECK(joiner.flow->state() == game::JoinState::AwaitingPassword);

    // The window may stay open far longer than the timeout.
    joiner.flow->poll(1000 + 10 * game::kJoinTimeoutMs);
    CHECK(joiner.flow->state() == game::JoinState::AwaitingPassword);

    const std::uint64_t answered = 1000 + 10 * game::kJoinTimeoutMs;
    joiner.flow->submitPassword("secret", answered);
    CHECK(joiner.flow->state() == game::JoinState::Connecting);
    REQUIRE(joiner.transport->sentOf<net::LobbyJoin>().size() == 2);
    CHECK(joiner.transport->sentOf<net::LobbyJoin>()[1].password == "secret");

    joiner.flow->poll(answered + game::kJoinTimeoutMs);
    CHECK(joiner.flow->state() == game::JoinState::Connecting);

    // A wrong password asks again on the same connection.
    joiner.transport->feedMessage(kHost, net::PasswordRequired{});
    joiner.flow->poll(answered + game::kJoinTimeoutMs);
    CHECK(joiner.flow->state() == game::JoinState::AwaitingPassword);

    joiner.flow->cancel();
    CHECK(joiner.flow->state() == game::JoinState::Cancelled);
    CHECK(joiner.transport->disconnected.size() == 1);
}

TEST_CASE("a host that stays silent fails the join after the timeout", "[game][join]") {
    Joiner joiner(500);
    joiner.flow->poll(500 + game::kJoinTimeoutMs);
    CHECK(joiner.flow->state() == game::JoinState::Connecting);
    joiner.flow->poll(500 + game::kJoinTimeoutMs + 1);
    CHECK(errorOf(joiner).kind == game::JoinFailure::TimedOut);
    CHECK(joiner.transport->disconnected.size() == 1);
}

TEST_CASE("a refusal fails the join with its reason and keeps it when the close follows", "[game][join]") {
    struct Case {
        net::JoinRefusedReason reason;
        game::JoinFailure expected;
    };
    for (const Case& test : {Case{net::JoinRefusedReason::WrongVersion, game::JoinFailure::WrongBuild},
                             Case{net::JoinRefusedReason::DataFiles, game::JoinFailure::DataFiles},
                             Case{net::JoinRefusedReason::RoomFull, game::JoinFailure::RoomFull},
                             Case{net::JoinRefusedReason::NameTaken, game::JoinFailure::NameTaken}}) {
        Joiner joiner;
        joiner.transport->feed(kHost, net::ReceivedKind::Connected);
        joiner.transport->feedMessage(kHost, net::JoinRefused{.reason = test.reason, .hostLabel = "r9"});
        joiner.transport->feed(kHost, net::ReceivedKind::Disconnected);
        joiner.flow->poll(1);
        const game::JoinError error = errorOf(joiner);
        CHECK(error.kind == test.expected);
        CHECK(error.hostLabel == (test.reason == net::JoinRefusedReason::WrongVersion ? "r9" : ""));
    }
}

TEST_CASE("a disconnect before the join is answered fails it by its reason", "[game][join]") {
    struct Case {
        net::DisconnectReason reason;
        game::JoinFailure expected;
    };
    for (const Case& test : {Case{net::DisconnectReason::WrongVersion, game::JoinFailure::WrongProtocol},
                             Case{net::DisconnectReason::GameInProgress, game::JoinFailure::GameInProgress},
                             Case{net::DisconnectReason::Kicked, game::JoinFailure::Kicked},
                             Case{net::DisconnectReason::Banned, game::JoinFailure::Banned},
                             Case{net::DisconnectReason::TimedOut, game::JoinFailure::ServerStopped},
                             Case{net::DisconnectReason::Closed, game::JoinFailure::ServerStopped}}) {
        Joiner joiner;
        joiner.transport->feed(kHost, net::ReceivedKind::Disconnected, {}, test.reason, 9);
        joiner.flow->poll(1);
        const game::JoinError error = errorOf(joiner);
        CHECK(error.kind == test.expected);
        CHECK(error.remoteVersion == (test.reason == net::DisconnectReason::WrongVersion ? 9 : 0));
    }
}

TEST_CASE("a guest joins a room, finds its own row by the accepted id and mirrors the lobby",
          "[game][join]") {
    // The room's side: a fake transport collects what the room sends to the guest.
    FakeTransport roomSide;
    host::LobbyRoom room(
        kOwner, [](std::string_view) -> std::optional<host::LobbyMap> { return std::nullopt; }, 1,
        testing::testRejoinKeys());
    room.acceptAnyBuild();
    REQUIRE(room.addPeer(roomSide, kOwner));
    room.receive(kOwner, net::LobbyJoin{.name = "Owner"});
    REQUIRE(room.addPeer(roomSide, kGuestId));

    Joiner joiner;
    joiner.transport->feed(kHost, net::ReceivedKind::Connected);
    joiner.flow->poll(1);
    for (const net::LobbyJoin& join : joiner.transport->sentOf<net::LobbyJoin>()) {
        room.receive(kGuestId, join);
    }
    for (const auto& [to, message] : roomSide.sent) {
        if (to == kGuestId) {
            joiner.transport->feedMessage(kHost, message);
        }
    }
    joiner.flow->poll(2);
    REQUIRE(joiner.flow->state() == game::JoinState::Joined);

    std::optional<game::JoinedLink> link = joiner.flow->takeLink();
    REQUIRE(link.has_value());
    CHECK(link->self == kGuestId);
    game::RemoteLobby lobby(std::move(*link), {}, "Location %d",
                            [](const content::MapEntry&) { return std::nullopt; });
    const std::vector<game::LobbyEvent> events = lobby.poll();
    REQUIRE_FALSE(events.empty());
    const menu::LobbyPlayers& shown = std::get<menu::LobbyPlayers>(events.front());
    REQUIRE(shown.myRow >= 0);
    CHECK(shown.slots[static_cast<std::size_t>(shown.myRow)].name == "Guest");
    CHECK(shown.slots[static_cast<std::size_t>(shown.hostRow)].name == "Owner");
}

TEST_CASE("a remote lobby drops a stale state and reports the end of the link", "[game][join]") {
    auto fake = std::make_unique<FakeTransport>();
    FakeTransport* transport = fake.get();
    game::RemoteLobby lobby(game::JoinedLink{.transport = std::move(fake),
                                             .host = kHost,
                                             .self = kGuestId,
                                             .state = seatedState(5),
                                             .backlog = {}},
                            {}, "Location %d", [](const content::MapEntry&) { return std::nullopt; });
    CHECK(lobby.poll().size() == 1); // the state the join ended with

    transport->feedMessage(kHost, net::LobbyStateMsg{.state = seatedState(4)});
    transport->feedMessage(kHost, net::LobbyChatLine{.senderRow = 0, .text = "hi"});
    transport->feedMessage(kHost, net::LobbyStateMsg{.state = seatedState(6)});
    const std::vector<game::LobbyEvent> events = lobby.poll();
    REQUIRE(events.size() == 2);
    CHECK(std::holds_alternative<game::LobbyChat>(events[0]));
    CHECK(std::holds_alternative<menu::LobbyPlayers>(events[1]));
    CHECK_FALSE(lobby.left().has_value());

    transport->feed(kHost, net::ReceivedKind::Disconnected, {}, net::DisconnectReason::Banned);
    CHECK(lobby.poll().empty());
    REQUIRE(lobby.left().has_value());
    CHECK(*lobby.left() == game::JoinFailure::Banned);
}

TEST_CASE("a remote lobby tells the host when it lacks the chosen map", "[game][join]") {
    auto fake = std::make_unique<FakeTransport>();
    FakeTransport* transport = fake.get();
    net::LobbyState state = seatedState(1);
    state.mapKey = "Missing";
    state.mapHash = 42;
    game::RemoteLobby lobby(
        game::JoinedLink{
            .transport = std::move(fake), .host = kHost, .self = kGuestId, .state = state, .backlog = {}},
        {}, "Location %d", [](const content::MapEntry&) { return std::nullopt; });
    static_cast<void>(lobby.poll());
    const std::vector<net::LobbyRequest> asked = transport->sentOf<net::LobbyRequest>();
    REQUIRE(asked.size() == 1);
    CHECK(asked[0].kind == net::LobbyRequestKind::MapMissing);
    CHECK(asked[0].value > 0);

    // The host's next state already shows the guest as lacking the map: no second report.
    state.version = 2;
    state.slots[2].mapBytesTotal = 1;
    transport->feedMessage(kHost, net::LobbyStateMsg{.state = state});
    static_cast<void>(lobby.poll());
    CHECK(transport->sentOf<net::LobbyRequest>().size() == 1);
}

namespace {

    // The start the host orders for seatedState(): the owner in row 0, the guest in row 2.
    net::MatchStart guestStart(std::uint32_t startId) {
        net::MatchStart start;
        start.mapKey = "Map";
        start.startId = startId;
        start.owner = kOwner;
        start.slots.resize(4);
        start.slots[0] = {.kind = net::LobbySlotKind::Human, .peer = kOwner, .hand = 0, .name = "Owner"};
        start.slots[2] = {
            .kind = net::LobbySlotKind::Human, .location = 1, .peer = kGuestId, .hand = 1, .name = "Guest"};
        return start;
    }

    game::RemoteLobby seatedLobby(std::unique_ptr<FakeTransport> transport) {
        return {game::JoinedLink{.transport = std::move(transport),
                                 .host = kHost,
                                 .self = kGuestId,
                                 .state = seatedState(1),
                                 .backlog = {}},
                {},
                "Location %d",
                [](const content::MapEntry&) { return std::nullopt; }};
    }

}

TEST_CASE("a remote lobby keeps only the running start's snapshot and begins only after it loaded",
          "[game][join][lobby]") {
    auto fake = std::make_unique<FakeTransport>();
    FakeTransport* transport = fake.get();
    game::RemoteLobby lobby = seatedLobby(std::move(fake));
    static_cast<void>(lobby.poll());

    // Nothing runs yet: a snapshot is dropped, so is a MatchStart that seats someone else.
    transport->feedMessage(kHost, net::MatchSnapshot{.startId = 3});
    net::MatchStart other = guestStart(3);
    other.slots[2].peer = kGuestId + 1;
    transport->feedMessage(kHost, other);
    static_cast<void>(lobby.poll());
    CHECK_FALSE(lobby.starting());
    CHECK_FALSE(lobby.takeSnapshot().has_value());

    transport->feedMessage(kHost, guestStart(4));
    transport->feedMessage(kHost, net::MatchSnapshot{.startId = 3}); // an abandoned start's, late
    transport->feedMessage(kHost, net::MatchBegin{});                // before MatchLoaded
    static_cast<void>(lobby.poll());
    REQUIRE(lobby.starting());
    CHECK(lobby.start()->startId == 4);
    CHECK_FALSE(lobby.takeSnapshot().has_value());
    CHECK_FALSE(lobby.takeBegun());
    lobby.reportLoad(std::nullopt); // no snapshot taken: nothing to answer
    CHECK(transport->sentOf<net::MatchLoaded>().empty());

    transport->feedMessage(kHost, net::MatchSnapshot{.startId = 4, .mapKey = "Map"});
    transport->feedMessage(kHost, net::MatchSnapshot{.startId = 4, .mapKey = "Second"});
    static_cast<void>(lobby.poll());
    const std::optional<net::MatchSnapshot> snapshot = lobby.takeSnapshot();
    REQUIRE(snapshot.has_value());
    CHECK(snapshot->mapKey == "Map");
    CHECK_FALSE(lobby.takeSnapshot().has_value());

    lobby.reportLoad(std::nullopt);
    lobby.reportLoad(std::nullopt);
    const std::vector<net::MatchLoaded> loaded = transport->sentOf<net::MatchLoaded>();
    REQUIRE(loaded.size() == 1);
    CHECK(loaded[0].startId == 4);

    transport->feedMessage(kHost, net::MatchBegin{});
    static_cast<void>(lobby.poll());
    CHECK(lobby.takeBegun());
    CHECK_FALSE(lobby.takeBegun());
    CHECK_FALSE(lobby.starting());
}

TEST_CASE("a remote lobby reports its failed load and names the player of an abandoned start",
          "[game][join][lobby]") {
    auto fake = std::make_unique<FakeTransport>();
    FakeTransport* transport = fake.get();
    game::RemoteLobby lobby = seatedLobby(std::move(fake));
    transport->feedMessage(kHost, guestStart(8));
    transport->feedMessage(kHost, net::MatchSnapshot{.startId = 8});
    static_cast<void>(lobby.poll());
    REQUIRE(lobby.takeSnapshot().has_value());
    lobby.reportLoad(net::StartFailedReason::MapHash);
    const std::vector<net::StartFailed> failed = transport->sentOf<net::StartFailed>();
    REQUIRE(failed.size() == 1);
    CHECK(failed[0].startId == 8);
    CHECK(failed[0].reason == net::StartFailedReason::MapHash);
    CHECK(transport->sentOf<net::MatchLoaded>().empty());

    // The reopened state that follows the abort no longer holds the guest's row; the name is kept.
    net::LobbyState reopened = seatedState(2);
    reopened.slots[2] = {};
    transport->feedMessage(kHost, net::StartAborted{.row = 2,
                                                    .reason = net::StartAbortedReason::PeerFailed,
                                                    .failure = net::StartFailedReason::MapHash});
    transport->feedMessage(kHost, net::LobbyStateMsg{.state = reopened});
    static_cast<void>(lobby.poll());
    CHECK_FALSE(lobby.starting());
    const std::optional<game::RemoteLobby::GuestAbort> abort = lobby.takeAbort();
    REQUIRE(abort.has_value());
    CHECK(abort->name == "Guest");
    CHECK(abort->message.failure == net::StartFailedReason::MapHash);
    CHECK_FALSE(lobby.takeAbort().has_value());
    CHECK(lobby.hostName() == "Owner");
}

TEST_CASE("a remote lobby keeps the turn bundles before MatchBegin and in its batch, and reads a lost host",
          "[game][join][lobby]") {
    auto fake = std::make_unique<FakeTransport>();
    FakeTransport* transport = fake.get();
    game::RemoteLobby lobby = seatedLobby(std::move(fake));
    static_cast<void>(lobby.poll());

    // The host seals the first turns when it begins, so they can lead MatchBegin or follow it in one batch.
    transport->feedMessage(kHost, guestStart(4));
    transport->feedMessage(kHost, net::MatchSnapshot{.startId = 4, .mapKey = "Map"});
    static_cast<void>(lobby.poll());
    REQUIRE(lobby.takeSnapshot().has_value());
    lobby.reportLoad(std::nullopt);
    transport->feedMessage(kHost, net::TurnBundle{.key = 0, .commands = {}, .ackSeqs = {}});
    static_cast<void>(lobby.poll());
    transport->feedMessage(kHost, net::MatchBegin{});
    transport->feedMessage(kHost, net::TurnBundle{.key = 1, .commands = {}, .ackSeqs = {}});
    static_cast<void>(lobby.poll());
    CHECK(lobby.takeBegun());

    host::TurnInbox inbox(0);
    std::vector<net::TurnBundle> turns = lobby.takeTurns();
    REQUIRE(turns.size() == 2);
    for (net::TurnBundle& turn : turns) {
        CHECK(inbox.push(std::move(turn)));
    }
    CHECK(inbox.ready(0));
    CHECK(inbox.take(0).has_value());
    CHECK(inbox.ready(1));
    CHECK(lobby.takeTurns().empty());

    transport->feed(kHost, net::ReceivedKind::Disconnected);
    static_cast<void>(lobby.poll());
    REQUIRE(lobby.left().has_value());
    CHECK(*lobby.left() == game::JoinFailure::ServerStopped);
}

TEST_CASE("a remote lobby never hands a turn of an earlier match to the next one", "[game][join][lobby]") {
    auto fake = std::make_unique<FakeTransport>();
    FakeTransport* transport = fake.get();
    game::RemoteLobby lobby = seatedLobby(std::move(fake));
    const auto begin = [&](std::uint32_t startId) {
        transport->feedMessage(kHost, guestStart(startId));
        transport->feedMessage(kHost, net::MatchSnapshot{.startId = startId, .mapKey = "Map"});
        static_cast<void>(lobby.poll());
        REQUIRE(lobby.takeSnapshot().has_value());
        lobby.reportLoad(std::nullopt);
        transport->feedMessage(kHost, net::MatchBegin{});
    };

    // The first match closes with turns 5 and 6 still unread: they reached the guest after its match did.
    begin(4);
    transport->feedMessage(kHost, net::TurnBundle{.key = 5, .commands = {}, .ackSeqs = {}});
    transport->feedMessage(kHost, net::TurnBundle{.key = 6, .commands = {}, .ackSeqs = {}});
    static_cast<void>(lobby.poll());
    REQUIRE(lobby.takeBegun());

    begin(5);
    transport->feedMessage(kHost, net::TurnBundle{.key = 0, .commands = {}, .ackSeqs = {}});
    static_cast<void>(lobby.poll());
    REQUIRE(lobby.takeBegun());

    // A new match's inbox would take keys 5 and 6 as its own future turns.
    host::TurnInbox inbox(0);
    std::vector<net::TurnBundle> turns = lobby.takeTurns();
    REQUIRE(turns.size() == 1);
    CHECK(turns[0].key == 0);
    for (net::TurnBundle& turn : turns) {
        CHECK(inbox.push(std::move(turn)));
    }
    CHECK(inbox.ready(0));
    CHECK(inbox.take(0).has_value());
    for (std::uint64_t tick = 1; tick <= 6; ++tick) {
        CHECK_FALSE(inbox.ready(tick));
    }
}
