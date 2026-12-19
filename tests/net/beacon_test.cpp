#include <kr/net/beacon_codec.hpp>
#include <kr/net/beacon_socket.hpp>
#include <kr/net/enet_library.hpp>
#include <kr/net/message.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <iostream>
#include <thread>

namespace {
    using namespace kr::net;
    using namespace std::chrono_literals;

    const BeaconSnapshot kSample{BeaconState::Loading, 3, 8, true, "Łódź 🌲", 0x1234};

    TEST_CASE("Beacon carries one complete snapshot in little endian") {
        auto sample = kSample;
        sample.name.resize(kMaxBeaconNameBytes, 'x');
        const auto bytes = encodeBeacon(0xaabbccdd, sample);
        REQUIRE(bytes.size() == 81);
        CHECK(bytes[5] == std::byte{kProtocolVersion});
        CHECK(bytes[6] == std::byte{0xdd});
        CHECK(bytes[9] == std::byte{0xaa});
        CHECK(bytes[10] == std::byte{0x34});
        CHECK(bytes[11] == std::byte{0x12});
        const auto packet = decodeBeacon(bytes);
        REQUIRE(packet);
        CHECK(packet->snapshot == sample);
        CHECK(packet->protocolVersion == kProtocolVersion);
        CHECK(packet->instanceId == 0xaabbccdd);
        sample.name += 'x';
        CHECK(encodeBeacon(1, sample).empty());
    }

    TEST_CASE("Beacon rejects malformed headers and non-exact lengths") {
        auto bytes = encodeBeacon(1, kSample);
        REQUIRE(bytes.size() > 17);
        for (std::size_t n = 0; n < bytes.size(); ++n) {
            CAPTURE(n);
            CHECK_FALSE(decodeBeacon(std::span(bytes).first(n)));
        }
        const auto rejects = [&](std::size_t offset, std::uint8_t value) {
            auto bad = bytes;
            bad[offset] = std::byte{value};
            CAPTURE(offset, value);
            CHECK_FALSE(decodeBeacon(bad));
        };
        rejects(0, 0);
        rejects(4, 255);
        rejects(12, 3);
        rejects(13, 9);
        rejects(14, 0);
        rejects(14, kMaxLobbySlots + 1);
        rejects(15, 2);
        rejects(16, 63);
        rejects(16, 65);
        auto portless = bytes;
        portless[10] = portless[11] = std::byte{};
        CHECK_FALSE(decodeBeacon(portless));
        bytes.push_back(std::byte{'x'});
        CHECK_FALSE(decodeBeacon(bytes));
        bytes.resize(82, std::byte{'x'});
        bytes[16] = std::byte{65};
        CHECK_FALSE(decodeBeacon(bytes));
    }

    TEST_CASE("Beacon rejects control characters and malformed UTF-8") {
        for (const std::string name :
             {"\n", "\x7f", "\xc2\x9f", "\x80", "\xc0\x80", "\xe0\x80\x80", "\xed\xa0\x80",
              "\xf0\x80\x80\x80", "\xf4\x90\x80\x80", "\xf5\x80\x80\x80", "\xc3", "\xe1\x80", "\xc3x"}) {
            auto sample = kSample;
            sample.name.assign(name.size(), 'x');
            auto bytes = encodeBeacon(1, sample);
            REQUIRE(bytes.size() == 17 + name.size());
            std::ranges::copy(std::as_bytes(std::span(name)), bytes.begin() + 17);
            CHECK_FALSE(decodeBeacon(bytes));
            sample.name = name;
            CHECK(encodeBeacon(1, sample).empty());
        }
    }

    void expectBroadcast(BeaconSocket& listener, std::span<const std::byte> expected,
                         std::chrono::milliseconds timeout) {
        const auto deadline = std::chrono::steady_clock::now() + timeout;
        std::array<std::byte, kMaxBeaconBytes + 1> buffer{};
        BeaconEndpoint source;
        while (std::chrono::steady_clock::now() < deadline) {
            const auto count = listener.receive(buffer, source);
            REQUIRE(count != -1);
            if (count > 0 &&
                std::ranges::equal(expected, std::span(buffer).first(static_cast<std::size_t>(count)))) {
                const auto& address = source.address;
                REQUIRE(source.port != 0);
                std::cout << "Beacon received from " << address << std::endl;
                REQUIRE(std::ranges::count(address, '.') == 3);
                REQUIRE(address.find(':') == std::string::npos);
                return;
            }
            std::this_thread::sleep_for(5ms);
        }
        FAIL("No matching IPv4 broadcast on UDP 56790");
    }

    TEST_CASE("Beacon UDP broadcast reaches a dual-stack listener on this machine") {
        EnetLibrary library;
        REQUIRE(library.ok());
        auto listener = openBeaconReceiver();
        REQUIRE(listener);
        auto sender = openBeaconSender();
        REQUIRE(sender);
        const auto bytes = encodeBeacon(0x10ca1, kSample);
        REQUIRE(sender->broadcast(bytes));
        expectBroadcast(*listener, bytes, 1s);
    }

    constexpr std::array kProbe{std::byte{'K'},  std::byte{'R'},  std::byte{'L'},
                                std::byte{'A'},  std::byte{'N'},  std::byte{0xd5},
                                std::byte{0x84}, std::byte{0x72}, std::byte{0x67}};

    TEST_CASE("Beacon manual LAN receiver", "[.][beacon-listen][slow]") {
        EnetLibrary library;
        REQUIRE(library.ok());
        auto listener = openBeaconReceiver();
        REQUIRE(listener);
        std::cout << "Listening on UDP 56790 for 30 s. Start [beacon-send] on the other PC." << std::endl;
        expectBroadcast(*listener, kProbe, 30s);
    }

    TEST_CASE("Beacon manual LAN sender", "[.][beacon-send][slow]") {
        EnetLibrary library;
        REQUIRE(library.ok());
        auto sender = openBeaconSender();
        REQUIRE(sender);
        for (int i = 0; i < 5; ++i) {
            REQUIRE(sender->broadcast(kProbe));
            std::this_thread::sleep_for(500ms);
        }
    }
}
