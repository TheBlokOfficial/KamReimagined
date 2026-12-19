#include <kr/net/beacon.hpp>
#include <kr/net/enet_library.hpp>
#include <kr/net/lan_client.hpp>
#include <kr/net/lan_details.hpp>
#include <kr/net/message.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <deque>
#include <functional>
#include <thread>
#include <utility>

namespace {
    using namespace kr::net;
    using namespace std::chrono_literals;

    const BeaconSnapshot kSnapshot{BeaconState::Lobby, 2, 8, false, "Room", 4567};
    const BeaconEndpoint kServer{"192.168.0.9", 50123};

    LanDetails maximum() {
        LanDetails details{std::string(kMaxLobbyText, 'm'), 15, {}};
        for (std::size_t i = 0; i < kMaxLobbySlots; ++i) {
            details.players.push_back({std::string(kMaxLanPlayerNameBytes, 'p'), 6, 26, i == 0, 0xffffffffu});
        }
        return details;
    }

    struct Datagram {
        BeaconEndpoint from;
        std::vector<std::byte> bytes;
        int error{};
    };

    struct Sent {
        BeaconEndpoint to;
        std::vector<std::byte> bytes;
    };

    struct Network {
        std::deque<Datagram> inbox;
        std::vector<Sent> sent;
        bool failSend{};
        int broadcasts{};
        bool failBroadcast{};
    };

    class FakeSocket final : public BeaconSocket {
    public:
        explicit FakeSocket(Network& network) : m_network(network) {}

        bool broadcast(std::span<const std::byte>) override {
            ++m_network.broadcasts;
            return !m_network.failBroadcast;
        }

        bool send(std::span<const std::byte> bytes, const BeaconEndpoint& destination) override {
            if (m_network.failSend) {
                return false;
            }
            m_network.sent.push_back({destination, {bytes.begin(), bytes.end()}});
            return true;
        }

        int receive(std::span<std::byte> buffer, BeaconEndpoint& sender) override {
            if (m_network.inbox.empty()) {
                return 0;
            }
            auto datagram = std::move(m_network.inbox.front());
            m_network.inbox.pop_front();
            if (datagram.error != 0) {
                return datagram.error;
            }
            REQUIRE(datagram.bytes.size() <= buffer.size());
            std::ranges::copy(datagram.bytes, buffer.begin());
            sender = datagram.from;
            return static_cast<int>(datagram.bytes.size());
        }

    private:
        Network& m_network;
    };

    TEST_CASE("Details round-trip at the maximum and for ping-only projections") {
        const LanRequest request{0xaabbccdd, 4567, 0x0102030405060708};
        const auto full = encodeLanReply(request, maximum());
        CHECK(full.size() == kMaxLanReplyBytes);
        const auto decoded = decodeLanReply(full);
        REQUIRE(decoded);
        CHECK(decoded->request == request);
        CHECK(decoded->details == maximum());

        const auto empty = encodeLanReply(request, {});
        CHECK(empty.size() == 23);
        const auto ping = decodeLanReply(empty);
        REQUIRE(ping);
        CHECK(ping->details == LanDetails{});

        LanDetails mapOnly{"Map", 3, {}};
        CHECK(decodeLanReply(encodeLanReply(request, mapOnly))->details == mapOnly);
    }

