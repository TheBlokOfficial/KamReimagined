#include <kr/net/enet_library.hpp>
#include <kr/net/enet_transport.hpp>

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <thread>
#include <utility>
#include <vector>

namespace {

    using namespace kr::net;

    constexpr PeerId kServerFirst = 10;
    constexpr PeerId kClientFirst = 20;

    std::vector<std::byte> bytes(unsigned char value) {
        return {std::byte{value}};
    }

    // Everything one endpoint reported while the test waited for something else.
    struct Inbox {
        std::vector<Received> entries;

        void take(EnetTransport& transport) {
            for (Received& received : transport.poll()) {
                entries.push_back(std::move(received));
            }
        }

        int count(ReceivedKind kind) const {
            int n = 0;
            for (const Received& received : entries) {
                n += received.kind == kind ? 1 : 0;
            }
            return n;
        }
    };

    // Services both endpoints until `done` holds, at most ~2 s.
    template <typename Done>
    bool pump(EnetTransport& a, Inbox& inboxA, EnetTransport& b, Inbox& inboxB, Done done) {
        for (int i = 0; i < 2000; ++i) {
            inboxA.take(a);
            inboxB.take(b);
            if (done()) {
                return true;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        return false;
    }

    // A host on the IPv6 loopback with an OS-chosen port, so parallel runs cannot collide.
    std::unique_ptr<EnetTransport> listenLocal(const EnetLibrary& library, EnetOptions options = {}) {
        return EnetTransport::listen(library, kServerFirst, 0, 4, true, options);
    }

}

TEST_CASE("enet transport carries a message per lane both ways", "[net]") {
    EnetLibrary library;
    REQUIRE(library.ok());
    auto server = listenLocal(library);
    REQUIRE(server != nullptr);
    REQUIRE(server->port() != 0);
    auto client = EnetTransport::connect(library, kClientFirst, "::1", server->port());
    REQUIRE(client != nullptr);

    Inbox atServer;
    Inbox atClient;
    REQUIRE(pump(*server, atServer, *client, atClient, [&] {
        return atServer.count(ReceivedKind::Connected) == 1 && atClient.count(ReceivedKind::Connected) == 1;
    }));
    CHECK(atServer.entries.front().from == kServerFirst);
    CHECK(atClient.entries.front().from == kClientFirst);

    REQUIRE(client->send(kClientFirst, bytes(1), Lane::Control));
    REQUIRE(client->send(kClientFirst, bytes(2), Lane::Bulk));
    REQUIRE(server->send(kServerFirst, bytes(3), Lane::Control));
    REQUIRE(pump(*server, atServer, *client, atClient, [&] {
        return atServer.count(ReceivedKind::Data) == 2 && atClient.count(ReceivedKind::Data) == 1;
    }));
    CHECK(atServer.entries[1].bytes == bytes(1));
    CHECK(atServer.entries[2].bytes == bytes(2));
    CHECK(atServer.entries[1].from == kServerFirst);
    CHECK(atClient.entries[1].bytes == bytes(3));
    CHECK(client->roundTripMs(kClientFirst) > 0);
    CHECK_FALSE(client->send(kClientFirst + 5, bytes(1)));
}

TEST_CASE("enet transport delivers queued messages before a disconnect and reports its reason", "[net]") {
    EnetLibrary library;
    REQUIRE(library.ok());
    auto server = listenLocal(library);
    REQUIRE(server != nullptr);
    auto client = EnetTransport::connect(library, kClientFirst, "::1", server->port());
    REQUIRE(client != nullptr);

    Inbox atServer;
    Inbox atClient;
    REQUIRE(pump(*server, atServer, *client, atClient,
                 [&] { return atServer.count(ReceivedKind::Connected) == 1; }));

    REQUIRE(server->send(kServerFirst, bytes(7)));
    server->disconnect(kServerFirst, packDisconnectData(DisconnectReason::Kicked, kProtocolVersion));
    REQUIRE(pump(*server, atServer, *client, atClient, [&] {
        return atClient.count(ReceivedKind::Disconnected) == 1 &&
               atServer.count(ReceivedKind::Disconnected) == 1;
    }));

    int messageIndex = -1;
    int disconnectIndex = -1;
    for (int i = 0; i < static_cast<int>(atClient.entries.size()); ++i) {
        const Received& entry = atClient.entries[static_cast<std::size_t>(i)];
        (entry.kind == ReceivedKind::Data ? messageIndex : disconnectIndex) = i;
    }
    REQUIRE(messageIndex >= 0);
    CHECK(messageIndex < disconnectIndex);
    const Received& left = atClient.entries[static_cast<std::size_t>(disconnectIndex)];
    CHECK(left.reason == DisconnectReason::Kicked);
    CHECK(left.remoteVersion == kProtocolVersion);
    CHECK_FALSE(server->send(kServerFirst, bytes(1)));
}

TEST_CASE("enet transport refuses another protocol version and tells the joiner both", "[net]") {
    EnetLibrary library;
    REQUIRE(library.ok());
    auto server = listenLocal(library);
    REQUIRE(server != nullptr);
    const auto otherVersion = static_cast<std::uint8_t>(kProtocolVersion + 1);
    auto client = EnetTransport::connect(library, kClientFirst, "::1", server->port(),
                                         EnetOptions{.protocolVersion = otherVersion});
    REQUIRE(client != nullptr);

    Inbox atServer;
    Inbox atClient;
    REQUIRE(pump(*server, atServer, *client, atClient,
                 [&] { return atClient.count(ReceivedKind::Disconnected) == 1; }));
    const Received& left = atClient.entries.back();
    CHECK(left.reason == DisconnectReason::WrongVersion);
    CHECK(left.remoteVersion == kProtocolVersion);
    CHECK(atServer.entries.empty());
}

TEST_CASE("enet transport changes only the named peer's timeout for reconnect", "[net][reconnect]") {
    EnetLibrary library;
    REQUIRE(library.ok());
    auto server = listenLocal(library);
    REQUIRE(server != nullptr);
    auto first = EnetTransport::connect(library, kClientFirst, "::1", server->port());
    REQUIRE(first != nullptr);
    Inbox atServer;
    Inbox atFirst;
    REQUIRE(pump(*server, atServer, *first, atFirst, [&] {
        return atServer.count(ReceivedKind::Connected) == 1 && atFirst.count(ReceivedKind::Connected) == 1;
    }));
    auto second = EnetTransport::connect(library, kClientFirst, "::1", server->port());
    REQUIRE(second != nullptr);
    Inbox atSecond;
    REQUIRE(pump(*server, atServer, *second, atSecond, [&] {
        return atServer.count(ReceivedKind::Connected) == 2 && atSecond.count(ReceivedKind::Connected) == 1;
    }));
    const PeerId firstId = atServer.entries[0].from;
    const PeerId secondId = atServer.entries[1].from;

    server->setPeerTimeout(firstId, 20, 20);
    server->setPeerTimeout(secondId + 1, 20, 20);
    REQUIRE(server->send(firstId, bytes(1)));
    REQUIRE(server->send(secondId, bytes(2)));
    // Neither client is serviced, so neither of these reliable packets will be acknowledged.
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(800);
    while (std::chrono::steady_clock::now() < deadline) {
        atServer.take(*server);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    REQUIRE(atServer.count(ReceivedKind::Disconnected) == 1);
    CHECK(atServer.entries.back().from == firstId);
    CHECK(atServer.entries.back().reason == DisconnectReason::TimedOut);
    CHECK_FALSE(server->send(firstId, bytes(3)));
    REQUIRE(server->send(secondId, bytes(4)));
}
