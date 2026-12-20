#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <kr/net/enet_transport.hpp>

#include <enet.h>

#include <algorithm>
#include <cstring>
#include <string>
#include <utility>

namespace kr::net {

    namespace {

        constexpr std::size_t kChannelCount = 2;

        enet_uint8 channelOf(Lane lane) {
            return lane == Lane::Bulk ? 1 : 0;
        }

    }

    struct EnetTransport::Impl {
        struct Entry {
            ENetPeer* peer;
            PeerId id;
        };

        ~Impl() {
            if (host == nullptr) {
                return;
            }
            // Tell the far sides now; destroying the host alone would leave them waiting for the timeout.
            for (const Entry& entry : peers) {
                enet_peer_disconnect_now(entry.peer, 0);
            }
            enet_host_flush(host);
            enet_host_destroy(host);
        }

        Entry* findById(PeerId id) {
            const auto it = std::ranges::find(peers, id, &Entry::id);
            return it == peers.end() ? nullptr : &*it;
        }
        const Entry* findById(PeerId id) const {
            const auto it = std::ranges::find(peers, id, &Entry::id);
            return it == peers.end() ? nullptr : &*it;
        }
        Entry* findByPeer(const ENetPeer* peer) {
            const auto it = std::ranges::find(peers, peer, &Entry::peer);
            return it == peers.end() ? nullptr : &*it;
        }

        PeerId add(ENetPeer* peer) {
            peers.push_back({.peer = peer, .id = nextId});
            return nextId++;
        }

        // Only now: before the connect completes ENet's 5 s default stands, so a dead address fails as
        // fast as without the longer timeout of a connected peer.
        void setConnectedTimeout(ENetPeer* peer) const {
            enet_peer_timeout(peer, options.timeoutLimit, options.timeoutMinimumMs, options.timeoutMaximumMs);
        }

        void handle(const ENetEvent& event, std::vector<Received>& out) {
            Entry* entry = findByPeer(event.peer);
            switch (event.type) {
            case ENET_EVENT_TYPE_CONNECT:
                if (entry != nullptr) {
                    setConnectedTimeout(event.peer);
                    out.push_back({.from = entry->id, .bytes = {}, .kind = ReceivedKind::Connected});
                } else if (event.data != options.protocolVersion) {
                    // Refused here so no layer above ever sees a peer of another version.
                    enet_peer_disconnect(event.peer, packDisconnectData(DisconnectReason::WrongVersion,
                                                                        options.protocolVersion));
                } else {
                    setConnectedTimeout(event.peer);
                    out.push_back({.from = add(event.peer), .bytes = {}, .kind = ReceivedKind::Connected});
                }
                break;
            case ENET_EVENT_TYPE_RECEIVE:
                if (entry != nullptr) {
                    const auto* data = reinterpret_cast<const std::byte*>(event.packet->data);
                    out.push_back({.from = entry->id, .bytes = {data, data + event.packet->dataLength}});
                }
                enet_packet_destroy(event.packet);
                break;
            case ENET_EVENT_TYPE_DISCONNECT:
            case ENET_EVENT_TYPE_DISCONNECT_TIMEOUT:
                if (entry != nullptr) {
                    Received left{.from = entry->id, .bytes = {}, .kind = ReceivedKind::Disconnected};
                    if (event.type == ENET_EVENT_TYPE_DISCONNECT_TIMEOUT) {
                        left.reason = DisconnectReason::TimedOut;
                    } else {
                        const auto reason = static_cast<std::uint8_t>(event.data & 0xFFU);
                        if (reason <= static_cast<std::uint8_t>(DisconnectReason::Banned)) {
                            left.reason = static_cast<DisconnectReason>(reason);
                        }
                        left.remoteVersion = static_cast<std::uint8_t>((event.data >> 8) & 0xFFU);
                    }
                    out.push_back(std::move(left));
                    peers.erase(peers.begin() + (entry - peers.data()));
                }
                break;
            default:
                break;
            }
        }

        ENetHost* host = nullptr;
        EnetOptions options;
        PeerId nextId = 0;
        std::uint16_t boundPort = 0;
        std::vector<Entry> peers;
    };

    EnetTransport::EnetTransport(std::unique_ptr<Impl> impl) : m_impl(std::move(impl)) {
    }

    EnetTransport::~EnetTransport() = default;