    TEST_CASE("Details request is exactly 1200 bytes of header and zeroes") {
        const LanRequest request{7, 4567, 99};
        auto bytes = encodeLanRequest(request);
        REQUIRE(bytes.size() == kLanRequestBytes);
        CHECK(bytes[0] == std::byte{'K'});
        CHECK(bytes[3] == std::byte{'Q'});
        CHECK(
            std::ranges::all_of(std::span(bytes).subspan(20), [](std::byte b) { return b == std::byte{}; }));
        CHECK(decodeLanRequest(bytes) == request);
        CHECK(encodeLanRequest({7, 0, 99}).empty());

        for (const std::size_t n : {std::size_t{0}, std::size_t{19}, std::size_t{20}, kLanRequestBytes - 1}) {
            CHECK_FALSE(decodeLanRequest(std::span(bytes).first(n)));
        }
        auto longer = bytes;
        longer.push_back({});
        CHECK_FALSE(decodeLanRequest(longer));
        auto dirty = bytes;
        dirty.back() = std::byte{1};
        CHECK_FALSE(decodeLanRequest(dirty));
        for (const std::size_t offset :
             {std::size_t{0}, std::size_t{4}, std::size_t{5}, std::size_t{10}, std::size_t{11}}) {
            auto bad = bytes;
            bad[offset] ^= std::byte{0x55};
            CAPTURE(offset);
            CHECK(((offset == 10 || offset == 11) ? decodeLanRequest(bad).has_value()
                                                  : !decodeLanRequest(bad).has_value()));
        }
        auto portless = bytes;
        portless[10] = portless[11] = std::byte{};
        CHECK_FALSE(decodeLanRequest(portless));
        // A reply is never a request and a request is never a reply.
        CHECK_FALSE(decodeLanReply(bytes));
        CHECK_FALSE(decodeLanRequest(encodeLanReply(request, {})));
    }

    TEST_CASE("Details reply decoding rejects every malformed form") {
        const LanRequest request{7, 4567, 99};
        LanDetails details{"Map", 2, {{"Ann", 1, 2, true, 0}, {"Bob", 2, 3, false, 5}}};
        const auto bytes = encodeLanReply(request, details);
        REQUIRE(decodeLanReply(bytes));
        for (std::size_t n = 0; n < bytes.size(); ++n) {
            CAPTURE(n);
            CHECK_FALSE(decodeLanReply(std::span(bytes).first(n)));
        }
        auto trailing = bytes;
        trailing.push_back({});
        CHECK_FALSE(decodeLanReply(trailing));
        auto oversize = std::vector<std::byte>(kMaxLanReplyBytes + 1);
        CHECK_FALSE(decodeLanReply(oversize));

        // Offsets: header 20, map length 20, "Map" 21..23, speed 24, count 25, first player from 26.
        const auto rejects = [&](std::size_t offset, std::uint8_t value) {
            auto bad = bytes;
            bad[offset] = std::byte{value};
            CAPTURE(offset, value);
            CHECK_FALSE(decodeLanReply(bad));
        };
        rejects(0, 0);
        rejects(4, 2);
        rejects(5, kProtocolVersion + 1);
        rejects(24, 16);
        rejects(25, 13);
        rejects(21, '\n');
        rejects(21, 0x80);
        rejects(26 + 1 + 3, 7);                     // team
        rejects(26 + 1 + 3 + 1, 27);                // colour
        rejects(26 + 1 + 3 + 2, 2);                 // boolean
        rejects(26 + 1 + 3 + 3 + 4 + 1 + 3 + 2, 1); // a second host

        LanDetails two = details;
        two.players[1].host = true;
        CHECK(encodeLanReply(request, two).empty());
        LanDetails bad = details;
        bad.players[0].name = "x\xc3";
        CHECK(encodeLanReply(request, bad).empty());
        bad = details;
        bad.players.resize(13);
        CHECK(encodeLanReply(request, bad).empty());
        bad = details;
        bad.mapName.assign(256, 'x');
        CHECK(encodeLanReply(request, bad).empty());
        bad = details;
        bad.players[0].name.assign(65, 'x');
        CHECK(encodeLanReply(request, bad).empty());
        CHECK(encodeLanReply({7, 0, 1}, details).empty());
    }

    TEST_CASE("Public labels are capped on a UTF-8 boundary and emptied when invalid") {
        CHECK(lanLabel("Ann", 16) == "Ann");
        CHECK(lanLabel("aŁbc", 2) == "a");
        CHECK(lanLabel("aŁbc", 3) == "aŁ");
        CHECK(lanLabel("🌲🌲", 5) == "🌲");
        CHECK(lanLabel("a\nb", 16).empty());
        CHECK(lanLabel("a\xc3", 16).empty());
        CHECK(lanLabel("", 16).empty());
    }

