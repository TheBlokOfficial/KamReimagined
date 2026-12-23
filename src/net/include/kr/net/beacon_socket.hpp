#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>

namespace kr::net {
    inline constexpr std::uint16_t kBeaconPort = 56790;

    // Numeric address (plain IPv4 for mapped addresses) and UDP port in host order.
    struct BeaconEndpoint {
        std::string address;
        std::uint16_t port{};

        bool operator==(const BeaconEndpoint&) const = default;
        [[nodiscard]] bool unicast() const noexcept;
    };

    // Non-blocking UDP socket for discovery and details. No ENet peer is allocated.
    class BeaconSocket {
    public:
        virtual ~BeaconSocket() = default;

        // Sends to the IPv4 limited broadcast address and to the broadcast address of every local IPv4
        // subnet, so a listener may hear one call more than once and under several source addresses. True if
        // sent in full to at least one of them and broadcast permission cleared.
        virtual bool broadcast(std::span<const std::byte> bytes) = 0;

        // Only numeric unicast destinations with a nonzero port. False on failure.
        virtual bool send(std::span<const std::byte> bytes, const BeaconEndpoint& destination) = 0;

        // Returns byte count and source endpoint, 0 if idle, -2 for a discarded datagram
        // or -1 on failure. Use a buffer one byte larger than the largest allowed packet.
        virtual int receive(std::span<std::byte> buffer, BeaconEndpoint& sender) = 0;
    };

    // Open an ephemeral sender (announcer or details client) or a shared listener on kBeaconPort.
    // Both require an active EnetLibrary
    // outliving the returned endpoint and return nullptr if any setup step fails.
    [[nodiscard]] std::unique_ptr<BeaconSocket> openBeaconSender();
    [[nodiscard]] std::unique_ptr<BeaconSocket> openBeaconReceiver();
}
