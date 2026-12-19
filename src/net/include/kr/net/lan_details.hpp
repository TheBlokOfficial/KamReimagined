#pragma once

#include <kr/net/message.hpp>
#include <kr/net/transport.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace kr::net {
    inline constexpr std::size_t kLanRequestBytes = 1200;
    inline constexpr std::size_t kMaxLanReplyBytes = 1142;
    inline constexpr std::size_t kMaxLanPlayerNameBytes = 64;

    // Public human slot in lobby order. Name is up to 64 UTF-8 bytes, team 0..6, color 0..26.
    // The local language table determines whether the received flag is known.
    struct LanPlayer {
        std::string name;
        std::uint8_t team{};
        std::uint8_t color{};
        bool host{};
        std::uint32_t flag{};

        bool operator==(const LanPlayer&) const = default;
    };

    // Transient public data only. Map label up to 255 UTF-8 bytes, speed step 0..15,
    // at most 12 humans including at most one host. The default value carries only ping.
    struct LanDetails {
        std::string mapName;
        std::uint8_t speedStep{};
        std::vector<LanPlayer> players;

        bool operator==(const LanDetails&) const = default;
    };

    // Cap a public label at a UTF-8 boundary. Invalid UTF-8 or any control makes the label empty.
    [[nodiscard]] std::string lanLabel(std::string_view text, std::size_t maxBytes);

    // The public projection of the live lobby for a details reply: map key, speed step and the human slots
    // in slot order, each text capped by lanLabel. A locked room yields the empty value (ping only). A human
    // whose peer equals `excludedPeer` (the hosted developer stand-in) is left out; at most 12 humans are
    // kept. The host bit is set for the slot of `state.owner`.
    [[nodiscard]] LanDetails lanDetailsFromLobby(const LobbyState& state,
                                                 std::optional<PeerId> excludedPeer = std::nullopt);

    // Transient correlation fields. gamePort is the nonzero advertised Join port.
    struct LanRequest {
        std::uint32_t instanceId{};
        std::uint16_t gamePort{};
        std::uint64_t nonce{};

        bool operator==(const LanRequest&) const = default;
    };

    struct LanReply {
        LanRequest request;
        LanDetails details;
    };

    // Return empty on invalid fields. Requests are padded to exactly kLanRequestBytes.
    [[nodiscard]] std::vector<std::byte> encodeLanRequest(const LanRequest& request);
    [[nodiscard]] std::vector<std::byte> encodeLanReply(const LanRequest& request, const LanDetails& details);

    // Return nullopt on malformed, oversized or incompatible packets. Text is plain data,
    // and must still be escaped for display by widgets that interpret markup.
    [[nodiscard]] std::optional<LanRequest> decodeLanRequest(std::span<const std::byte> bytes);
    [[nodiscard]] std::optional<LanReply> decodeLanReply(std::span<const std::byte> bytes);
}