    struct Host {
        Network network;
        BeaconAnnouncer announcer{std::make_unique<FakeSocket>(network)};
        LanDetails details{"Map", 1, {{"Ann", 1, 1, true, 0}}};
        int reads{};

        BeaconAnnouncer::DetailsSource source() {
            return [this] {
                ++reads;
                return details;
            };
        }

        LanRequest request(std::uint64_t nonce = 1) {
            return {*announcer.instanceId(), kSnapshot.gamePort, nonce};
        }

        void push(std::vector<std::byte> bytes, BeaconEndpoint from = kServer) {
            network.inbox.push_back({std::move(from), std::move(bytes)});
        }
    };

    TEST_CASE("Responder answers each valid request once, to the source, with a smaller packet") {
        Host host;
        host.push(encodeLanRequest(host.request()));
        CHECK(host.announcer.tick(0, kSnapshot, host.source()));
        REQUIRE(host.network.sent.size() == 1);
        const auto& reply = host.network.sent[0];
        CHECK(reply.to == kServer);
        CHECK(reply.bytes.size() < kLanRequestBytes);
        const auto decoded = decodeLanReply(reply.bytes);
        REQUIRE(decoded);
        CHECK(decoded->request == host.request());
        CHECK(decoded->details == host.details);

        // A reply is never answered and one request never causes a second reply.
        host.push(reply.bytes);
        host.announcer.tick(1, kSnapshot, host.source());
        CHECK(host.network.sent.size() == 1);
    }

    TEST_CASE("Responder ignores every request it should not answer") {
        Host host;
        host.network.failBroadcast = true;
        host.push(encodeLanRequest(host.request()));
        CHECK_FALSE(host.announcer.tick(0, kSnapshot, host.source()));
        CHECK(host.network.sent.empty());
        host.network.failBroadcast = false;
        host.network.inbox.clear();

        REQUIRE(host.announcer.tick(2000, kSnapshot, host.source()));
        auto wrongInstance = host.request();
        wrongInstance.instanceId ^= 1;
        auto wrongPort = host.request();
        ++wrongPort.gamePort;
        host.push(encodeLanRequest(wrongInstance));
        host.push(encodeLanRequest(wrongPort));
        host.push(encodeBeacon(1, kSnapshot));
        auto padded = encodeLanRequest(host.request());
        padded.push_back({});
        host.push(padded);
        padded.resize(kLanRequestBytes - 1);
        host.push(padded);
        host.push(encodeLanRequest(host.request()), {"192.168.0.9", 0});
        host.push(encodeLanRequest(host.request()), {"255.255.255.255", 5000});
        host.push(encodeLanRequest(host.request()), {"224.0.0.1", 5000});
        host.push(encodeLanRequest(host.request()), {"not an address", 5000});
        host.network.inbox.push_back({{}, {}, -2});
        host.announcer.tick(2001, kSnapshot, host.source());
        host.announcer.tick(2002, kSnapshot, host.source());
        CHECK(host.network.inbox.empty());
        CHECK(host.network.sent.empty());
        CHECK(host.reads == 0);

        host.push(encodeLanRequest(host.request()));
        host.announcer.tick(2003, kSnapshot);
        CHECK(host.network.sent.empty());
        CHECK(host.network.inbox.size() == 1);
    }

