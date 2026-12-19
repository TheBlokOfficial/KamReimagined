#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>

namespace kr::net {
    inline constexpr std::uint16_t kBeaconPort = 56790;

    // A non-blocking UDP endpoint used in one direction only.
    class BeaconSocket {
    public:
        virtual ~BeaconSocket() = default;

        // Sender only. True if the full datagram was sent to the IPv4 broadcast address.
        virtual bool broadcast(std::span<const std::byte> bytes) = 0;

        // Receiver only. Returns byte count and numeric sender (plain IPv4 for mapped addresses),
        // 0 if idle, -2 for a discarded datagram or -1 on failure. Use a buffer larger than kMaxBeaconBytes.
        virtual int receive(std::span<std::byte> buffer, std::string& sender) = 0;
    };

    // Open a broadcaster or a shared listener on kBeaconPort. Both require an active EnetLibrary
    // outliving the returned endpoint and return nullptr if any setup step fails.
    [[nodiscard]] std::unique_ptr<BeaconSocket> openBeaconSender();
    [[nodiscard]] std::unique_ptr<BeaconSocket> openBeaconReceiver();
}
