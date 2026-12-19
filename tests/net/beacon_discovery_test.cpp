#include <kr/net/beacon.hpp>
#include <kr/net/message.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <deque>
#include <utility>

namespace {
    using namespace kr::net;

    const BeaconSnapshot kLobby{BeaconState::Lobby, 1, 8, false, "Room", 4567};
    const BeaconSnapshot kGame{BeaconState::Game, 4, 6, true, "Second", 4568};
    const std::string kHost = "192.168.0.1";

    struct Datagram {
        std::string address;
        std::vector<std::byte> bytes;
        int error{};
        std::uint16_t port{50000};
    };

    struct Network {
        std::deque<Datagram> queue;
        bool failSend{};
        int attempts{};
        int closed{};

        void push(std::string address, std::uint32_t id, const BeaconSnapshot& snapshot = kLobby) {
            queue.push_back({std::move(address), encodeBeacon(id, snapshot)});
        }
    };

    class FakeSocket final : public BeaconSocket {
    public:
        explicit FakeSocket(Network& network) : m_network(network) {}

        ~FakeSocket() override { ++m_network.closed; }

        bool broadcast(std::span<const std::byte> bytes) override {
            ++m_network.attempts;
            if (m_network.failSend) {
                return false;
            }
            m_network.queue.push_back({kHost, {bytes.begin(), bytes.end()}});
            return true;
        }

        bool send(std::span<const std::byte>, const BeaconEndpoint&) override { return false; }

        int receive(std::span<std::byte> buffer, BeaconEndpoint& sender) override {
            if (m_network.queue.empty()) {
                return 0;
            }
            auto datagram = std::move(m_network.queue.front());
            m_network.queue.pop_front();
            if (datagram.error != 0) {
                return datagram.error;
            }
            if (datagram.bytes.size() > buffer.size()) {
                return -2;
            }
            std::ranges::copy(datagram.bytes, buffer.begin());
            sender = {std::move(datagram.address), datagram.port};
            return static_cast<int>(datagram.bytes.size());
        }

    private:
        Network& m_network;
    };

    TEST_CASE("Beacon announcer uses the current snapshot every two seconds until destroyed") {
        Network network;
        BeaconListener listener(std::make_unique<FakeSocket>(network));
        {
            BeaconAnnouncer announcer(std::make_unique<FakeSocket>(network));
            const auto id = announcer.instanceId();
            REQUIRE(id);
            REQUIRE(announcer.tick(77, kLobby));
            REQUIRE(listener.poll(77));
            REQUIRE(listener.entries().size() == 1);
            CHECK(listener.entries()[0].address == kHost);
            CHECK(listener.entries()[0].instanceId == *id);
            CHECK(listener.entries()[0].snapshot == kLobby);

            announcer.tick(2076, kLobby);
            CHECK(network.attempts == 1);
            REQUIRE(announcer.tick(2077, kGame));
            REQUIRE(listener.poll(2077));
            REQUIRE(listener.entries().size() == 1);
            CHECK(listener.entries()[0].instanceId == *id);
            CHECK(listener.entries()[0].snapshot == kGame);

            REQUIRE(announcer.tick(4077, kGame));
            CHECK(network.attempts == 3);
            CHECK_FALSE(listener.poll(4077));
        }
        CHECK(network.closed == 1);
        CHECK_FALSE(listener.poll(10076));
        REQUIRE(listener.entries().size() == 1);
        CHECK(listener.poll(10077));
        CHECK(listener.entries().empty());
    }

    TEST_CASE("Beacon discovery tolerates unavailable sockets and limits failed sends") {
        BeaconAnnouncer disabled(nullptr);
        CHECK_FALSE(disabled.instanceId());
        CHECK_FALSE(disabled.tick(0, kLobby));
        BeaconListener offline(nullptr);
        CHECK_FALSE(offline.listening());
        CHECK_FALSE(offline.poll(0));
        CHECK(offline.entries().empty());

        Network network;
        BeaconAnnouncer announcer(std::make_unique<FakeSocket>(network));
        network.failSend = true;
        CHECK_FALSE(announcer.tick(0, kLobby));
        network.failSend = false;
        announcer.tick(1999, kLobby);
        CHECK(network.attempts == 1);
        CHECK_FALSE(announcer.tick(2000, {}));
        CHECK(network.attempts == 1);
        REQUIRE(announcer.tick(12000, kGame));
        announcer.tick(12001, kGame);
        CHECK(network.attempts == 2);
        CHECK(network.queue.size() == 1);
    }