    TEST_CASE("Responder budgets datagrams per tick and replies per second") {
        Host host;
        REQUIRE(host.announcer.tick(0, kSnapshot, host.source()));
        for (int i = 0; i < 100; ++i) {
            host.push(encodeLanRequest(host.request(static_cast<std::uint64_t>(i))));
        }
        host.announcer.tick(1, kSnapshot, host.source());
        CHECK(host.network.sent.size() == 8);
        CHECK(host.network.inbox.size() == 92);
        for (int i = 0; i < 3; ++i) {
            host.announcer.tick(2 + i, kSnapshot, host.source());
        }
        CHECK(host.network.sent.size() == 32);
        host.announcer.tick(5, kSnapshot, host.source());
        CHECK(host.network.sent.size() == 32);
        CHECK(host.network.inbox.size() == 60);
        host.announcer.tick(1002, kSnapshot, host.source());
        CHECK(host.network.sent.size() == 40);
    }

    TEST_CASE("Responder reads the live details for every request, and locked rooms send ping only") {
        Host host;
        REQUIRE(host.announcer.tick(0, kSnapshot, host.source()));
        bool locked = false;
        const auto source = [&]() -> LanDetails { return locked ? LanDetails{} : host.details; };
        host.push(encodeLanRequest(host.request(1)));
        host.announcer.tick(1, kSnapshot, source);
        locked = true;
        host.push(encodeLanRequest(host.request(2)));
        host.announcer.tick(2, kSnapshot, source);
        REQUIRE(host.network.sent.size() == 2);
        CHECK(decodeLanReply(host.network.sent[0].bytes)->details == host.details);
        CHECK(decodeLanReply(host.network.sent[1].bytes)->details == LanDetails{});

        // An unencodable projection still answers the ping.
        host.details.players[0].name = "bad\n";
        locked = false;
        host.push(encodeLanRequest(host.request(3)));
        host.announcer.tick(3, kSnapshot, source);
        REQUIRE(host.network.sent.size() == 3);
        const auto last = decodeLanReply(host.network.sent[2].bytes);
        REQUIRE(last);
        CHECK(last->request.nonce == 3);
        CHECK(last->details == LanDetails{});
    }

    TEST_CASE("Lobby projection follows the live lock between broadcasts and sanitises names") {
        LobbyState state;
        state.owner = 5;
        state.mapKey = "Map";
        state.speedStep = 2;
        state.slots.resize(4);
        state.slots[0] = {.kind = LobbySlotKind::Human, .peer = 5, .name = "Ann", .team = 1, .color = 3};
        state.slots[1] = {.kind = LobbySlotKind::Closed};
        state.slots[2] = {.kind = LobbySlotKind::Human, .peer = 2, .name = "Stand-in"};
        state.slots[3] = {.kind = LobbySlotKind::Human, .peer = 7, .name = "bad\nname"};

        Host host;
        const auto source = [&] { return lanDetailsFromLobby(state, 2); };
        REQUIRE(host.announcer.tick(0, kSnapshot, source));
        host.push(encodeLanRequest(host.request(1)));
        host.announcer.tick(1, kSnapshot, source);
        state.locked = true;
        host.push(encodeLanRequest(host.request(2)));
        host.announcer.tick(2, kSnapshot, source);
        state.locked = false;
        host.push(encodeLanRequest(host.request(3)));
        host.announcer.tick(3, kSnapshot, source);
        REQUIRE(host.network.sent.size() == 3);

        const auto open = decodeLanReply(host.network.sent[0].bytes);
        REQUIRE(open);
        CHECK(open->details.mapName == "Map");
        REQUIRE(open->details.players.size() == 2);
        CHECK(open->details.players[0].name == "Ann");
        CHECK(open->details.players[0].host);
        CHECK(open->details.players[1].name.empty());
        CHECK_FALSE(open->details.players[1].host);
        CHECK(decodeLanReply(host.network.sent[1].bytes)->details == LanDetails{});
        CHECK(decodeLanReply(host.network.sent[2].bytes)->details == open->details);
    }

