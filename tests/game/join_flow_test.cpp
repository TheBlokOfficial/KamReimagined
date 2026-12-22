#include "fake_transport.hpp"
#include "join_flow.hpp"
#include "join_text.hpp"
#include "player_intents.hpp"
#include "rejoin_key_source.hpp"
#include "remote_lobby.hpp"

#include <kr/host/lobby_room.hpp>
#include <kr/host/turn_inbox.hpp>
#include <kr/net/message.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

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
    CHECK(link->rejoinKey == 1);
    CHECK(joiner.transport->timeouts.empty());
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
                                 .rejoinKey = 91,
                                 .state = seatedState(1),
                                 .backlog = {}},
                {},
                "Location %d",
                [](const content::MapEntry&) { return std::nullopt; }};
    }

    void beginGuestMatch(game::RemoteLobby& lobby, FakeTransport& transport) {
        transport.feedMessage(kHost, guestStart(4));
        transport.feedMessage(kHost, net::MatchSnapshot{.startId = 4, .mapKey = "Map"});
        static_cast<void>(lobby.poll());
        REQUIRE(lobby.takeSnapshot().has_value());
        lobby.reportLoad(std::nullopt);
        transport.feedMessage(kHost, net::MatchBegin{});
        static_cast<void>(lobby.poll());
        REQUIRE(lobby.takeBegun());
    }

    struct ReconnectingGuest {
        game::RemoteLobby lobby = seatedLobby(std::make_unique<FakeTransport>());
        FakeTransport* attempt = nullptr;
        int opened = 0;
        bool connectFails = false;

        ReconnectingGuest() { beginGuestMatch(lobby, active()); }

        FakeTransport& active() { return static_cast<FakeTransport&>(lobby.transport()); }

        void lose(net::DisconnectReason reason) {
            active().feed(kHost, net::ReceivedKind::Disconnected, {}, reason);
        }

        game::RemoteLobby::MatchLinkUpdate poll(std::uint64_t nowMs, std::uint64_t nextKey = 0) {
            return lobby.pollMatch(nowMs, nextKey, [&]() -> std::unique_ptr<net::Transport> {
                ++opened;
                if (connectFails) {
                    return {};
                }
                auto transport = std::make_unique<FakeTransport>();
                transport->feed(kHost, net::ReceivedKind::Connected);
                attempt = transport.get();
                return transport;
            });
        }
    };

    data::LocalizedTexts reconnectTexts(std::string prefix) {
        data::TextLibrary library;
        library.set(610, "The host (%s) has quit");
        library.set(742, "Match in progress.");
        library.set(756, std::move(prefix));
        library.set(757, "The host continued without you :(");
        return data::LocalizedTexts({std::move(library)});
    }

}

TEST_CASE("a guest retains the final vote and presence notices when the match returns to the lobby",
          "[game][join][lobby]") {
    ReconnectingGuest guest;
    guest.active().feedMessage(kHost, net::TurnBundle{.key = 1, .commands = {}, .ackSeqs = {}});
    guest.active().feedMessage(
        kHost, net::PeerStatus{.hand = 2, .status = net::PeerPresence::Left, .owner = 0, .dropped = true});
    guest.active().feedMessage(kHost,
                               net::VoteState{.hand = 0, .needMore = 0, .outcome = net::VoteOutcome::Passed});
    guest.active().feedMessage(kHost, net::ReturnToLobby{});

    static_cast<void>(guest.poll(0));
    REQUIRE(guest.lobby.takeReturn());
    CHECK(guest.lobby.takeTurns().empty());
    const auto statuses = guest.lobby.takeStatus();
    REQUIRE(statuses.size() == 1);
    CHECK(statuses.front().dropped);
    const auto votes = guest.lobby.takeVotes();
    REQUIRE(votes.size() == 1);
    CHECK(votes.front().outcome == net::VoteOutcome::Passed);
    CHECK(votes.front().hand == 0);
    CHECK(votes.front().needMore == 0);
}

TEST_CASE("a guest keeps the match chat, the lines that arrive with a rejoin acceptance included",
          "[game][join][reconnect]") {
    ReconnectingGuest guest;
    guest.active().feedMessage(kHost, net::LobbyChatLine{.senderRow = 0, .text = "before"});
    static_cast<void>(guest.poll(0));
    const std::vector<game::LobbyChat> before = guest.lobby.takeChat();
    REQUIRE(before.size() == 1);
    CHECK(before[0].text == "before");

    guest.lose(net::DisconnectReason::TimedOut);
    static_cast<void>(guest.poll(1000));
    static_cast<void>(guest.poll(4000, 10));
    REQUIRE(guest.attempt != nullptr);
    guest.attempt->feedMessage(kHost, net::RejoinAccepted{.peer = 42});
    guest.attempt->feedMessage(kHost, net::LobbyChatLine{.senderRow = 0, .text = "welcome back"});
    REQUIRE(std::holds_alternative<net::RejoinAccepted>(guest.poll(4001)));
    const std::vector<game::LobbyChat> after = guest.lobby.takeChat();
    REQUIRE(after.size() == 1);
    CHECK(after[0].text == "welcome back");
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
    CHECK(transport->timeouts.empty());

    transport->feedMessage(kHost, net::MatchBegin{});
    static_cast<void>(lobby.poll());
    CHECK(lobby.takeBegun());
    CHECK(transport->timeouts == decltype(transport->timeouts){{kHost, 10000, 10000}});
    CHECK_FALSE(lobby.takeBegun());
    CHECK_FALSE(lobby.starting());
}

