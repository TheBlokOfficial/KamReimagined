#pragma once

#include <kr/net/enet_library.hpp>
#include <kr/net/message.hpp>
#include <kr/net/transport.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace kr::net {

    // Largest packet, and so largest message, either side sends or accepts: a snapshot at its cap plus room
    // for the message envelope (version, kind, ids, hands, hashes, length prefixes).
    inline constexpr std::size_t kMaxPacketBytes = kMaxSnapshotBytes + 4096;

    // The least time a connected peer may stay silent before the transport reports it TimedOut. A peer that
    // stalls but lives is the match host's to drop, by hand, 15 s after the waiting overlay shows (Remake's
    // NET_DROP_PLAYER_MIN_WAIT), and the overlay itself needs about a second of missed ticks; ENet's own 5 s
    // would defeat such a peer long before that choice. The timeout is deliberately longer than Remake's 20 s
    // so the host keeps a usable window (about 14 s) to drop the peer before the transport does.
    inline constexpr std::uint32_t kPeerTimeoutMinimumMs = 30000;

    struct EnetOptions {
        // Protocol version offered at connect and demanded of every joiner; another one is refused.
        std::uint8_t protocolVersion = kProtocolVersion;
        // ENet peer timeout in milliseconds, set on a peer once it is connected; 0 keeps ENet's own default
        // (limit 32 retries, minimum 5 s, maximum 30 s). A connect still in progress always keeps ENet's
        // defaults, so a connect to a dead address fails within about 5 s.
        std::uint32_t timeoutLimit = 0;
        std::uint32_t timeoutMinimumMs = kPeerTimeoutMinimumMs;
        std::uint32_t timeoutMaximumMs = 30000;
    };

    // A Transport over ENet with two reliable channels (one per Lane), one message per packet. It reports
    // peers as entries of poll(): Connected, Disconnected and messages. Nothing moves except inside poll()
    // and send(), which service the socket on the calling thread. A joiner whose protocol version differs is
    // refused at connect: the host never reports it, and the joiner gets Disconnected with reason
    // WrongVersion and the host's version in `remoteVersion`.
    // Peers get ids first, first + 1, ... in the order they connect; ids are never reused. Not thread-safe.
    class EnetTransport final : public Transport {
    public:
        // Listens on `port` (0 lets the OS choose, see port()), on all interfaces or only on the IPv6
        // loopback. Returns null when the socket cannot be opened.
        [[nodiscard]] static std::unique_ptr<EnetTransport> listen(const EnetLibrary& library, PeerId firstId,
                                                                   std::uint16_t port, std::size_t maxPeers,
                                                                   bool loopbackOnly = false,
                                                                   EnetOptions options = {});

        // Starts connecting to `host` (a name or an IPv4/IPv6 literal) and `port`; the host becomes peer
        // `firstId`. Connected or Disconnected arrives later through poll(). Null when the address does not
        // resolve.
        [[nodiscard]] static std::unique_ptr<EnetTransport> connect(const EnetLibrary& library,
                                                                    PeerId firstId, std::string_view host,
                                                                    std::uint16_t port,
                                                                    EnetOptions options = {});

        ~EnetTransport() override;
        EnetTransport(const EnetTransport&) = delete;
        EnetTransport& operator=(const EnetTransport&) = delete;

        // The bound port of a listening transport, 0 for a joiner.
        [[nodiscard]] std::uint16_t port() const;

        // False for an unknown or not yet connected peer, and for a message over kMaxPacketBytes.
        bool send(PeerId to, std::vector<std::byte> bytes, Lane lane = Lane::Control) override;
        [[nodiscard]] std::vector<Received> poll() override;
        // Uses ENet's delayed disconnect, so messages queued before it still arrive.
        void disconnect(PeerId to, std::uint32_t data) override;
        // ENet's measured mean; it starts at 500 until the first acknowledgement.
        [[nodiscard]] std::uint32_t roundTripMs(PeerId to) const override;

    private:
        struct Impl;
        explicit EnetTransport(std::unique_ptr<Impl> impl);

        std::unique_ptr<Impl> m_impl;
    };

}
