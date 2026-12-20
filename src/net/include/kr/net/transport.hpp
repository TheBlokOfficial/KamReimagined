#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace kr::net {

    // Names a remote endpoint to a Transport. The meaning of the value belongs to the transport's owner (the
    // host maps it to a player slot).
    using PeerId = std::uint32_t;

    // Which ordered stream a message travels on. Order holds within a lane, not across lanes, so a large
    // transfer on Bulk never delays turns on Control.
    enum class Lane : std::uint8_t {
        Control,
        Bulk,
    };

    enum class ReceivedKind : std::uint8_t {
        Data,
        Connected,
        Disconnected,
    };

    // Why a peer left. The values travel in the disconnect data, so they are only ever appended.
    enum class DisconnectReason : std::uint8_t {
        Closed = 0,
        TimedOut = 1,
        WrongVersion = 2,
        GameInProgress = 3,
        Kicked = 4,
        Banned = 5,
    };

    // The u32 sent with a disconnect: the reason in the low byte, the sender's protocol version above it.
    [[nodiscard]] constexpr std::uint32_t packDisconnectData(DisconnectReason reason, std::uint8_t version) {
        return static_cast<std::uint32_t>(reason) | (static_cast<std::uint32_t>(version) << 8);
    }

    // One entry of Transport::poll(). `bytes` is set for Data only; `reason` and `remoteVersion` for
    // Disconnected only (remoteVersion is 0 when the far side sent none).
    struct Received {
        PeerId from = 0;
        std::vector<std::byte> bytes;
        ReceivedKind kind = ReceivedKind::Data;
        DisconnectReason reason = DisconnectReason::Closed;
        std::uint8_t remoteVersion = 0;
    };

    // Moves encoded messages between peers. Bytes, not objects, so the message codec runs the same way in
    // solo play over loopback as it will over a network. Delivery is reliable and in order per peer pair and
    // lane. Not thread-safe; one thread drives an endpoint.
    class Transport {
    public:
        virtual ~Transport() = default;

        // Queues `bytes` for `to`. Returns false, sending nothing, when `to` is not reachable from here.
        virtual bool send(PeerId to, std::vector<std::byte> bytes, Lane lane = Lane::Control) = 0;

        // Takes every entry that arrived since the last call, in arrival order: messages and, on a network
        // transport, peer events.
        [[nodiscard]] virtual std::vector<Received> poll() = 0;

        // Closes the link to `to` after everything already queued for it was delivered; `data` is given to
        // the far side (see packDisconnectData). Does nothing for an unknown peer.
        virtual void disconnect(PeerId to, std::uint32_t data) = 0;

        // Changes the connected peer's timeout bounds in milliseconds. Zero uses the protocol library's
        // defaults. An unknown peer or a link without timeouts ignores the call.
        virtual void setPeerTimeout(PeerId to, std::uint32_t minimumMs, std::uint32_t maximumMs) = 0;

        // Mean round-trip time to `to` in milliseconds; 0 for an unknown peer or a link without latency.
        [[nodiscard]] virtual std::uint32_t roundTripMs(PeerId to) const = 0;
    };

}
