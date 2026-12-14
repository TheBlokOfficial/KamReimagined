#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <catch2/catch_test_macros.hpp>
#include <enet.h>

#include <cstring>

namespace {

    struct EnetLibraryGuard {
        EnetLibraryGuard() : ok(enet_initialize() == 0) {}
        ~EnetLibraryGuard() {
            if (ok) {
                enet_deinitialize();
            }
        }
        bool ok;
    };

    // Services both hosts until the server reports an event of the wanted type, at most 200 rounds.
    bool serviceUntil(ENetHost* server, ENetHost* client, ENetEventType wanted, ENetEvent& out) {
        for (int i = 0; i < 200; ++i) {
            ENetEvent clientEvent{};
            enet_host_service(client, &clientEvent, 0);
            if (clientEvent.type == ENET_EVENT_TYPE_RECEIVE) {
                enet_packet_destroy(clientEvent.packet);
            }
            if (enet_host_service(server, &out, 10) > 0 && out.type == wanted) {
                return true;
            }
        }
        return false;
    }

}

TEST_CASE("two ENet hosts on localhost connect and exchange a packet", "[net]") {
    EnetLibraryGuard library;
    REQUIRE(library.ok);

    // The fork's sockets are dual-stack IPv6, and Windows refuses to bind an IPv4-mapped address, so the
    // loopback is the IPv6 one; the bound port is read back so parallel runs cannot collide.
    ENetAddress bindAddress{};
    bindAddress.host = enet_v6_localhost;
    bindAddress.port = 0;
    ENetHost* server = enet_host_create(&bindAddress, 2, 2, 0, 0);
    REQUIRE(server != nullptr);

    ENetHost* client = enet_host_create(nullptr, 1, 2, 0, 0);
    REQUIRE(client != nullptr);

    ENetAddress serverAddress{};
    serverAddress.host = enet_v6_localhost;
    REQUIRE(enet_socket_get_address(server->socket, &bindAddress) == 0);
    serverAddress.port = bindAddress.port;
    REQUIRE(serverAddress.port != 0);

    ENetPeer* peer = enet_host_connect(client, &serverAddress, 2, 0);
    REQUIRE(peer != nullptr);

    ENetEvent event{};
    REQUIRE(serviceUntil(server, client, ENET_EVENT_TYPE_CONNECT, event));

    const char payload[] = "kr-smoke";
    ENetPacket* packet = enet_packet_create(payload, sizeof payload, ENET_PACKET_FLAG_RELIABLE);
    REQUIRE(packet != nullptr);
    REQUIRE(enet_peer_send(peer, 0, packet) == 0);

    REQUIRE(serviceUntil(server, client, ENET_EVENT_TYPE_RECEIVE, event));
    REQUIRE(event.packet->dataLength == sizeof payload);
    CHECK(std::memcmp(event.packet->data, payload, sizeof payload) == 0);
    enet_packet_destroy(event.packet);

    enet_host_destroy(client);
    enet_host_destroy(server);
}
