#pragma once

#include <kr/content/map_catalog.hpp>
#include <kr/core/logger.hpp>
#include <kr/host/lobby_room.hpp>
#include <kr/host/peer_router.hpp>
#include <kr/net/beacon_codec.hpp>
#include <kr/net/enet_library.hpp>
#include <kr/net/enet_transport.hpp>
#include <kr/server/serve_options.hpp>
#include <kr/server/server_match.hpp>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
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
        MatchData data; // the game data matches are built from; without `sim` every Start is aborted
        // How many players the room seats at once, at most net::kMaxLobbySlots; a join beyond it is refused
        // as RoomFull. The listener also holds the few peers that wait without a slot, and accepts no
        // connection past those.
        std::size_t maxPlayers = net::kMaxLobbySlots;
        // Where the network save "paused" a passed return vote writes is kept and offered from. Empty: none
        // is offered, and a passed vote fails as its save cannot be written.
        std::filesystem::path savesMpDir;
    };

    // Holds one LobbyRoom behind a PeerRouter with no local player, fed by an ENet listener. The room starts
    // without an owner: the first human to join owns it, the owner may promote another human, and when the
    // owner leaves the room passes to the human who joined earliest of those left (none left: ownerless
    // until the next join). On Start the server builds the match (ServerMatch) and sends its snapshot to
    // every human; once all loaded it runs the match headless, paced by the slowest guest. A start it cannot
    // build is aborted (StartFailed with the reason), as is one a guest fails or leaves. The match ends once
    // every human has left it; the room then reopens in the same process for the next match. A passed
    // return vote instead saves the match as "paused" in savesMpDir and returns its players to the room,
    // which keeps them seated and selects that save; "paused" is the only save the room offers, and a Start
    // with it continues the match at its tick. Every event is logged as one "event=<name> key=value ..."
    // line: connect, disconnect, join, leave, map, map_refused (the owner's copy of a map differs from the
    // server's), ready, chat, owner (from= and to= peer ids, 0 for none),
    // start, start_aborted, match_end, match_saved (name= and tick=), save_failed and lobby_reopened, and
    // the match's "tick=N event=hash hash=<16 hex>" every ServerMatch::kHashEveryTicks ticks. Not simulation
    // state.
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

        // Services the socket once and routes, logs and answers everything that arrived, then builds, runs
        // or ends the match. `nowMs` is a never-decreasing clock reading in milliseconds (it times the
        // pending-peer limit and paces the match's ticks).
        void step(std::uint64_t nowMs);

        [[nodiscard]] const net::LobbyState& state() const noexcept { return m_room.state(); }

        // Public LAN metadata for this step, using the configured name and capacity. Only seated humans
        // count, including the owner. The snapshot owns its name and is outside simulation state.
        [[nodiscard]] net::BeaconSnapshot beaconSnapshot(const ServeOptions& options) const;

        // Closes every connected peer's link (reason Closed, which a game client shows as "server stopped")
        // and services the socket briefly so the notices leave. Logs "event=stopped". The server is not
        // stepped afterwards.
        void shutdown();

    private:
        // Passes every call to the listener and keeps a copy of what poll() returned, for the log.
        class Tap final : public net::Transport {
        public:
            explicit Tap(net::Transport& inner) : m_inner(inner) {}
            bool send(net::PeerId to, std::vector<std::byte> bytes, net::Lane lane) override;
            [[nodiscard]] std::vector<net::Received> poll() override;
            void disconnect(net::PeerId to, std::uint32_t data) override { m_inner.disconnect(to, data); }
            void setPeerTimeout(net::PeerId to, std::uint32_t minimumMs, std::uint32_t maximumMs) override {
                m_inner.setPeerTimeout(to, minimumMs, maximumMs);
            }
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
        [[nodiscard]] std::optional<std::uint32_t> mapHash(const content::MapEntry& map);
        void beginMatch();
        void runMatch(std::uint64_t nowMs);
        void endMatch(std::uint64_t nowMs);
        // Saves the match as "paused" and ends it into the lobby with its players kept; false, with the
        // vote failed and the match going on, when the save cannot be written.
        bool returnAfterVote(std::uint64_t nowMs);
        void refreshOfferedSaves();
        void serviceSaveRequest();
        // Reads the save `name` and selects it in the room; refuses it when unreadable or not a network save.
        void selectSave(const std::string& name);
        [[nodiscard]] std::filesystem::path savePath(std::string_view name) const;

        core::Logger& m_log;
        std::vector<content::MapEntry> m_maps;
        std::map<std::string, std::uint32_t, std::less<>> m_mapHashes; // content hashes computed so far
        MatchData m_data;
        std::uint64_t m_entropy = 0;
        std::filesystem::path m_savesMpDir;
        std::unique_ptr<net::EnetTransport> m_listener;
        std::set<net::PeerId> m_connected; // peers whose link is up, for shutdown
        Tap m_tap;
        // Before the router, so the router, which points at the match's Host in Match, goes first.
        std::unique_ptr<ServerMatch> m_match;
        host::LobbyRoom m_room;
        host::PeerRouter m_router; // after the room: it must be destroyed first
    };

    // Steps `server` every few milliseconds, lobby and matches in turn, until `stop` is set; the step in
    // progress finishes, then the server is shut down (LobbyServer::shutdown). `stop` may be set from a
    // signal handler or another thread. An optional observer receives the same monotonic milliseconds
    // as the server after each step.
    void serveUntilStopped(LobbyServer& server, const std::atomic<bool>& stop,
                           const std::function<void(std::uint64_t)>& afterStep = {});

    // Runs `serve`: reads the game data of options.dataDir and the maps of options.mapsDir, listens on
    // options.port and serves until `stop` is set (serveUntilStopped). Returns false, after an error line,
    // when the data, the network or the port is unavailable; true after a stop. A failure to announce
    // on the LAN logs a warning and leaves the server running.
    [[nodiscard]] bool runServe(const ServeOptions& options, core::Logger& log,
                                const std::atomic<bool>& stop);

}
