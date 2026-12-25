#include "../support/rejoin_key_source.hpp"

#include <kr/host/lobby_room.hpp>
#include <kr/host/peer_router.hpp>
#include <kr/net/message.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

    using namespace kr::net;
    using kr::host::JoinPolicy;
    using kr::host::LobbyMap;
    using kr::host::LobbyRoom;
    using kr::host::PeerRouter;

    constexpr PeerId kOwner = 1;
    constexpr PeerId kGuest = 5;
    constexpr std::string_view kLabel = "v0.1.0 (abc1234)";
    constexpr std::uint64_t kFingerprint = 77;

    std::optional<LobbyMap> noMaps(std::string_view) {
        return std::nullopt;
    }

    // A transport the test feeds by hand; it records what was sent and every disconnect.
    class FakeTransport final : public Transport {
    public:
        bool send(PeerId to, std::vector<std::byte> bytes, Lane) override {
            const auto decoded = decodeMessage(bytes);
            REQUIRE(decoded.has_value());
            sent.emplace_back(to, *decoded);
            return true;
        }
        std::vector<Received> poll() override { return std::exchange(queued, {}); }
        void disconnect(PeerId to, std::uint32_t data) override { disconnected.emplace_back(to, data); }
        void setPeerTimeout(PeerId, std::uint32_t, std::uint32_t) override {}
        std::uint32_t roundTripMs(PeerId) const override { return 0; }

        void feed(PeerId from, ReceivedKind kind, std::vector<std::byte> bytes = {}) {
            queued.push_back({.from = from, .bytes = std::move(bytes), .kind = kind});
        }
        void feedMessage(PeerId from, const Message& message) {
            feed(from, ReceivedKind::Data, encodeMessage(message));
        }

        // The last message sent to `to`, if any.
        const Message* lastTo(PeerId to) const {
            for (auto it = sent.rbegin(); it != sent.rend(); ++it) {
                if (it->first == to) {
                    return &it->second;
                }
            }
            return nullptr;
        }

        std::vector<Received> queued;
        std::vector<std::pair<PeerId, Message>> sent;
        std::vector<std::pair<PeerId, std::uint32_t>> disconnected;
    };

    LobbyJoin joinOf(std::string name, std::string label = std::string(kLabel),
                     std::uint64_t fingerprint = kFingerprint, std::string password = {}) {
        return LobbyJoin{.name = std::move(name),
                         .flag = 1,
                         .label = std::move(label),
                         .rulesFingerprint = fingerprint,
                         .password = std::move(password)};
    }

    LobbyRequest request(LobbyRequestKind kind, std::uint8_t row = 0, std::string text = {}) {
        return LobbyRequest{.kind = kind, .row = row, .value = 0, .text = std::move(text)};
    }

    // A room with the owner seated, wired to one fake transport, and a join policy.
    struct Fixture {
        explicit Fixture(bool playerBuild = false, std::string hostLabel = std::string(kLabel))
            : room(kOwner, noMaps, 1, kr::testing::testRejoinKeys()) {
            room.setJoinPolicy(
                {.label = hostLabel, .rulesFingerprint = kFingerprint, .playerBuild = playerBuild});
            REQUIRE(room.addPeer(transport, kOwner));
            room.receive(kOwner, joinOf("Owner", hostLabel));
            REQUIRE(room.seated(kOwner));
        }

        void guestJoins(const LobbyJoin& joining, PeerId peer = kGuest) {
            if (!room.seated(peer)) {
                static_cast<void>(room.addPeer(transport, peer));
            }
            room.receive(peer, joining);
        }

        JoinRefusedReason refusal(PeerId peer = kGuest) const {
            const Message* last = transport.lastTo(peer);
            REQUIRE(last != nullptr);
            REQUIRE(std::holds_alternative<JoinRefused>(*last));
            return std::get<JoinRefused>(*last).reason;
        }

        FakeTransport transport;
        LobbyRoom room;
    };

    void fillRoom(Fixture& fixture) {
        for (std::uint8_t row = 1; row < kMaxLobbySlots; ++row) {
            fixture.room.receive(kOwner,
                                 LobbyRequest{.kind = LobbyRequestKind::SetSlotKind,
                                              .row = row,
                                              .value = static_cast<std::uint32_t>(LobbySlotKind::Closed)});
        }
    }

}