    std::unique_ptr<EnetTransport> EnetTransport::listen(const EnetLibrary& library, PeerId firstId,
                                                         std::uint16_t port, std::size_t maxPeers,
                                                         bool loopbackOnly, EnetOptions options) {
        if (!library.ok()) {
            return nullptr;
        }
        ENetAddress address{};
        address.host = loopbackOnly ? enet_v6_localhost : ENET_HOST_ANY;
        address.port = port;
        auto impl = std::make_unique<Impl>();
        impl->host = enet_host_create(&address, maxPeers, kChannelCount, 0, 0);
        if (impl->host == nullptr) {
            return nullptr;
        }
        impl->host->maximumPacketSize = kMaxPacketBytes;
        if (enet_socket_get_address(impl->host->socket, &address) == 0) {
            impl->boundPort = address.port;
        }
        impl->options = options;
        impl->nextId = firstId;
        return std::unique_ptr<EnetTransport>(new EnetTransport(std::move(impl)));
    }

    std::unique_ptr<EnetTransport> EnetTransport::connect(const EnetLibrary& library, PeerId firstId,
                                                          std::string_view host, std::uint16_t port,
                                                          EnetOptions options) {
        if (!library.ok()) {
            return nullptr;
        }
        const std::string name(host);
        ENetAddress address{};
        // The dual-stack socket takes only IPv6 addresses, so an IPv4 target must be the mapped form
        // ::ffff:a.b.c.d. enet_address_set_host_ip would store the raw octets in the first four bytes of the
        // address (a target nobody owns) and report success; enet_address_set_host maps IPv4 literals and
        // names correctly and also parses IPv6 literals.
        if (enet_address_set_host(&address, name.c_str()) != 0) {
            return nullptr;
        }
        address.port = port;
        auto impl = std::make_unique<Impl>();
        impl->host = enet_host_create(nullptr, 1, kChannelCount, 0, 0);
        if (impl->host == nullptr) {
            return nullptr;
        }
        impl->host->maximumPacketSize = kMaxPacketBytes;
        impl->options = options;
        impl->nextId = firstId;
        ENetPeer* peer = enet_host_connect(impl->host, &address, kChannelCount, options.protocolVersion);
        if (peer == nullptr) {
            return nullptr;
        }
        impl->add(peer);
        return std::unique_ptr<EnetTransport>(new EnetTransport(std::move(impl)));
    }

    std::uint16_t EnetTransport::port() const {
        return m_impl->boundPort;
    }

    bool EnetTransport::send(PeerId to, std::vector<std::byte> bytes, Lane lane) {
        const Impl::Entry* entry = m_impl->findById(to);
        if (entry == nullptr || entry->peer->state != ENET_PEER_STATE_CONNECTED ||
            bytes.size() > kMaxPacketBytes) {
            return false;
        }
        ENetPacket* packet = enet_packet_create(bytes.data(), bytes.size(), ENET_PACKET_FLAG_RELIABLE);
        if (packet == nullptr) {
            return false;
        }
        if (enet_peer_send(entry->peer, channelOf(lane), packet) != 0) {
            enet_packet_destroy(packet);
            return false;
        }
        enet_host_flush(m_impl->host);
        return true;
    }

    std::vector<Received> EnetTransport::poll() {
        std::vector<Received> received;
        ENetEvent event{};
        while (enet_host_service(m_impl->host, &event, 0) > 0) {
            m_impl->handle(event, received);
        }
        enet_host_flush(m_impl->host);
        return received;
    }

    void EnetTransport::disconnect(PeerId to, std::uint32_t data) {
        if (const Impl::Entry* entry = m_impl->findById(to)) {
            enet_peer_disconnect_later(entry->peer, data);
            enet_host_flush(m_impl->host);
        }
    }

    void EnetTransport::setPeerTimeout(PeerId to, std::uint32_t minimumMs, std::uint32_t maximumMs) {
        const Impl::Entry* entry = m_impl->findById(to);
        if (entry != nullptr && entry->peer->state == ENET_PEER_STATE_CONNECTED) {
            enet_peer_timeout(entry->peer, m_impl->options.timeoutLimit, minimumMs, maximumMs);
        }
    }

    std::uint32_t EnetTransport::roundTripMs(PeerId to) const {
        const Impl::Entry* entry = m_impl->findById(to);
        return entry == nullptr ? 0 : entry->peer->roundTripTime;
    }

}
