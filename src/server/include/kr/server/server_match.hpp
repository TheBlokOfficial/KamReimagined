#pragma once

#include <kr/content/map_catalog.hpp>
#include <kr/content/save_file.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/core/logger.hpp>
#include <kr/host/host.hpp>
#include <kr/host/lobby_maps.hpp>
#include <kr/host/lobby_room.hpp>
#include <kr/host/turn_inbox.hpp>
#include <kr/net/loopback.hpp>
#include <kr/net/message.hpp>
#include <kr/sim/world.hpp>

#include <bitset>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace kr::server {

    // Turns readings of a wall clock into whole simulation ticks at a game speed, as the game's own loop
    // does: a tick is 100 ms of game time at x1. Not simulation state.
    class TickClock {
    public:
        static constexpr std::uint64_t kTickMs = 100;
        // A stall (a slow machine, a debugger) is not caught up beyond this many ticks: the rest is dropped.
        static constexpr int kMaxTicksPerStep = 5;

        // The ticks due between the last call and `nowMs` (a never-decreasing reading in milliseconds) at
        // `speedTenths` (10 = x1, at least 1); the first call starts the clock and gives 0. At most
        // kMaxTicksPerStep; the fraction of a tick left over carries to the next call.
        [[nodiscard]] int advance(std::uint64_t nowMs, int speedTenths) noexcept;

    private:
        std::optional<std::uint64_t> m_lastMs;
        std::uint64_t m_pendingTenthMs = 0; // game time towards the next tick, in tenths of a millisecond
    };

    // The game data a server builds its matches from; both must outlive every match built from them.
    struct MatchData {
        const content::SimData* sim = nullptr;
        const content::ImportData* importData = nullptr;
        std::uint64_t rulesFingerprint = 0; // content::rulesFingerprint() of that data
    };

    class ServerMatch;

    // The network save a start in the room's save mode continues: the file and the room's description of
    // it, which the file must still match.
    struct SavedStartSource {
        std::filesystem::path path;
        host::LobbySave description;
    };

    // A match built for a start, or why it could not be built.
    struct MatchBuild {
        std::unique_ptr<ServerMatch> match;
        net::StartFailedReason failure = net::StartFailedReason::Other; // without a match only
        std::string detail;                                             // without a match only, for the log
    };

    // A match the dedicated server runs with no player of its own (docs/design/multiplayer.md, Dedicated
    // server): it builds the world as the game's host does (the map assembled from the start, packed into
    // the start snapshot and loaded back, so the server plays the very world its guests load), owns the
    // match's Host and ticks the world headless at the start's speed from the turns the Host seals, which a
    // receive-only peer of its own takes in like any guest. The state hash of every kHashEveryTicks-th tick
    // goes to the Host, which compares it with the guests', and to the log as "tick=N event=hash hash=<16
    // hex>". The world is deterministic state; the rest is not.
    class ServerMatch {
    public:
        static constexpr std::uint64_t kHashEveryTicks = 10;
        // How long a match with only Away humans is kept, in milliseconds on the server clock.
        static constexpr std::uint64_t kDesertedMatchMs = 60'000;
        // The id the Host knows the server's own receive-only peer by; the listener's ids start above it.
        static constexpr net::PeerId kObserverPeer = 0;

        // Builds the match `start` orders from `maps` (its map found by key and its content hash, given by
        // `mapHash`, checked against the start's) and `data`. With `saved`, the match continues that save
        // at its tick instead (host::loadSavedMatchStart: the saved world, history, turns and controllers);
        // the map still gives the hands' start tiles. Without a match when the map is missing or differs,
        // the assembly fails, the packed snapshot does not load back or the save does not load or match its
        // description; `failure` is then what the start is aborted with.
        [[nodiscard]] static MatchBuild build(const net::MatchStart& start,
                                              std::span<const content::MapEntry> maps,
                                              const host::MapHashLookup& mapHash, const MatchData& data,
                                              core::Logger& log, const SavedStartSource* saved = nullptr);

        ServerMatch(const ServerMatch&) = delete;
        ServerMatch& operator=(const ServerMatch&) = delete;
        ~ServerMatch();

        // The match's Host, for PeerRouter::startMatch; it lives as long as this match.
        [[nodiscard]] host::Host& matchHost() noexcept { return m_host; }
        // The start snapshot every guest loads, once: later calls give an empty one.
        [[nodiscard]] net::MatchSnapshot takeSnapshot();

        // Once the router is in Match: seals the turns due and runs the ticks `nowMs` makes due at the
        // Host's speed, each only while the Host lets it run (every guest close enough behind) and its turn
        // is here; a tick that may not run ends the step, and the time it had is dropped. `maxRttMs` is the
        // highest round-trip time of the guests (PeerRouter::matchRttMs()), from which the Host re-evaluates
        // its input delay every Host::kDelayAdjustTicks ticks. The guests held back are announced to every
        // guest (the waiting overlay). Mismatches, lost peers and delay changes are logged.
        void step(std::uint64_t nowMs, std::uint32_t maxRttMs);

        // The requested hand's peer if it has waited continuously for at least host::kWaitDropSeconds,
        // otherwise empty. Call after step() at the same server clock reading in milliseconds.
        [[nodiscard]] std::optional<net::PeerId> waitedLongEnough(std::uint8_t hand,
                                                                  std::uint64_t nowMs) const;

        // True when every human has left or the all-Away deadline has passed on the server clock in ms.
        [[nodiscard]] bool deserted(std::uint64_t nowMs) const noexcept {
            return m_allLeft || (m_allAwaySinceMs && nowMs - *m_allAwaySinceMs >= kDesertedMatchMs);
        }
        [[nodiscard]] const sim::World& world() const noexcept { return m_world; }

        // Writes the match at its tick T to `path` as the network save `name` (content::writeSave): it first
        // seals the turns due, even while paused, and takes turn T into the world's queue, so the file holds
        // the world with turn T queued and the turns sealed after it. The file's local hand is sim::kNoHand,
        // the server playing none; its rows are the start's humans, each in the match while its hand plays
        // and its player has not departed, and, for a resumed save, the saved hands nobody took, never in
        // the match. Call it between two steps. False when the file cannot be
        // written; the match may go on, turn T already queued.
        [[nodiscard]] bool save(const std::filesystem::path& path, const std::string& name);

    private:
        ServerMatch(sim::World world, net::MatchSnapshot snapshot, const net::MatchStart& start,
                    content::SaveFile saveBase, core::Logger& log);
        void runTick();
        void watchWaited(std::uint64_t nowMs);
        void logFaults();

        // A guest the Host waits for, and since when on the server clock.
        struct Waited {
            host::LostPeer peer;
            std::uint64_t sinceMs = 0;
        };

        core::Logger& m_log;
        sim::World m_world;
        net::LoopbackPair m_link; // first: the Host's end; second: the server's own receive-only peer
        host::Host m_host;
        host::TurnInbox m_inbox;
        TickClock m_clock;
        net::MatchSnapshot m_snapshot;
        net::MatchStart m_start;
        // The header and session fields fixed for the match; save() fills in the rest.
        content::SaveFile m_saveBase;
        std::vector<std::byte> m_startSnapshot; // sim::saveWorld() bytes of the match's tick 0
        std::vector<content::CommandLogEntry> m_commandLog;
        std::bitset<sim::kMaxPlayers> m_departed; // hands whose player left, by their HandDropped event
        std::vector<std::uint8_t> m_humans;
        std::optional<std::uint64_t> m_allAwaySinceMs;
        bool m_allLeft = false;
        std::vector<Waited> m_waited;
        std::vector<std::uint8_t> m_announced; // the hands last announced as waited for
    };

}
