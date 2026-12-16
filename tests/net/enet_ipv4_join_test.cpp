#include <kr/net/enet_library.hpp>
#include <kr/net/enet_transport.hpp>

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <thread>

namespace {

    using namespace kr::net;

    // True when the client reports Connected within ~2 s while both sides are serviced.
    bool connects(EnetTransport& server, EnetTransport& client) {
        bool clientConnected = false;
        for (int i = 0; i < 2000 && !clientConnected; ++i) {
            static_cast<void>(server.poll());
            for (const Received& received : client.poll()) {
                clientConnected = clientConnected || received.kind == ReceivedKind::Connected;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        return clientConnected;
    }

}

// Documents a known bug: EnetTransport::connect turns an IPv4 literal into a non-mapped IPv6 address, so a
// guest that joins by IPv4 address never reaches the host. [!shouldfail] turns red once the bug is fixed;
// then drop the tag.
TEST_CASE("a host bound to any address accepts a guest that connects by IPv4 literal",
          "[net][slow][!shouldfail]") {
    EnetLibrary library;
    REQUIRE(library.ok());
    auto server = EnetTransport::listen(library, 10, 0, 4, false);
    REQUIRE(server != nullptr);
    REQUIRE(server->port() != 0);

    SECTION("127.0.0.1") {
        auto client = EnetTransport::connect(library, 20, "127.0.0.1", server->port());
        REQUIRE(client != nullptr);
        CHECK(connects(*server, *client));
    }

    SECTION("the machine's LAN IPv4 from KR_TEST_LAN_IPV4") {
        const char* lan = std::getenv("KR_TEST_LAN_IPV4");
        if (lan == nullptr) {
            SKIP("KR_TEST_LAN_IPV4 not set");
        }
        auto client = EnetTransport::connect(library, 20, lan, server->port());
        REQUIRE(client != nullptr);
        CHECK(connects(*server, *client));
    }
}
