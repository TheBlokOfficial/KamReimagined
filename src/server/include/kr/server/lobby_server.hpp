#pragma once

#include <kr/content/map_catalog.hpp>
#include <kr/core/logger.hpp>
#include <kr/host/lobby_room.hpp>
#include <kr/host/peer_router.hpp>
#include <kr/net/enet_library.hpp>
#include <kr/net/enet_transport.hpp>
#include <kr/server/serve_options.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// The dedicated server's lobby (docs/design/multiplayer.md, Dedicated server): one room per process, every
// player remote, joined by address over ENet.
namespace kr::server {

    struct LobbyServerSetup {
        std::uint16_t port = 0;    // 0 lets the OS choose (see LobbyServer::port())
        bool loopbackOnly = false; // listen on the IPv6 loopback only, for tests
        host::JoinPolicy policy;   // what every joiner, the room's owner included, is checked against
        std::vector<content::MapEntry> maps; // the maps the owner may pick; their names are the map keys
        std::uint64_t entropy = 0;           // seeds the room's Random locations and match seed
    };

    // Holds one LobbyRoom behind a PeerRouter with no local player, fed by an ENet listener. The room starts
    // without an owner: the first human to join owns it, the owner may promote another human, and when the
    // owner leaves the room passes to the human who joined earliest of those left (none left: ownerless
    // until the next join). A Start is aborted at once (StartFailed Other), because this server does not run
    // matches yet; the room reopens. Every lobby event is logged as one "event=<name> key=value ..." line:
    // connect, disconnect, join, leave, map, ready, chat, owner (from= and to= peer ids, 0 for none), start
    // and start_aborted. Not simulation state.
    class LobbyServer {
    public:
        // The id of the first peer to connect; later peers count up from it, ids are never reused.
        static constexpr net::PeerId kFirstPeer = 1;

        // Opens the listener; null when the port cannot be opened. `library` and `log` must outlive the
        // server.
        [[nodiscard]] static std::unique_ptr<LobbyServer> listen(const net::EnetLibrary& library,
                                                                 LobbyServerSetup setup, core::Logger& log);

        LobbyServer(const LobbyServer&) = delete;
        LobbyServer& operator=(const LobbyServer&) = delete;

        // The bound UDP port.
        [[nodiscard]] std::uint16_t port() const;

        // Services the socket once and routes, logs and answers everything that arrived. `nowMs` is a
        // never-decreasing clock reading in milliseconds (it times the pending-peer limit).
        void step(std::uint64_t nowMs);

        [[nodiscard]] const net::LobbyState& state() const noexcept { return m_room.state(); }

    private:
        // Passes every call to the listener and keeps a copy of what poll() returned, for the log.
        class Tap final : public net::Transport {
        public:
            explicit Tap(net::Transport& inner) : m_inner(inner) {}
            bool send(net::PeerId to, std::vector<std::byte> bytes, net::Lane lane) override;
            [[nodiscard]] std::vector<net::Received> poll() override;
            void disconnect(net::PeerId to, std::uint32_t data) override { m_inner.disconnect(to, data); }
            [[nodiscard]] std::uint32_t roundTripMs(net::PeerId to) const override {
                return m_inner.roundTripMs(to);
            }
            [[nodiscard]] std::vector<net::Received> take();

        private:
            net::Transport& m_inner;
            std::vector<net::Received> m_seen;
        };

        LobbyServer(std::unique_ptr<net::EnetTransport> listener, LobbyServerSetup setup, core::Logger& log);

        [[nodiscard]] std::optional<host::LobbyMap> lookup(std::string_view key);
        void logEntry(const net::Received& received);
        void logChanges(const net::LobbyState& before);

        core::Logger& m_log;
        std::vector<content::MapEntry> m_maps;
        std::map<std::string, std::uint32_t, std::less<>> m_mapHashes; // content hashes computed so far
        std::unique_ptr<net::EnetTransport> m_listener;
        Tap m_tap;
        host::LobbyRoom m_room;
        host::PeerRouter m_router; // after the room: it must be destroyed first
    };

    // Runs `serve`: reads the rules fingerprint of options.dataDir and the maps of options.mapsDir, listens
    // on options.port and steps a LobbyServer every few milliseconds, with no end yet. Returns false, after
    // an error line, when the data, the network or the port is unavailable.
    [[nodiscard]] bool runServe(const ServeOptions& options, core::Logger& log);

}
