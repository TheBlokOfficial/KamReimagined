#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <kr/net/beacon_socket.hpp>

#include <enet.h>

namespace kr::net {
    namespace {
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
                if (!listener) {
                    return enet_socket_set_option(m_socket, ENET_SOCKOPT_BROADCAST, 1) == 0;
                }
                ENetAddress local{};
                local.host = ENET_HOST_ANY;
                local.port = kBeaconPort;
                return enet_socket_set_option(m_socket, ENET_SOCKOPT_REUSEADDR, 1) == 0 &&
                       enet_socket_bind(m_socket, &local) == 0;
            }

            bool broadcast(std::span<const std::byte> bytes) override {
                ENetAddress address{};
                address.host = enet_v4_noaddr;
                address.port = kBeaconPort;
                ENetBuffer buffer{};
                buffer.data = const_cast<std::byte*>(bytes.data());
                buffer.dataLength = bytes.size();
                const int sent = enet_socket_send(m_socket, &address, &buffer, 1);
                return sent > 0 && static_cast<std::size_t>(sent) == bytes.size();
            }

            int receive(std::span<std::byte> bytes, std::string& sender) override {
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
                    sender = text;
                    // Some ENet builds preserve the IPv4-mapped prefix even for IPv4 broadcasts.
                    if (sender.starts_with("::ffff:") || sender.starts_with("::FFFF:")) {
                        sender.erase(0, 7);
                    }
                }
                return n;
            }

        private:
            ENetSocket m_socket = enet_socket_create(ENET_SOCKET_TYPE_DATAGRAM);
        };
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