TEST_CASE("a remote lobby sends drop requests for the match owner only", "[game][join][lobby]") {
    auto fake = std::make_unique<FakeTransport>();
    FakeTransport* transport = fake.get();
    game::RemoteLobby lobby = seatedLobby(std::move(fake));
    const bool ownsAtBegin = GENERATE(false, true);
    auto state = seatedState(2);
    state.owner = ownsAtBegin ? kGuestId : kOwner;
    transport->feedMessage(kHost, net::LobbyStateMsg{.state = state});
    beginGuestMatch(lobby, *transport);
    CHECK(lobby.ownsMatch() == ownsAtBegin);

    transport->feedMessage(kHost, net::Waiting{.hands = {0}});
    transport->feedMessage(kHost, net::PeerStatus{.hand = 0, .status = net::PeerPresence::Lost, .owner = 1});
    static_cast<void>(lobby.poll());
    CHECK(lobby.takeStatus().size() == 1);
    CHECK(lobby.ownsMatch());
    lobby.requestDrop(2);
    CHECK(transport->sentOf<net::DropRequest>().empty());
    lobby.requestDrop(0);
    const auto requests = transport->sentOf<net::DropRequest>();
    REQUIRE(requests.size() == 1);
    CHECK(requests.front().hand == 0);

    transport->feedMessage(kHost,
                           net::PeerStatus{.hand = 0, .status = net::PeerPresence::Returned, .owner = 0});
    static_cast<void>(lobby.poll());
    CHECK_FALSE(lobby.ownsMatch());
    lobby.requestDrop(0);
    CHECK(transport->sentOf<net::DropRequest>().size() == 1);
}

TEST_CASE("guest reconnect waits three seconds and repeats eight-second attempts", "[game][reconnect]") {
    ReconnectingGuest guest;
    FakeTransport* const oldLink = &guest.active();
    guest.lose(net::DisconnectReason::TimedOut);
    CHECK(std::get<game::WaitMode>(guest.poll(100)) == game::WaitMode::Reconnecting);
    for (int i = 0; i < 3; ++i) {
        const auto connectAt = 3100 + static_cast<std::uint64_t>(i) * 11000;
        CHECK(std::get<game::WaitMode>(guest.poll(connectAt - 1)) == game::WaitMode::Reconnecting);
        CHECK(guest.opened == i);
        CHECK(std::get<game::WaitMode>(guest.poll(connectAt, 49)) == game::WaitMode::Reconnecting);
        REQUIRE(guest.opened == i + 1);
        REQUIRE(guest.attempt->sent.size() == 1);
        const auto& [peer, message] = guest.attempt->sent.front();
        const auto& request = std::get<net::Rejoin>(message);
        CHECK(peer == kHost);
        CHECK(request.nextKey == 49);
        CHECK(request.rejoinKey == 91);
        CHECK(guest.attempt->timeouts.empty());
        CHECK(std::get<game::WaitMode>(guest.poll(connectAt + 7999)) == game::WaitMode::Reconnecting);
        guest.attempt->feedMessage(kHost, net::RejoinAccepted{.peer = 99});
        CHECK(std::get<game::WaitMode>(guest.poll(connectAt + 8000)) == game::WaitMode::Reconnecting);
        CHECK(&guest.active() == oldLink);
    }
    guest.connectFails = true;
    CHECK(std::get<game::WaitMode>(guest.poll(36100)) == game::WaitMode::Reconnecting);
    CHECK(guest.opened == 4);
    CHECK(std::get<game::WaitMode>(guest.poll(39099)) == game::WaitMode::Reconnecting);
    CHECK(guest.opened == 4);
    guest.connectFails = false;
    CHECK(std::get<game::WaitMode>(guest.poll(39100)) == game::WaitMode::Reconnecting);
    CHECK(guest.opened == 5);
}

