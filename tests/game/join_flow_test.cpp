#include "join_flow.hpp"
#include "remote_lobby.hpp"

#include <kr/host/lobby_room.hpp>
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

    // A transport the test feeds by hand; it records what was sent and every disconnect.
    class FakeTransport final : public net::Transport {
    public:
        bool send(PeerId to, std::vector<std::byte> bytes, net::Lane) override {
            const auto decoded = net::decodeMessage(bytes);
            REQUIRE(decoded.has_value());
            sent.emplace_back(to, *decoded);
            return true;
        }
        std::vector<net::Received> poll() override { return std::exchange(queued, {}); }
        void disconnect(PeerId to, std::uint32_t data) override { disconnected.emplace_back(to, data); }
        std::uint32_t roundTripMs(PeerId) const override { return 0; }

        void feed(PeerId from, net::ReceivedKind kind, std::vector<std::byte> bytes = {},
                  net::DisconnectReason reason = net::DisconnectReason::Closed, std::uint8_t version = 0) {
            queued.push_back({.from = from,
                              .bytes = std::move(bytes),
                              .kind = kind,
                              .reason = reason,
                              .remoteVersion = version});
        }
        void feedMessage(PeerId from, const net::Message& message) {
            feed(from, net::ReceivedKind::Data, net::encodeMessage(message));
        }

        template <class T> [[nodiscard]] std::vector<T> sentOf() const {
            std::vector<T> result;
            for (const auto& [to, message] : sent) {
                if (const auto* found = std::get_if<T>(&message)) {
                    result.push_back(*found);
                }
            }
            return result;
        }

        std::vector<net::Received> queued;
        std::vector<std::pair<PeerId, net::Message>> sent;
        std::vector<std::pair<PeerId, std::uint32_t>> disconnected;
    };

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

    joiner.transport->feedMessage(kHost, net::JoinAccepted{.peer = kGuestId});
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
        kOwner, [](std::string_view) -> std::optional<host::LobbyMap> { return std::nullopt; }, 1);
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