    TEST_CASE("Lobby projection caps a long multibyte name on a character boundary") {
        LobbyState state;
        state.slots.resize(1);
        state.slots[0] = {.kind = LobbySlotKind::Human, .peer = 1, .name = std::string(63, 'a') + "Ł"};
        const LanDetails details = lanDetailsFromLobby(state);
        REQUIRE(details.players.size() == 1);
        CHECK(details.players[0].name == std::string(63, 'a'));
        CHECK(lanLabel(std::string(70, 'x'), kMaxBeaconNameBytes).size() == kMaxBeaconNameBytes);
    }

    TEST_CASE("Listener keeps the latest source port and the first-heard time of a row") {
        Network network;
        BeaconListener listener(std::make_unique<FakeSocket>(network));
        const auto beacon = [&](std::uint16_t port) {
            network.inbox.push_back({{"192.168.0.9", port}, encodeBeacon(5, kSnapshot)});
        };
        beacon(1000);
        REQUIRE(listener.poll(100));
        CHECK(listener.entries()[0].sourcePort == 1000);
        beacon(1000);
        CHECK_FALSE(listener.poll(200));
        beacon(2000);
        CHECK(listener.poll(300));
        CHECK(listener.entries()[0].sourcePort == 2000);
        CHECK(listener.entries()[0].firstHeardMs == 100);
        CHECK(listener.entries()[0].lastHeardMs == 300);
        // The same endpoint returning in the poll that expires it is a new row.
        beacon(2000);
        CHECK(listener.poll(6300));
        CHECK(listener.entries()[0].firstHeardMs == 6300);
    }

    LanTarget target(std::uint64_t firstHeardMs = 0) {
        return {kServer, 5, 4567, false, firstHeardMs};
    }

    struct Browser {
        Network network;
        LanDetailsClient client{std::make_unique<FakeSocket>(network)};

        LanRequest lastRequest() const {
            REQUIRE_FALSE(network.sent.empty());
            const auto decoded = decodeLanRequest(network.sent.back().bytes);
            REQUIRE(decoded);
            return *decoded;
        }

        void reply(LanRequest request, const LanDetails& details = {}, BeaconEndpoint from = kServer) {
            network.inbox.push_back({std::move(from), encodeLanReply(request, details)});
        }
    };

    TEST_CASE("Client measures the round trip of the matching reply") {
        Browser browser;
        const LanDetails details{"Map", 1, {{"Ann", 1, 1, true, 0}}};
        browser.client.update(1000, target());
        REQUIRE(browser.network.sent.size() == 1);
        CHECK(browser.network.sent[0].to == kServer);
        CHECK(browser.network.sent[0].bytes.size() == kLanRequestBytes);
        CHECK_FALSE(browser.client.result());
        browser.reply(browser.lastRequest(), details);
        browser.client.update(1042, target());
        REQUIRE(browser.client.result());
        CHECK(browser.client.result()->pingMs == 42);
        CHECK(browser.client.result()->details == details);

        // A measured zero is a result.
        browser.client.update(3000, target());
        browser.reply(browser.lastRequest());
        browser.client.update(3000, target());
        REQUIRE(browser.client.result());
        CHECK(browser.client.result()->pingMs == 0);
    }

    TEST_CASE("Client discards replies that do not match the outstanding request") {
        Browser browser;
        browser.client.update(0, target());
        const auto request = browser.lastRequest();
        auto other = request;
        other.nonce ^= 1;
        browser.reply(other);
        other = request;
        other.instanceId ^= 1;
        browser.reply(other);
        other = request;
        ++other.gamePort;
        browser.reply(other);
        browser.reply(request, {}, {"192.168.0.10", kServer.port});
        browser.reply(request, {}, {kServer.address, static_cast<std::uint16_t>(kServer.port + 1)});
        browser.network.inbox.push_back({kServer, encodeLanRequest(request)});
        browser.network.inbox.push_back({kServer, std::vector<std::byte>(kMaxLanReplyBytes + 1)});
        browser.network.inbox.push_back({{}, {}, -2});
        browser.client.update(10, target());
        CHECK_FALSE(browser.client.result());

        // A reply after the deadline does not count either, and neither does a duplicate.
        browser.reply(request);
        browser.client.update(1001, target());
        CHECK_FALSE(browser.client.result());
        browser.client.update(2000, target());
        const auto second = browser.lastRequest();
        CHECK(second.nonce != request.nonce);
        browser.reply(request);
        browser.client.update(2010, target());
        CHECK_FALSE(browser.client.result());
        browser.reply(second);
        browser.reply(second);
        browser.client.update(2020, target());
        REQUIRE(browser.client.result());
        CHECK(browser.client.result()->pingMs == 20);
        browser.network.inbox.clear();
        browser.reply(second);
        browser.client.update(2030, target());
        CHECK(browser.client.result()->pingMs == 20);
    }