    TEST_CASE("Beacon keys include the source address and instance but exclude the game port") {
        Network network;
        BeaconListener listener(std::make_unique<FakeSocket>(network));
        network.push(kHost, 0);
        network.push(kHost, 1);
        network.push("192.168.0.2", 0);
        network.push(kHost, 0, kGame);
        REQUIRE(listener.poll(0));
        REQUIRE(listener.entries().size() == 3);
        CHECK(listener.entries()[0].snapshot == kGame);
        CHECK(listener.entries()[1].instanceId == 1);
        CHECK(listener.entries()[2].address == "192.168.0.2");
        listener.refresh();
        CHECK(listener.entries().empty());
        CHECK(network.closed == 0);
        network.push(kHost, 0);
        REQUIRE(listener.poll(100));
        REQUIRE(listener.entries().size() == 1);
        listener.poll(6100);
        CHECK(listener.entries().empty());
        network.push(kHost, 0);
        CHECK(listener.poll(6101));
        CHECK(listener.entries().size() == 1);
    }

    TEST_CASE("Beacon listener ignores its own id on every adapter and rejects incompatible updates") {
        Network network;
        BeaconListener listener(std::make_unique<FakeSocket>(network));
        network.push(kHost, 0);
        network.push("192.168.1.1", 0);
        network.push(kHost, 1);
        REQUIRE(listener.poll(0, 0));
        REQUIRE(listener.entries().size() == 1);
        CHECK(listener.entries()[0].instanceId == 1);

        network.push(kHost, 1, kGame);
        network.queue.back().bytes[5] = std::byte{kProtocolVersion} ^ std::byte{1};
        network.push(kHost, 1, kGame);
        network.queue.back().bytes.pop_back();
        network.push(kHost, 1, kGame);
        network.queue.back().bytes.resize(kMaxBeaconBytes + 1);
        CHECK_FALSE(listener.poll(5999, 0));
        REQUIRE(listener.entries().size() == 1);
        CHECK(listener.entries()[0].snapshot == kLobby);
        CHECK(listener.poll(6000, 0));
        CHECK(listener.entries().empty());
    }

    TEST_CASE("Beacon listener budgets truncated datagrams and closes only on fatal receive errors") {
        Network network;
        BeaconListener listener(std::make_unique<FakeSocket>(network));
        for (int i = 0; i < 63; ++i) {
            network.queue.push_back({{}, {}, -2});
        }
        network.push(kHost, 1);
        network.queue.push_back({{}, {}, -1});
        network.push(kHost, 2);
        CHECK(listener.poll(0));
        REQUIRE(listener.entries().size() == 1);
        CHECK(listener.listening());
        CHECK(network.queue.size() == 2);
        listener.poll(1);
        CHECK_FALSE(listener.listening());
        CHECK(network.closed == 1);
        listener.poll(6000);
        CHECK(listener.entries().empty());
        CHECK(network.queue.size() == 1);
    }

    TEST_CASE("Beacon listener drops new keys at both caps while still refreshing existing keys") {
        Network network;
        BeaconListener listener(std::make_unique<FakeSocket>(network));
        for (std::uint32_t id = 1; id <= 9; ++id) {
            network.push(kHost, id);
        }
        listener.poll(0);
        REQUIRE(listener.entries().size() == 8);
        CHECK(listener.entries().front().instanceId == 1);
        CHECK(listener.entries().back().instanceId == 8);

        for (int host = 2; host <= 32; ++host) {
            for (std::uint32_t id = 1; id <= 8; ++id) {
                network.push("192.168.0." + std::to_string(host), id);
            }
        }
        for (int i = 0; i < 4; ++i) {
            listener.poll(1);
        }
        REQUIRE(listener.entries().size() == 256);
        network.push("192.168.0.33", 1);
        network.push(kHost, 1, kGame);
        REQUIRE(listener.poll(5999));
        REQUIRE(listener.entries().size() == 256);
        CHECK(listener.entries().front().snapshot == kGame);
        CHECK(std::ranges::none_of(listener.entries(),
                                   [](const auto& entry) { return entry.address == "192.168.0.33"; }));

        network.push(kHost, 9);
        listener.poll(6000);
        REQUIRE(listener.entries().size() == 250);
        CHECK(listener.entries().back().instanceId == 9);
    }
}
