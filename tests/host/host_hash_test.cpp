#include <kr/host/host.hpp>
#include <kr/net/loopback.hpp>
#include <kr/net/message.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>

namespace {

    using kr::host::Host;

    constexpr kr::net::PeerId kOwner = 1;
    constexpr kr::net::PeerId kRed = 2;
    constexpr kr::net::PeerId kBlue = 3;

    kr::net::Message stateHash(std::uint64_t ticks, std::uint64_t hash) {
        return kr::net::StateHash{.ticks = ticks, .hash = hash};
    }

    struct Table {
        kr::net::LoopbackPair owner = kr::net::makeLoopbackPair(0, kOwner);
        kr::net::LoopbackPair red = kr::net::makeLoopbackPair(0, kRed);
        kr::net::LoopbackPair blue = kr::net::makeLoopbackPair(0, kBlue);
        Host host;

        Table() {
            host.addPeer(*owner.first, kOwner, 0);
            host.addPeer(*red.first, kRed, 1, true);
            host.addPeer(*blue.first, kBlue, 2, true);
        }
    };

}

TEST_CASE("a guest hash equal to the host's own raises nothing, a different one raises a notice",
          "[host][hash]") {
    Table table;
    table.host.recordHash(10, 111);
    table.host.recordHash(20, 222);

    table.host.receive(kRed, stateHash(10, 111));
    table.host.receive(kBlue, stateHash(20, 999));
    const auto desyncs = table.host.takeDesyncs();
    REQUIRE(desyncs.size() == 1);
    CHECK(desyncs[0].ticks == 20);
    CHECK(desyncs[0].hostHash == 222);
    CHECK(desyncs[0].peer == kBlue);
    CHECK(desyncs[0].peerHash == 999);
    CHECK(table.host.takeDesyncs().empty());
}

TEST_CASE("a guest hash that arrives before the host's own is compared when the host records it",
          "[host][hash]") {
    Table table;
    table.host.recordHash(10, 111);
    table.host.receive(kRed, stateHash(20, 5));
    table.host.receive(kBlue, stateHash(20, 222));
    table.host.receive(kRed, stateHash(30, 333));
    CHECK(table.host.takeDesyncs().empty());

    table.host.recordHash(20, 222);
    const auto desyncs = table.host.takeDesyncs();
    REQUIRE(desyncs.size() == 1);
    CHECK(desyncs[0].peer == kRed);
    CHECK(desyncs[0].peerHash == 5);

    table.host.recordHash(30, 333);
    CHECK(table.host.takeDesyncs().empty());
}

TEST_CASE("a guest hash older than the ring is ignored", "[host][hash]") {
    Table table;
    for (std::uint64_t i = 1; i <= Host::kHashRing + 1; ++i) {
        table.host.recordHash(i * 10, i);
    }
    // Tick 10 fell out of the ring; tick 20 is its oldest entry.
    table.host.receive(kRed, stateHash(10, 12345));
    CHECK(table.host.takeDesyncs().empty());
    CHECK(table.host.dropped() == 1);
    table.host.receive(kRed, stateHash(20, 12345));
    CHECK(table.host.takeDesyncs().size() == 1);
}

TEST_CASE("only a paced peer's hash counts", "[host][hash]") {
    Table table;
    table.host.recordHash(10, 1);
    table.host.receive(kOwner, stateHash(10, 2));
    table.host.receive(77, stateHash(10, 2));
    CHECK(table.host.takeDesyncs().empty());
    CHECK(table.host.dropped() == 2);
}

TEST_CASE("a peer that keeps sending wrong hashes is reported once", "[host][hash]") {
    Table table;
    for (std::uint64_t i = 1; i <= 5; ++i) {
        table.host.recordHash(i * 10, i);
        table.host.receive(kRed, stateHash(i * 10, 1000 + i));
    }
    const auto desyncs = table.host.takeDesyncs();
    REQUIRE(desyncs.size() == 1);
    CHECK(desyncs[0].ticks == 10);
}