    TEST_CASE("Client sends once per two seconds, times out and clears the result") {
        Browser browser;
        browser.client.update(0, target());
        browser.reply(browser.lastRequest());
        browser.client.update(100, target());
        REQUIRE(browser.client.result());
        browser.client.update(1999, target());
        CHECK(browser.network.sent.size() == 1);
        browser.client.update(2000, target());
        CHECK(browser.network.sent.size() == 2);
        CHECK(browser.client.result());
        browser.client.update(2999, target());
        CHECK(browser.client.result());
        browser.client.update(3001, target());
        CHECK_FALSE(browser.client.result());
        browser.client.update(3999, target());
        CHECK(browser.network.sent.size() == 2);
        browser.client.update(4000, target());
        CHECK(browser.network.sent.size() == 3);
    }

    TEST_CASE("Client restarts on any selection change but never faster than every 250 ms") {
        Browser browser;
        browser.client.update(1000, target());
        browser.reply(browser.lastRequest());
        browser.client.update(1010, target());
        REQUIRE(browser.client.result());

        auto moved = target();
        moved.endpoint.port = 50124;
        browser.client.update(1020, moved);
        CHECK_FALSE(browser.client.result());
        CHECK(browser.network.sent.size() == 1);
        browser.client.update(1249, moved);
        CHECK(browser.network.sent.size() == 1);
        browser.client.update(1250, moved);
        REQUIRE(browser.network.sent.size() == 2);
        CHECK(browser.network.sent[1].to == moved.endpoint);

        // A reply to the cancelled request cannot satisfy the new one.
        const auto stale = decodeLanRequest(browser.network.sent[0].bytes);
        browser.reply(*stale, {}, moved.endpoint);
        browser.client.update(1300, moved);
        CHECK_FALSE(browser.client.result());

        for (const auto& change : std::vector<std::function<void(LanTarget&)>>{
                 [](LanTarget& t) { ++t.gamePort; }, [](LanTarget& t) { ++t.instanceId; },
                 [](LanTarget& t) { t.locked = !t.locked; }, [](LanTarget& t) { ++t.firstHeardMs; },
                 [](LanTarget& t) { t.endpoint.address = "192.168.0.10"; }}) {
            const auto before = browser.network.sent.size();
            change(moved);
            browser.client.update(1301, moved);
            CHECK(browser.network.sent.size() == before);
            browser.client.update(1301 + 250 * (before + 1), moved);
            CHECK(browser.network.sent.size() == before + 1);
        }

        browser.reply(browser.lastRequest());
        browser.client.update(100000, moved);
        browser.client.update(100001, std::nullopt);
        CHECK_FALSE(browser.client.result());
        const auto sent = browser.network.sent.size();
        browser.client.update(200000, std::nullopt);
        CHECK(browser.network.sent.size() == sent);
    }