TEST_CASE("join check refuses in Remake's order and hands the refused peer to takeDropped", "[host]") {
    SECTION("a wrong password is asked again before any other check, and the peer stays pending") {
        Fixture fixture;
        fixture.room.receive(kOwner, request(LobbyRequestKind::SetPassword, 0, "secret"));
        REQUIRE(fixture.room.state().locked);
        fixture.guestJoins(joinOf("Guest", "other label", 1, "wrong"));
        REQUIRE(std::holds_alternative<PasswordRequired>(*fixture.transport.lastTo(kGuest)));
        CHECK_FALSE(fixture.room.seated(kGuest));
        CHECK(fixture.room.takeDropped().empty());

        fixture.guestJoins(joinOf("Guest", std::string(kLabel), kFingerprint, "secret"));
        CHECK(fixture.room.seated(kGuest));
    }
    SECTION("a different label is WrongVersion with the host label, before the fingerprint") {
        Fixture fixture;
        fixture.guestJoins(joinOf("Guest", "v9", 1));
        CHECK(fixture.refusal() == JoinRefusedReason::WrongVersion);
        CHECK(std::get<JoinRefused>(*fixture.transport.lastTo(kGuest)).hostLabel == kLabel);
        const auto dropped = fixture.room.takeDropped();
        REQUIRE(dropped.size() == 1);
        CHECK(dropped[0].peer == kGuest);
        CHECK(dropped[0].transport == &fixture.transport);
        CHECK_FALSE(fixture.room.seated(kGuest));
    }
    SECTION("a different fingerprint is DataFiles, before a full room") {
        Fixture fixture;
        fillRoom(fixture);
        fixture.guestJoins(joinOf("Guest", std::string(kLabel), 1));
        CHECK(fixture.refusal() == JoinRefusedReason::DataFiles);
    }
    SECTION("a full room is RoomFull, before a taken name") {
        Fixture fixture;
        fillRoom(fixture);
        fixture.guestJoins(joinOf("Owner"));
        CHECK(fixture.refusal() == JoinRefusedReason::RoomFull);
    }
    SECTION("a taken name is NameTaken") {
        Fixture fixture;
        fixture.guestJoins(joinOf("Owner"));
        CHECK(fixture.refusal() == JoinRefusedReason::NameTaken);
        CHECK(fixture.room.takeDropped().size() == 1);
    }
    SECTION("a clash of the default name seats the joiner numbered, the same for every peer") {
        Fixture fixture;
        fixture.guestJoins(joinOf("NoName"));
        fixture.guestJoins(joinOf("NoName"), 9);
        REQUIRE(fixture.room.seated(9));
        for (const PeerId peer : {kGuest, PeerId{9}}) {
            const Message* last = fixture.transport.lastTo(peer);
            REQUIRE(last != nullptr);
            REQUIRE(std::holds_alternative<LobbyStateMsg>(*last));
            std::vector<std::string> names;
            for (const auto& slot : std::get<LobbyStateMsg>(*last).state.slots) {
                if (slot.kind == LobbySlotKind::Human) {
                    names.push_back(slot.name);
                }
            }
            CHECK(names == std::vector<std::string>{"Owner", "NoName", "NoName 2"});
        }
    }
    SECTION("equal dirty labels join in a development build and are refused in a player build") {
        Fixture development(false, "v0.1.0 (abc1234-dirty)");
        development.guestJoins(joinOf("Guest", "v0.1.0 (abc1234-dirty)"));
        CHECK(development.room.seated(kGuest));

        Fixture player(true, "v0.1.0 (abc1234-dirty)");
        player.guestJoins(joinOf("Guest", "v0.1.0 (abc1234-dirty)"));
        CHECK(player.refusal() == JoinRefusedReason::WrongVersion);

        Fixture cleanHost(true);
        cleanHost.guestJoins(joinOf("Guest", "v0.1.0 (unknown)"));
        CHECK(cleanHost.refusal() == JoinRefusedReason::WrongVersion);
    }
    SECTION("a room nobody configured refuses every joiner but the owner") {
        LobbyRoom room(kOwner, noMaps, 1, kr::testing::testRejoinKeys());
        FakeTransport transport;
        REQUIRE(room.addPeer(transport, kOwner));
        room.receive(kOwner, LobbyJoin{.name = "Owner"});
        REQUIRE(room.seated(kOwner));
        REQUIRE(room.addPeer(transport, kGuest));
        room.receive(kGuest, joinOf("Guest"));
        CHECK_FALSE(room.seated(kGuest));
        REQUIRE(std::holds_alternative<JoinRefused>(*transport.lastTo(kGuest)));
        CHECK(std::get<JoinRefused>(*transport.lastTo(kGuest)).reason == JoinRefusedReason::WrongVersion);
    }
    SECTION("acceptAnyBuild leaves only the slot checks") {
        LobbyRoom room(kOwner, noMaps, 1, kr::testing::testRejoinKeys());
        room.acceptAnyBuild();
        FakeTransport transport;
        REQUIRE(room.addPeer(transport, kOwner));
        room.receive(kOwner, LobbyJoin{.name = "Owner"});
        REQUIRE(room.addPeer(transport, kGuest));
        room.receive(kGuest, LobbyJoin{.name = "Guest"});
        CHECK(room.seated(kGuest));
    }
}