TEST_CASE("guest reconnect installs each accepted link and retains its resync batch", "[game][reconnect]") {
    ReconnectingGuest guest;
    for (const net::PeerId id : {42u, 57u}) {
        const std::uint64_t at = id * 1000;
        guest.lose(net::DisconnectReason::TimedOut);
        CHECK(std::get<game::WaitMode>(guest.poll(at)) == game::WaitMode::Reconnecting);
        CHECK(std::get<game::WaitMode>(guest.poll(at + 3000, 10)) == game::WaitMode::Reconnecting);
        guest.attempt->feedMessage(kHost, net::RejoinAccepted{.peer = id, .lastIntentSeq = 3});
        guest.attempt->feedMessage(kHost, net::TurnBundle{.key = 10, .commands = {}, .ackSeqs = {}});
        guest.attempt->feedMessage(kHost, net::Waiting{.hands = {0}});
        guest.attempt->feedMessage(kHost, net::GameSpeed{.tenths = 20});
        const auto update = guest.poll(at + 3001);
        CHECK(std::get<net::RejoinAccepted>(update).lastIntentSeq == 3);
        CHECK(&guest.active() == guest.attempt);
        CHECK(guest.lobby.self() == id);
        CHECK(guest.active().timeouts == decltype(guest.active().timeouts){{kHost, 10000, 10000}});
        CHECK_FALSE(guest.lobby.left().has_value());
        const auto turns = guest.lobby.takeTurns();
        REQUIRE(turns.size() == 1);
        CHECK(turns.front().key == 10);
        CHECK(guest.lobby.waitedHands() == std::vector<std::uint8_t>{0});
        CHECK(guest.lobby.hostSpeed() == 20);
    }
}

TEST_CASE("a guest reconnect stops at an intentional close or kick", "[game][reconnect]") {
    ReconnectingGuest guest;
    const auto reason = GENERATE(net::DisconnectReason::Closed, net::DisconnectReason::Kicked);
    guest.lose(reason);
    const auto update = guest.poll(0);
    if (reason == net::DisconnectReason::Closed) {
        CHECK(game::guestMatchErrorText(reconnectTexts("Failed: %s"), std::get<game::GuestMatchError>(update),
                                        "Owner") == "The host (Owner) has quit");
    } else {
        CHECK(std::get<game::WaitMode>(update) == game::WaitMode::Refused);
    }
    static_cast<void>(guest.poll(100000));
    CHECK(guest.opened == 0);
}

TEST_CASE("a guest reconnect shows a final refusal even when the link then closes", "[game][reconnect]") {
    ReconnectingGuest guest;
    const auto reason = GENERATE(net::RejoinRefusedReason::Dropped, net::RejoinRefusedReason::Unknown,
                                 net::RejoinRefusedReason::NotInMatch);
    guest.lose(net::DisconnectReason::TimedOut);
    static_cast<void>(guest.poll(0));
    static_cast<void>(guest.poll(3000));
    REQUIRE(guest.opened == 1);
    guest.attempt->feedMessage(kHost, net::RejoinRefused{reason});
    guest.attempt->feed(kHost, net::ReceivedKind::Disconnected);
    const auto update = guest.poll(3050);
    if (reason == net::RejoinRefusedReason::Dropped) {
        CHECK(std::get<game::WaitMode>(update) == game::WaitMode::Refused);
        CHECK(game::rejoinFailureText(reconnectTexts("Failed:"), reason) ==
              "Failed: The host continued without you :(");
    } else {
        CHECK(game::guestMatchErrorText(reconnectTexts("Failed: %s"), std::get<game::GuestMatchError>(update),
                                        "") == "Failed: Match in progress.");
    }
    CHECK(guest.poll(100000).index() == update.index());
    CHECK(guest.opened == 1);
}

TEST_CASE("guest reconnect replays the unreceived suffix before new intents", "[game][reconnect]") {
    FakeTransport oldLink;
    FakeTransport replacement;
    game::PlayerIntents intents;
    intents.send(oldLink, kHost, 0, sim::Surrender{});
    intents.acknowledge(0);
    for (int i = 0; i < 3; ++i) {
        intents.send(oldLink, kHost, 0, sim::Surrender{});
    }
    const std::uint32_t lastReceived = GENERATE(1u, net::kNoSeq);
    host::TurnInbox inbox(10);
    REQUIRE(inbox.push({.key = 10, .commands = {}, .ackSeqs = {}}));
    REQUIRE(inbox.push({.key = 11, .commands = {}, .ackSeqs = {}}));
    // Both buffered turns ran after the request named key 10 and before acceptance.
    REQUIRE(inbox.take(10).has_value());
    REQUIRE(inbox.take(11).has_value());
    intents.resume(replacement, kHost, lastReceived, inbox.nextKey());
    REQUIRE_FALSE(replacement.sent.empty());
    CHECK(std::get<net::TickDone>(replacement.sent.back().second).ticks == 12);
    intents.send(replacement, kHost, 0, sim::Surrender{});

    std::vector<std::uint32_t> sequences;
    for (const net::Intent& resent : replacement.sentOf<net::Intent>()) {
        sequences.push_back(resent.clientSeq);
    }
    const std::vector<std::uint32_t> expected = lastReceived == net::kNoSeq
                                                    ? std::vector<std::uint32_t>{1, 2, 3, 4}
                                                    : std::vector<std::uint32_t>{2, 3, 4};
    CHECK(sequences == expected);
    std::vector<sim::IssuedCommand> pending;
    intents.appendPending(pending);
    CHECK(pending.size() == 4);
    for (std::uint32_t seq : {1u, 2u, 3u, 4u}) {
        intents.acknowledge(seq);
    }
    pending.clear();
    intents.appendPending(pending);
    CHECK(pending.empty());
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