    TEST_CASE("Client drops details for a locked row and survives socket failures") {
        Browser browser;
        auto locked = target();
        locked.locked = true;
        browser.client.update(0, locked);
        browser.reply(browser.lastRequest(), {"Map", 1, {{"Ann", 1, 1, true, 0}}});
        browser.client.update(5, locked);
        REQUIRE(browser.client.result());
        CHECK(browser.client.result()->pingMs == 5);
        CHECK(browser.client.result()->details == LanDetails{});

        browser.network.failSend = true;
        browser.client.update(2000, locked);
        CHECK_FALSE(browser.client.result());
        browser.network.failSend = false;
        browser.client.update(4000, locked);
        CHECK(browser.network.sent.size() == 2);

        for (int i = 0; i < 20; ++i) {
            browser.reply(browser.lastRequest());
        }
        browser.client.update(4010, locked);
        CHECK(browser.network.inbox.size() == 12);

        browser.network.inbox.clear();
        browser.network.inbox.push_back({{}, {}, -1});
        browser.client.update(4020, locked);
        CHECK_FALSE(browser.client.result());
        const auto sent = browser.network.sent.size();
        browser.client.update(9000, locked);
        CHECK(browser.network.sent.size() == sent);

        LanDetailsClient offline(nullptr);
        offline.update(0, locked);
        CHECK_FALSE(offline.result());
    }

    TEST_CASE("Client refuses targets that are not unicast endpoints") {
        Browser browser;
        for (const auto& endpoint : {BeaconEndpoint{"255.255.255.255", 1}, BeaconEndpoint{"224.0.0.1", 1},
                                     BeaconEndpoint{"0.0.0.0", 1}, BeaconEndpoint{"192.168.0.9", 0},
                                     BeaconEndpoint{"example.com", 1}, BeaconEndpoint{}}) {
            auto bad = target();
            bad.endpoint = endpoint;
            browser.client.update(0, bad);
            CHECK(browser.network.sent.empty());
        }
        CHECK(kServer.unicast());
        CHECK(BeaconEndpoint{"::1", 1}.unicast());
    }

    TEST_CASE("Details round trip over real UDP using the actual broadcast source", "[slow]") {
        EnetLibrary library;
        REQUIRE(library.ok());
        auto listenerSocket = openBeaconReceiver();
        REQUIRE(listenerSocket);
        BeaconListener listener(std::move(listenerSocket));
        BeaconAnnouncer first(openBeaconSender());
        BeaconAnnouncer second(openBeaconSender());
        const BeaconSnapshot snapshotA{BeaconState::Lobby, 2, 8, false, "A", 4001};
        const BeaconSnapshot snapshotB{BeaconState::Lobby, 1, 8, false, "B", 4002};
        const LanDetails detailsA{"MapA", 2, {{"Ann", 1, 3, true, 0}, {"Bob", 2, 4, false, 0}}};
        const LanDetails detailsB{"MapB", 3, {{"Cid", 1, 3, true, 0}}};
        LanDetailsClient client(openBeaconSender());

        const auto start = std::chrono::steady_clock::now();
        const auto now = [&] {
            return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
                                                  std::chrono::steady_clock::now() - start)
                                                  .count());
        };
        std::optional<LanTarget> selected;
        while (now() < 4000) {
            const auto t = now();
            REQUIRE(first.tick(t, snapshotA, [&] { return detailsA; }));
            REQUIRE(second.tick(t, snapshotB, [&] { return detailsB; }));
            listener.poll(t, std::nullopt);
            for (const auto& entry : listener.entries()) {
                if (entry.instanceId == first.instanceId()) {
                    REQUIRE(entry.sourcePort != 0);
                    selected = LanTarget{{entry.address, entry.sourcePort},
                                         entry.instanceId,
                                         entry.snapshot.gamePort,
                                         false,
                                         entry.firstHeardMs};
                }
            }
            client.update(t, selected);
            if (client.result()) {
                break;
            }
            std::this_thread::sleep_for(5ms);
        }
        REQUIRE(client.result());
        CHECK(client.result()->details == detailsA);
        CHECK(client.result()->pingMs < 1000);

        // The responder's socket still broadcasts after answering.
        REQUIRE(first.tick(now() + 2000, snapshotA, [&] { return detailsA; }));
    }
}
