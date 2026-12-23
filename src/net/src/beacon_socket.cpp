#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <kr/net/beacon_socket.hpp>

#include <enet.h>
#include <iphlpapi.h>

#include <cstring>
#include <vector>

namespace kr::net {
    namespace {
        // The directed broadcast address of every IPv4 subnet this machine is on, as mapped addresses.
        // Empty when the system cannot list them.
        std::vector<in6_addr> subnetBroadcasts() {
            ULONG size = 0;
            std::vector<std::byte> storage;
            DWORD result = GetIpAddrTable(nullptr, &size, FALSE);
            // Retried, because an adapter may appear between the size query and the read.
            for (int attempt = 0; attempt < 3 && result == ERROR_INSUFFICIENT_BUFFER; ++attempt) {
                storage.resize(size);
                result = GetIpAddrTable(reinterpret_cast<MIB_IPADDRTABLE*>(storage.data()), &size, FALSE);
            }
            std::vector<in6_addr> broadcasts;
            if (result != NO_ERROR || storage.empty()) {
                return broadcasts;
            }
            const auto* table = reinterpret_cast<const MIB_IPADDRTABLE*>(storage.data());
            for (DWORD i = 0; i < table->dwNumEntries; ++i) {
                const MIB_IPADDRROW& row = table->table[i];
                // A mask of all ones names no other machine; loopback never leaves this one.
                if (row.dwAddr == 0 || row.dwMask == 0 || row.dwMask == 0xFFFFFFFFU ||
                    (row.dwAddr & 0xFFU) == 127) {
                    continue;
                }
                // Both are in network byte order, so the bytes are copied as they lie.
                const DWORD directed = row.dwAddr | ~row.dwMask;
                in6_addr mapped = enet_v4_noaddr;
                std::memcpy(&mapped.s6_addr[12], &directed, sizeof(directed));
                broadcasts.push_back(mapped);
            }
            return broadcasts;
        }

        bool unicastAddress(const BeaconEndpoint& endpoint, ENetAddress& address) noexcept {
            if (endpoint.port == 0 || endpoint.address.find('\0') != std::string::npos) {
                return false;
            }
            address.port = endpoint.port;
            // ENet's legacy numeric parser can put IPv4 in the first four bytes of an IPv6
            // address. Build the mapped form explicitly without invoking the DNS resolver.
            auto& host = address.host;
            if (inet_pton(AF_INET6, endpoint.address.c_str(), &host) != 1) {
                host = enet_v4_noaddr;
                if (inet_pton(AF_INET, endpoint.address.c_str(), &host.s6_addr[12]) != 1) {
                    return false;
                }
            }
            if (IN6_IS_ADDR_V4MAPPED(&host)) {
                return host.s6_addr[12] != 0 && host.s6_addr[12] < 224;
            }
            return !IN6_IS_ADDR_MULTICAST(&host) && !IN6_IS_ADDR_UNSPECIFIED(&host);
        }

        class UdpBeaconSocket final : public BeaconSocket {
        public:
            ~UdpBeaconSocket() override {
                if (m_socket != ENET_SOCKET_NULL) {
                    enet_socket_destroy(m_socket);
                }
            }

            bool open(bool listener) {
                // ENet clears V6ONLY when creating a host, but a bare IPv6 socket on Windows
                // needs this explicitly to accept or send mapped IPv4 broadcasts.
                if (m_socket == ENET_SOCKET_NULL ||
                    enet_socket_set_option(m_socket, ENET_SOCKOPT_IPV6_V6ONLY, 0) != 0 ||
                    enet_socket_set_option(m_socket, ENET_SOCKOPT_NONBLOCK, 1) != 0) {
                    return false;
                }
                ENetAddress local{};
                local.host = ENET_HOST_ANY;
                if (!listener) {
                    // Windows rejects a receive on a socket that has never been bound or sent from.
                    local.port = 0;
                    return enet_socket_bind(m_socket, &local) == 0;
                }
                local.port = kBeaconPort;
                return enet_socket_set_option(m_socket, ENET_SOCKOPT_REUSEADDR, 1) == 0 &&
                       enet_socket_bind(m_socket, &local) == 0;
            }

            bool broadcast(std::span<const std::byte> bytes) override {
                if (enet_socket_set_option(m_socket, ENET_SOCKOPT_BROADCAST, 1) != 0) {
                    return false;
                }
                ENetAddress address{};
                address.host = enet_v4_noaddr;
                address.port = kBeaconPort;
                bool sent = transmit(bytes, address);
                // Windows sends the limited broadcast through one adapter only, often a VPN's, so each
                // subnet gets its own as well or players on the others never see the game listed.
                for (const in6_addr& subnet : subnetBroadcasts()) {
                    address.host = subnet;
                    sent = transmit(bytes, address) || sent;
                }
                // Only the kernel knows which directed broadcasts belong to local subnets.
                m_unicastAllowed = enet_socket_set_option(m_socket, ENET_SOCKOPT_BROADCAST, 0) == 0;
                return sent && m_unicastAllowed;
            }

            bool send(std::span<const std::byte> bytes, const BeaconEndpoint& destination) override {
                ENetAddress address{};
                return m_unicastAllowed && unicastAddress(destination, address) && transmit(bytes, address);
            }

            int receive(std::span<std::byte> bytes, BeaconEndpoint& sender) override {
                ENetAddress address{};
                ENetBuffer buffer{};
                buffer.data = bytes.data();
                buffer.dataLength = bytes.size();
                const int n = enet_socket_receive(m_socket, &address, &buffer, 1);
                if (n > 0) {
                    char text[64]{};
                    if (enet_address_get_host_ip(&address, text, sizeof(text)) != 0) {
                        return -2;
                    }
                    sender = {text, address.port};
                    // Some ENet builds preserve the IPv4-mapped prefix even for IPv4 broadcasts.
                    if (sender.address.starts_with("::ffff:") || sender.address.starts_with("::FFFF:")) {
                        sender.address.erase(0, 7);
                    }
                }
                return n;
            }

        private:
            bool transmit(std::span<const std::byte> bytes, const ENetAddress& address) {
                ENetBuffer buffer{};
                buffer.data = const_cast<std::byte*>(bytes.data());
                buffer.dataLength = bytes.size();
                const int sent = enet_socket_send(m_socket, &address, &buffer, 1);
                return sent > 0 && static_cast<std::size_t>(sent) == bytes.size();
            }

            ENetSocket m_socket = enet_socket_create(ENET_SOCKET_TYPE_DATAGRAM);
            bool m_unicastAllowed = true;
        };
    }

    bool BeaconEndpoint::unicast() const noexcept {
        ENetAddress parsed{};
        return unicastAddress(*this, parsed);
    }

    std::unique_ptr<BeaconSocket> openBeaconSender() {
        auto socket = std::make_unique<UdpBeaconSocket>();
        if (!socket->open(false)) {
            return nullptr;
        }
        return socket;
    }

    std::unique_ptr<BeaconSocket> openBeaconReceiver() {
        auto socket = std::make_unique<UdpBeaconSocket>();
        if (!socket->open(true)) {
            return nullptr;
        }
        return socket;
    }
}
