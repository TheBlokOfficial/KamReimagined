#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace kr::net {
    inline constexpr std::size_t kMaxBeaconNameBytes = 64;
    inline constexpr std::size_t kMaxBeaconBytes = 17 + kMaxBeaconNameBytes;

    // True for valid UTF-8 excluding C0, DEL and C1 controls. Empty labels are allowed.
    [[nodiscard]] bool validLanText(std::string_view text) noexcept;

    // Advertised phase, with stable wire values.
    enum class BeaconState : std::uint8_t { Lobby, Loading, Game };

    // Transient public metadata only. The port is nonzero, players <= maxPlayers (1..kMaxLobbySlots)
    // and name is UTF-8 without control characters, at most kMaxBeaconNameBytes bytes.
    struct BeaconSnapshot {
        BeaconState state{};
        std::uint8_t players{};
        std::uint8_t maxPlayers{};
        bool locked{};
        std::string name;
        std::uint16_t gamePort{};

        bool operator==(const BeaconSnapshot&) const = default;
    };

    // The sender address comes from UDP. An instance id distinguishes servers at the same address.
    struct BeaconPacket {
        std::uint8_t protocolVersion{};
        std::uint32_t instanceId{};
        BeaconSnapshot snapshot;
    };

    // Encodes a LAN datagram with the local protocol version. Invalid snapshots yield an empty buffer.
    [[nodiscard]] std::vector<std::byte> encodeBeacon(std::uint32_t instanceId,
                                                      const BeaconSnapshot& snapshot);

    // Rejects malformed or unknown layouts. The listener decides compatibility with a foreign game protocol.
    [[nodiscard]] std::optional<BeaconPacket> decodeBeacon(std::span<const std::byte> bytes);
}