TEST_CASE("only the owner sets the password and the owner is never asked for it", "[host]") {
    Fixture fixture;
    fixture.guestJoins(joinOf("Guest"));
    REQUIRE(fixture.room.seated(kGuest));
    fixture.room.receive(kGuest, request(LobbyRequestKind::SetPassword, 0, "mine"));
    CHECK_FALSE(fixture.room.state().locked);

    fixture.room.receive(kOwner, request(LobbyRequestKind::SetPassword, 0, "secret"));
    CHECK(fixture.room.state().locked);
    fixture.room.receive(kOwner, joinOf("Owner", "other", 0));
    CHECK(fixture.room.seated(kOwner));

    fixture.room.receive(kOwner, request(LobbyRequestKind::SetPassword));
    CHECK_FALSE(fixture.room.state().locked);
}

TEST_CASE("router disconnects refused, kicked, banned and stale pending peers", "[host]") {
    LobbyRoom room(kOwner, noMaps, 1, kr::testing::testRejoinKeys());
    room.setJoinPolicy({.label = std::string(kLabel), .rulesFingerprint = kFingerprint});
    FakeTransport transport;
    PeerRouter router(room);
    router.addEndpoint(transport);

    transport.feed(kOwner, ReceivedKind::Connected);
    transport.feedMessage(kOwner, joinOf("Owner"));
    transport.feed(kGuest, ReceivedKind::Connected);
    transport.feedMessage(kGuest, joinOf("Guest"));
    transport.feed(9, ReceivedKind::Connected);
    transport.feedMessage(9, joinOf("Bad", "v9"));
    router.poll(0);
    REQUIRE(room.seated(kGuest));

    SECTION("a refused join is disconnected after the refusal was sent") {
        REQUIRE(transport.disconnected.size() == 1);
        CHECK(transport.disconnected[0].first == 9);
        CHECK(transport.disconnected[0].second ==
              packDisconnectData(DisconnectReason::Closed, kProtocolVersion));
        CHECK(std::holds_alternative<JoinRefused>(*transport.lastTo(9)));
    }
    SECTION("a kick disconnects with Kicked and a ban with Banned, and the ban survives a rejoin") {
        transport.disconnected.clear();
        transport.feedMessage(kOwner, request(LobbyRequestKind::Kick, 1));
        router.poll(1);
        REQUIRE(transport.disconnected.size() == 1);
        CHECK(transport.disconnected[0] ==
              std::make_pair(kGuest, packDisconnectData(DisconnectReason::Kicked, kProtocolVersion)));
        transport.feed(kGuest, ReceivedKind::Disconnected);
        router.poll(2);

        transport.feed(kGuest, ReceivedKind::Connected);
        transport.feedMessage(kGuest, joinOf("Guest"));
        router.poll(3);
        REQUIRE(room.seated(kGuest));

        transport.disconnected.clear();
        transport.feedMessage(kOwner, request(LobbyRequestKind::Ban, 1));
        router.poll(4);
        REQUIRE(transport.disconnected.size() == 1);
        CHECK(transport.disconnected[0] ==
              std::make_pair(kGuest, packDisconnectData(DisconnectReason::Banned, kProtocolVersion)));
        transport.feed(kGuest, ReceivedKind::Disconnected);
        router.poll(5);

        transport.disconnected.clear();
        transport.feed(kGuest, ReceivedKind::Connected);
        transport.feedMessage(kGuest, joinOf("Guest"));
        router.poll(6);
        CHECK_FALSE(room.seated(kGuest));
        REQUIRE(transport.disconnected.size() == 1);
        CHECK(transport.disconnected[0] ==
              std::make_pair(kGuest, packDisconnectData(DisconnectReason::Banned, kProtocolVersion)));
    }
    SECTION("a peer that holds no slot 60 s after it connected is disconnected once") {
        transport.disconnected.clear();
        transport.feed(20, ReceivedKind::Connected);
        router.poll(1000);
        router.poll(60999);
        CHECK(transport.disconnected.empty());
        router.poll(61000);
        router.poll(62000);
        REQUIRE(transport.disconnected.size() == 1);
        CHECK(transport.disconnected[0] ==
              std::make_pair(PeerId{20}, packDisconnectData(DisconnectReason::TimedOut, kProtocolVersion)));
    }
}
