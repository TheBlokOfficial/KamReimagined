#include "../support/rejoin_key_source.hpp"

#include <kr/host/lobby_room.hpp>
#include <kr/host/peer_router.hpp>
#include <kr/net/message.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace {

    using namespace kr::net;
    using kr::host::LobbyMap;
    using kr::host::LobbyRoom;
    using kr::host::PeerRouter;

    constexpr PeerId kOwner = 1;
    constexpr PeerId kGuest = 5;

    std::optional<LobbyMap> noMaps(std::string_view) {
        return std::nullopt;
    }

    // A transport the test feeds entries to by hand.
    class FakeTransport final : public Transport {
    public:
        bool send(PeerId to, std::vector<std::byte> bytes, Lane) override {
            sent.emplace_back(to, std::move(bytes));
            return true;
        }
        std::vector<Received> poll() override { return std::exchange(queued, {}); }
        void disconnect(PeerId, std::uint32_t) override {}
        void setPeerTimeout(PeerId, std::uint32_t, std::uint32_t) override {}
        std::uint32_t roundTripMs(PeerId) const override { return 0; }

        void feed(PeerId from, ReceivedKind kind, std::vector<std::byte> bytes = {}) {
            queued.push_back({.from = from, .bytes = std::move(bytes), .kind = kind});
        }

        std::vector<Received> queued;
        std::vector<std::pair<PeerId, std::vector<std::byte>>> sent;
    };

    std::vector<std::byte> join(const char* name) {
        return encodeMessage(LobbyJoin{.name = name, .flag = 1});
    }

    // Counts what the room sent to `transport` for peer `to`.
    std::size_t sentTo(const FakeTransport& transport, PeerId to) {
        std::size_t n = 0;
        for (const auto& entry : transport.sent) {
            n += entry.first == to ? 1 : 0;
        }
        return n;
    }

}

TEST_CASE("router registers a connecting peer, routes its lobby messages and removes it on disconnect",
          "[host]") {
    LobbyRoom room(kOwner, noMaps, 1, kr::testing::testRejoinKeys());
    room.acceptAnyBuild();
    FakeTransport transport;
    PeerRouter router(room);
    router.addEndpoint(transport);

    transport.feed(kOwner, ReceivedKind::Connected);
    transport.feed(kGuest, ReceivedKind::Connected);
    transport.feed(kOwner, ReceivedKind::Data, join("Owner"));
    transport.feed(kGuest, ReceivedKind::Data, join("Guest"));
    router.poll(0);
    CHECK(room.state().slots[1].kind == LobbySlotKind::Human);
    CHECK(sentTo(transport, kGuest) > 0);

    transport.feed(kGuest, ReceivedKind::Disconnected);
    router.poll(0);
    CHECK(room.state().slots[1].kind != LobbySlotKind::Human);
    const auto lost = router.takeLost();
    REQUIRE(lost.size() == 1);
    CHECK(lost[0].peer == kGuest);
    CHECK(lost[0].removedFromRoom);
    CHECK(router.takeLost().empty());
}

TEST_CASE("router drops messages from a peer that never registered on that endpoint", "[host]") {
    LobbyRoom room(kOwner, noMaps, 1, kr::testing::testRejoinKeys());
    room.acceptAnyBuild();
    FakeTransport registered;
    FakeTransport other;
    PeerRouter router(room);
    router.addEndpoint(registered);
    router.addEndpoint(other);

    registered.feed(kOwner, ReceivedKind::Connected);
    registered.feed(kOwner, ReceivedKind::Data, join("Owner"));
    other.feed(kOwner, ReceivedKind::Data, join("Impostor"));
    other.feed(kGuest, ReceivedKind::Data, join("Stranger"));
    router.poll(0);
    CHECK(room.state().slots[0].name == "Owner");
    CHECK(room.state().slots[1].kind != LobbySlotKind::Human);
    CHECK(other.sent.empty());
}

TEST_CASE("router routes the lobby messages of a local peer the room already holds", "[host]") {
    LobbyRoom room(kOwner, noMaps, 1, kr::testing::testRejoinKeys());
    room.acceptAnyBuild();
    FakeTransport local;
    REQUIRE(room.addPeer(local, kOwner));
    PeerRouter router(room, kOwner);
    router.addLocal(local, kOwner);

    local.feed(kOwner, ReceivedKind::Data, join("Owner"));
    router.poll(0);
    CHECK(room.state().slots[0].name == "Owner");
    CHECK(sentTo(local, kOwner) > 0);
}

