#include "lan_room.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <deque>
#include <utility>
#include <vector>

namespace {
    using namespace kr;

    const net::BeaconEndpoint kServer{"192.168.0.9", 50123};
    constexpr std::uint32_t kInstance = 5;

    struct Network {
        std::deque<std::pair<net::BeaconEndpoint, std::vector<std::byte>>> inbox;
        std::vector<std::vector<std::byte>> sent;
    };

    class FakeSocket final : public net::BeaconSocket {
    public:
        explicit FakeSocket(Network& network) : m_network(network) {}

        bool broadcast(std::span<const std::byte>) override { return true; }

        bool send(std::span<const std::byte> bytes, const net::BeaconEndpoint&) override {
            m_network.sent.emplace_back(bytes.begin(), bytes.end());
            return true;
        }

        int receive(std::span<std::byte> buffer, net::BeaconEndpoint& sender) override {
            if (m_network.inbox.empty()) {
                return 0;
            }
            auto [from, bytes] = std::move(m_network.inbox.front());
            m_network.inbox.pop_front();
            std::ranges::copy(bytes, buffer.begin());
            sender = from;
            return static_cast<int>(bytes.size());
        }

    private:
        Network& m_network;
    };

    net::BeaconEntry entry(std::uint32_t instance = kInstance, std::uint64_t firstHeardMs = 0,
                           bool locked = false) {
        net::BeaconEntry e;
        e.address = kServer.address;
        e.instanceId = instance;
        e.snapshot.gamePort = 4567;
        e.snapshot.locked = locked;
        e.sourcePort = kServer.port;
        e.firstHeardMs = firstHeardMs;
        return e;
    }

    menu::ServerRoom room(std::uint32_t instance = kInstance) {
        menu::ServerRoom r;
        r.address = kServer.address;
        r.beaconInstanceId = instance;
        r.type = menu::ServerType::Local;
        return r;
    }

    struct Fixture {
        Network network;
        game::LanRoomDetails details{std::make_unique<FakeSocket>(network)};
        std::vector<net::BeaconEntry> entries{entry()};
        menu::ServerRoom selected = room();

        void reply(const net::LanDetails& answer) {
            const auto request = net::decodeLanRequest(network.sent.back());
            REQUIRE(request);
            network.inbox.emplace_back(kServer, net::encodeLanReply(*request, answer));
        }

        std::vector<menu::ServerRoom> applied() const {
            std::vector<menu::ServerRoom> rooms{room()};
            details.apply(rooms, {});
            return rooms;
        }
    };

    const net::LanDetails kMap{"Map", 2, {}};
}

namespace kr::game {
    TEST_CASE("Hostile LAN text is plain single-line text") {
        CHECK(lanDisplayText("a|b") == "a b");
        CHECK(lanDisplayText("[$0000FF]red[]") == "($0000FF]red(]");
        CHECK(lanDisplayText("[[]x[ok]") == "[(]x[ok]");
        CHECK(lanDisplayText("end[") == "end[");

        net::LanDetails hostile{"[]Map|1", 0, {{"[$FF0000]x|y", 1, 3, true, 0}}};
        const menu::GameInfo info = lanGameInfo(hostile, {});
        CHECK(info.mapName == "(]Map 1");
        REQUIRE(info.players.size() == 1);
        CHECK(info.players[0].name == "($FF0000]x y");
        CHECK(info.players[0].flagSprite == 0);
        CHECK(info.players[0].host);
    }

    TEST_CASE("A late reply after the selection changed is ignored") {
        Fixture f;
        f.entries.push_back(entry(6));
        static_cast<void>(f.details.update(1000, &f.selected, f.entries));
        REQUIRE(f.network.sent.size() == 1);
        f.reply(kMap);
        const menu::ServerRoom other = room(6);
        CHECK(f.details.update(1100, &other, f.entries));
        CHECK(f.applied()[0].detailsKnown == false);
        CHECK_FALSE(f.applied()[0].ping);
        CHECK(f.network.inbox.empty());
    }

    TEST_CASE("Details survive a beacon refresh and clear on expiry, Refresh and deselection") {
        Fixture f;
        static_cast<void>(f.details.update(1000, &f.selected, f.entries));
        f.reply(kMap);
        CHECK(f.details.update(1040, &f.selected, f.entries));
        auto rooms = f.applied();
        CHECK(rooms[0].detailsKnown);
        CHECK(rooms[0].info.mapName == "Map");
        REQUIRE(rooms[0].ping);
        CHECK(*rooms[0].ping == 40);

        // An unchanged entry (the beacon renewed only its timestamp) keeps the result.
        f.entries[0].lastHeardMs = 2000;
        CHECK_FALSE(f.details.update(1500, &f.selected, f.entries));
        CHECK(f.applied()[0].detailsKnown);

        // The row expired and came back: a new first-heard time is a new row.
        f.entries[0].firstHeardMs = 7000;
        CHECK(f.details.update(1600, &f.selected, f.entries));
        CHECK_FALSE(f.applied()[0].detailsKnown);

        f.reply(kMap);
        static_cast<void>(f.details.update(5000, &f.selected, f.entries));
        f.entries.clear();
        CHECK(f.details.update(5100, &f.selected, f.entries));
        CHECK_FALSE(f.applied()[0].ping);

        f.entries.push_back(entry());
        CHECK(f.details.update(9000, nullptr, f.entries) == false);
        CHECK_FALSE(f.applied()[0].detailsKnown);
    }

    TEST_CASE("A locked room gets a ping and no details") {
        Fixture f;
        f.entries[0] = entry(kInstance, 0, true);
        static_cast<void>(f.details.update(1000, &f.selected, f.entries));
        f.reply(kMap);
        static_cast<void>(f.details.update(1010, &f.selected, f.entries));
        const auto rooms = f.applied();
        REQUIRE(rooms[0].ping);
        CHECK(*rooms[0].ping == 10);
        CHECK_FALSE(rooms[0].detailsKnown);
        CHECK(rooms[0].info.mapName.empty());
    }

    TEST_CASE("A measured zero ping is kept apart from an unknown one") {
        Fixture f;
        static_cast<void>(f.details.update(1000, &f.selected, f.entries));
        CHECK_FALSE(f.applied()[0].ping);
        f.reply(kMap);
        static_cast<void>(f.details.update(1000, &f.selected, f.entries));
        REQUIRE(f.applied()[0].ping);
        CHECK(*f.applied()[0].ping == 0);
    }
}
