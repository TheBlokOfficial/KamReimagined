#include <kr/net/loopback.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <vector>

namespace {

    std::vector<std::byte> bytes(unsigned char value) {
        return {std::byte{value}};
    }

}

TEST_CASE("loopback delivers in order both ways and loses nothing", "[net]") {
    auto pair = kr::net::makeLoopbackPair(10, 20);
    REQUIRE(pair.first->send(20, bytes(1)));
    REQUIRE(pair.first->send(20, bytes(2)));
    REQUIRE(pair.second->send(10, bytes(9)));
    REQUIRE(pair.first->send(20, bytes(3)));

    const auto atSecond = pair.second->poll();
    REQUIRE(atSecond.size() == 3);
    for (std::size_t i = 0; i < atSecond.size(); ++i) {
        CHECK(atSecond[i].from == 10);
        CHECK(atSecond[i].bytes == bytes(static_cast<unsigned char>(i + 1)));
    }
    const auto atFirst = pair.first->poll();
    REQUIRE(atFirst.size() == 1);
    CHECK(atFirst.front().from == 20);
    CHECK(atFirst.front().bytes == bytes(9));

    CHECK(pair.first->poll().empty());
    CHECK(pair.second->poll().empty());
}

TEST_CASE("loopback refuses a peer it does not reach", "[net]") {
    auto pair = kr::net::makeLoopbackPair(10, 20);
    CHECK_FALSE(pair.first->send(10, bytes(1)));
    CHECK_FALSE(pair.first->send(99, bytes(1)));
    CHECK(pair.second->poll().empty());
}