TEST_CASE("router's room refuses Promote, and allows it again once the router is gone", "[host]") {
    LobbyRoom room(kOwner, noMaps, 1, kr::testing::testRejoinKeys());
    room.acceptAnyBuild();
    FakeTransport transport;
    const Message promote = LobbyRequest{.kind = LobbyRequestKind::Promote, .row = 1, .value = 0, .text = {}};
    {
        PeerRouter router(room, kOwner);
        router.addEndpoint(transport);
        transport.feed(kOwner, ReceivedKind::Connected);
        transport.feed(kGuest, ReceivedKind::Connected);
        transport.feed(kOwner, ReceivedKind::Data, join("Owner"));
        transport.feed(kGuest, ReceivedKind::Data, join("Guest"));
        router.poll(0);
        REQUIRE(room.state().slots[1].peer == kGuest);

        const std::size_t refused = room.refused();
        transport.feed(kOwner, ReceivedKind::Data, encodeMessage(promote));
        router.poll(0);
        CHECK(room.state().owner == kOwner);
        CHECK(room.refused() == refused + 1);
    }
    room.receive(kOwner, promote);
    CHECK(room.state().owner == kGuest);
}

TEST_CASE("server router's room lets the owner promote and hands the room on when the owner leaves",
          "[host]") {
    LobbyRoom room(std::nullopt, noMaps, 1, kr::testing::testRejoinKeys());
    room.acceptAnyBuild();
    room.setRemoteOwner();
    FakeTransport transport;
    PeerRouter router(room);
    router.addEndpoint(transport);
    transport.feed(kOwner, ReceivedKind::Connected);
    transport.feed(kGuest, ReceivedKind::Connected);
    transport.feed(kOwner, ReceivedKind::Data, join("Owner"));
    transport.feed(kGuest, ReceivedKind::Data, join("Guest"));
    router.poll(0);
    REQUIRE(room.state().owner == kOwner);

    transport.feed(
        kOwner, ReceivedKind::Data,
        encodeMessage(LobbyRequest{.kind = LobbyRequestKind::Promote, .row = 1, .value = 0, .text = {}}));
    router.poll(0);
    CHECK(room.state().owner == kGuest);
    CHECK(room.state().slots[1].ready);
    CHECK_FALSE(room.state().slots[0].ready);

    transport.feed(kGuest, ReceivedKind::Disconnected);
    router.poll(0);
    CHECK(room.state().owner == kOwner);
    CHECK(room.state().slots[0].ready);
}

TEST_CASE("router drops a packet over 64 KiB from a connected member before decoding it", "[host]") {
    LobbyRoom room(kOwner, noMaps, 1, kr::testing::testRejoinKeys());
    room.acceptAnyBuild();
    FakeTransport transport;
    PeerRouter router(room);
    router.addEndpoint(transport);

    transport.feed(kOwner, ReceivedKind::Connected);
    transport.feed(kGuest, ReceivedKind::Connected);
    // A join padded past the cap would decode to a valid LobbyJoin if the cap were missing.
    std::vector<std::byte> padded = join("Owner");
    padded.resize(64 * 1024 + 1);
    transport.feed(kOwner, ReceivedKind::Data, padded);
    transport.feed(kGuest, ReceivedKind::Data, std::vector<std::byte>(16U * 1024 * 1024));
    router.poll(0);
    CHECK(room.state().slots[0].kind != LobbySlotKind::Human);
    transport.feed(kOwner, ReceivedKind::Data, join("Owner"));
    router.poll(0);
    CHECK(room.state().slots[0].name == "Owner");
}

TEST_CASE("router relays a joined peer's lobby chat no more often than the post gap", "[host]") {
    LobbyRoom room(kOwner, noMaps, 1, kr::testing::testRejoinKeys());
    room.acceptAnyBuild();
    FakeTransport transport;
    PeerRouter router(room);
    router.addEndpoint(transport);
    transport.feed(kOwner, ReceivedKind::Connected);
    transport.feed(kOwner, ReceivedKind::Data, join("Owner"));
    router.poll(0);

    const auto chat = kr::net::encodeMessage(
        kr::net::LobbyChatPost{.mode = kr::net::LobbyChatMode::All, .target = 0, .text = "hi"});
    const std::size_t before = sentTo(transport, kOwner);
    for (int i = 0; i < 100; ++i) {
        transport.feed(kOwner, ReceivedKind::Data, chat);
    }
    router.poll(1000);
    CHECK(sentTo(transport, kOwner) == before + 1);
}
