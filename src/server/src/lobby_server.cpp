#include <kr/content/save_file.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/core/version.hpp>
#include <kr/host/lobby_maps.hpp>
#include <kr/host/start_snapshot_wire.hpp>
#include <kr/net/beacon.hpp>
#include <kr/server/lobby_server.hpp>

#include <algorithm>
#include <chrono>
#include <format>
#include <iterator>
#include <random>
#include <span>
#include <string>
#include <thread>
#include <utility>
#include <variant>

namespace kr::server {

    namespace {

        // The listener's room for peers that connected but hold no slot yet.
        constexpr std::size_t kPendingPeers = 4;

        // The save a passed return vote writes, under the name and extension the game gives its own, so a
        // player can also pick the file up in a game's lobby.
        constexpr std::string_view kPausedSave = "paused";
        constexpr std::string_view kSaveExtension = ".krsave";

        std::uint64_t drawRejoinKey() {
            std::random_device device;
            const std::uint64_t high = device();
            return (high << 32U) | device();
        }

        // A log value in quotes, `"` and `\` escaped, control bytes as \xNN, so one line stays one line.
        std::string logValue(std::string_view text) {
            std::string out = "\"";
            for (const char c : text) {
                if (c == '"' || c == '\\') {
                    out += '\\';
                    out += c;
                } else if (static_cast<unsigned char>(c) < 0x20) {
                    out += std::format("\\x{:02x}", static_cast<unsigned>(static_cast<unsigned char>(c)));
                } else {
                    out += c;
                }
            }
            out += '"';
            return out;
        }

        std::string_view reasonName(net::DisconnectReason reason) {
            switch (reason) {
            case net::DisconnectReason::Closed:
                return "closed";
            case net::DisconnectReason::TimedOut:
                return "timed_out";
            case net::DisconnectReason::WrongVersion:
                return "wrong_version";
            case net::DisconnectReason::GameInProgress:
                return "game_in_progress";
            case net::DisconnectReason::Kicked:
                return "kicked";
            case net::DisconnectReason::Banned:
                return "banned";
            }
            return "unknown";
        }

        std::string_view chatModeName(net::LobbyChatMode mode) {
            switch (mode) {
            case net::LobbyChatMode::All:
                return "all";
            case net::LobbyChatMode::Team:
                return "team";
            case net::LobbyChatMode::Spectators:
                return "spectators";
            case net::LobbyChatMode::Whisper:
                return "whisper";
            }
            return "unknown";
        }

        const net::LobbySlotState* humanOf(const net::LobbyState& state, net::PeerId peer) {
            for (const net::LobbySlotState& slot : state.slots) {
                if (slot.kind == net::LobbySlotKind::Human && slot.peer == peer) {
                    return &slot;
                }
            }
            return nullptr;
        }

    }

    bool LobbyServer::Tap::send(net::PeerId to, std::vector<std::byte> bytes, net::Lane lane) {
        return m_inner.send(to, std::move(bytes), lane);
    }

    std::vector<net::Received> LobbyServer::Tap::poll() {
        std::vector<net::Received> entries = m_inner.poll();
        // Only connection events are logged; copying every packet would let a stranger's flood cost memory.
        std::ranges::copy_if(entries, std::back_inserter(m_seen), [](const net::Received& received) {
            return received.kind != net::ReceivedKind::Data;
        });
        return entries;
    }

    std::vector<net::Received> LobbyServer::Tap::take() {
        return std::exchange(m_seen, {});
    }

    std::unique_ptr<LobbyServer> LobbyServer::listen(const net::EnetLibrary& library, LobbyServerSetup setup,
                                                     core::Logger& log) {
        auto listener = net::EnetTransport::listen(
            library, kFirstPeer, setup.port, std::min(setup.maxPlayers, net::kMaxLobbySlots) + kPendingPeers,
            setup.loopbackOnly);
        if (!listener) {
            return nullptr;
        }
        return std::unique_ptr<LobbyServer>(new LobbyServer(std::move(listener), std::move(setup), log));
    }

    LobbyServer::LobbyServer(std::unique_ptr<net::EnetTransport> listener, LobbyServerSetup setup,
                             core::Logger& log)
        : m_log(log), m_maps(std::move(setup.maps)), m_data(setup.data), m_entropy(setup.entropy),
          m_savesMpDir(std::move(setup.savesMpDir)), m_listener(std::move(listener)), m_tap(*m_listener),
          m_room(
              std::nullopt, [this](std::string_view key) { return lookup(key); }, setup.entropy,
              drawRejoinKey),
          m_router(m_room, std::nullopt, {}, &log) {
        m_room.setJoinPolicy(std::move(setup.policy));
        m_room.setRemoteOwner();
        // The listener holds more links than this, for peers that hold no slot yet.
        m_room.setPlayerLimit(setup.maxPlayers);
        m_room.keepRelayedPosts();
        m_router.addEndpoint(m_tap);
        refreshOfferedSaves();
    }

    std::uint16_t LobbyServer::port() const {
        return m_listener->port();
    }

    net::BeaconSnapshot LobbyServer::beaconSnapshot(const ServeOptions& options) const {
        net::BeaconState phase = net::BeaconState::Lobby;
        switch (m_router.phase()) {
        case host::RouterPhase::Lobby:
            break;
        case host::RouterPhase::Start:
            phase = net::BeaconState::Loading;
            break;
        case host::RouterPhase::Match:
            phase = net::BeaconState::Game;
            break;
        }
        const auto players = static_cast<std::uint8_t>(
            std::ranges::count(state().slots, net::LobbySlotKind::Human, &net::LobbySlotState::kind));
        return {.state = phase,
                .players = players,
                .maxPlayers = options.maxPlayers,
                .locked = state().locked,
                .name = net::lanLabel(options.name, net::kMaxBeaconNameBytes),
                .gamePort = port()};
    }

    std::optional<host::LobbyMap> LobbyServer::lookup(std::string_view key) {
        const content::MapEntry* map = host::findLobbyMap(m_maps, key);
        if (map == nullptr) {
            return std::nullopt;
        }
        const std::optional<std::uint32_t> hash = mapHash(*map);
        if (!hash) {
            return std::nullopt;
        }
        return host::lobbyMap(*map, *hash);
    }

    std::optional<std::uint32_t> LobbyServer::mapHash(const content::MapEntry& map) {
        auto cached = m_mapHashes.find(map.name);
        if (cached == m_mapHashes.end()) {
            const std::optional<std::uint32_t> hash = content::mapContentHash(map);
            if (!hash) {
                return std::nullopt;
            }
            cached = m_mapHashes.emplace(map.name, *hash).first;
        }
        return cached->second;
    }

    void LobbyServer::step(std::uint64_t nowMs) {
        // Enforce the all-Away deadline before a returning peer can reset it.
        if (m_match && m_match->deserted(nowMs)) {
            endMatch(nowMs);
        }
        const net::LobbyState before = state();
        m_router.poll(nowMs);
        for (const net::Received& received : m_tap.take()) {
            logEntry(received);
        }
        for (const host::LobbyRoom::RelayedPost& post : m_room.takeRelayedPosts()) {
            m_log.log(core::LogLevel::Info, "event=chat peer={} mode={} text={}", post.peer,
                      chatModeName(post.mode), logValue(post.text));
        }
        static_cast<void>(m_router.takeLost());
        if (const auto refused = m_room.takeRefusedMap()) {
            m_log.log(core::LogLevel::Info, "event=map_refused reason=hash key={} theirs={:08x} ours={:08x}",
                      logValue(refused->key), refused->offered, refused->held);
        }
        logChanges(before);
        if (state().owner != before.owner) {
            // Peer ids start at kFirstPeer, so 0 stands for "no owner" on either side.
            m_log.log(core::LogLevel::Info, "event=owner from={} to={}", before.owner, state().owner);
        }
        // A guest that failed or left while loading aborted the start, and the router reopened the room; a
        // Start in the same poll would otherwise find the stale match built.
        for (const host::StartAbort& abort : m_router.takeAborts()) {
            m_log.log(core::LogLevel::Info, "event=start_aborted reason=peer peer={}", abort.peer);
            m_match.reset();
        }
        if (m_router.phase() == host::RouterPhase::Lobby) {
            serviceSaveRequest();
        }
        if (m_room.started() && m_router.phase() == host::RouterPhase::Start && !m_match) {
            beginMatch();
        }
        if (m_match && m_router.phase() == host::RouterPhase::Match) {
            runMatch(nowMs);
        }
    }

    void LobbyServer::shutdown() {
        for (const net::PeerId peer : m_connected) {
            m_listener->disconnect(
                peer, net::packDisconnectData(net::DisconnectReason::Closed, net::kProtocolVersion));
        }
        // ENet sends a delayed disconnect from inside a service call, so the notices need a few rounds.
        for (int round = 0; round < 10; ++round) {
            static_cast<void>(m_listener->poll());
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        m_log.log(core::LogLevel::Info, "event=stopped peers={}", m_connected.size());
        m_connected.clear();
    }

    void LobbyServer::beginMatch() {
        const net::MatchStart& start = *m_room.matchStart();
        m_log.log(core::LogLevel::Info, "event=start start_id={} map={}", start.startId,
                  logValue(start.mapKey));
        const auto abort = [this](net::StartFailedReason reason, std::string_view name,
                                  std::string_view detail) {
            m_router.abortStart(reason);
            static_cast<void>(m_router.takeAborts());
            m_match.reset();
            m_log.log(core::LogLevel::Info, "event=start_aborted reason={} detail={}", name,
                      logValue(detail));
        };
        if (m_data.sim == nullptr || m_data.importData == nullptr) {
            abort(net::StartFailedReason::Other, "no_data", "the server has no game data");
            return;
        }
        std::optional<SavedStartSource> saved;
        if (const std::optional<host::LobbySave>& description = m_room.saveDescription()) {
            saved = SavedStartSource{.path = savePath(description->name), .description = *description};
        }
        MatchBuild build = ServerMatch::build(
            start, m_maps, [this](const content::MapEntry& map) { return mapHash(map); }, m_data, m_log,
            saved ? &*saved : nullptr);
        if (!build.match) {
            abort(build.failure, "build", build.detail);
            return;
        }
        m_match = std::move(build.match);
        if (!m_router.startMatch(m_match->matchHost(), m_match->takeSnapshot())) {
            abort(net::StartFailedReason::Other, "router", "the router refused the match");
        }
    }

    void LobbyServer::runMatch(std::uint64_t nowMs) {
        // Before the step, so the save holds the tick the vote passed at and no turn sealed after it.
        for (const net::VoteState& vote : m_router.takeVoteStates()) {
            if (vote.outcome == net::VoteOutcome::Passed && returnAfterVote(nowMs)) {
                return;
            }
        }
        m_match->step(nowMs, m_router.matchRttMs());
        if (m_match->deserted(nowMs)) {
            endMatch(nowMs);
            return;
        }
        for (const net::DropRequest& drop : m_router.takeDropRequests()) {
            if (const auto peer = m_match->waitedLongEnough(drop.hand, nowMs);
                peer && m_router.dropPeer(*peer)) {
                m_log.log(core::LogLevel::Info, "event=peer_dropped peer={} hand={}", *peer, drop.hand);
            }
        }
    }

    void LobbyServer::endMatch(std::uint64_t nowMs) {
        m_log.log(core::LogLevel::Info, "event=match_end tick={}", m_match->world().tickCount());
        // The router lets go of the match's Host here, so the match may go after it.
        m_router.endMatch();
        m_room.reopen(m_entropy + nowMs);
        m_match.reset();
        m_log.log(core::LogLevel::Info, "event=lobby_reopened");
    }

    bool LobbyServer::returnAfterVote(std::uint64_t nowMs) {
        const std::string name(kPausedSave);
        const std::uint64_t tick = m_match->world().tickCount();
        if (m_savesMpDir.empty() || !m_match->save(savePath(name), name)) {
            m_log.log(core::LogLevel::Info, "event=save_failed name={} tick={}", logValue(name), tick);
            m_router.failReturnVote();
            return false;
        }
        m_log.log(core::LogLevel::Info, "event=match_saved name={} tick={}", logValue(name), tick);
        // The players are told and stay in the room; the router lets go of the match's Host here, so the
        // match may go after it.
        m_router.endMatch(host::KeepPeers{}, {.saveName = name, .tick = tick});
        m_room.reopen(m_entropy + nowMs);
        m_match.reset();
        refreshOfferedSaves();
        selectSave(name);
        m_log.log(core::LogLevel::Info, "event=lobby_reopened");
        return true;
    }

    std::filesystem::path LobbyServer::savePath(std::string_view name) const {
        return m_savesMpDir / (std::string(name) + std::string(kSaveExtension));
    }

    void LobbyServer::refreshOfferedSaves() {
        std::vector<std::string> offered;
        if (!m_savesMpDir.empty()) {
            const content::SaveSessionResult read =
                content::readSaveSession(savePath(kPausedSave), m_data.rulesFingerprint);
            if (read.status == content::SaveStatus::Ok && !read.session->netMatch.hands.empty()) {
                offered.emplace_back(kPausedSave);
            }
        }
        m_room.setOfferedSaves(std::move(offered));
    }

    void LobbyServer::serviceSaveRequest() {
        if (const std::optional<std::string> name = m_room.takeSaveRequest()) {
            selectSave(*name);
        }
    }

    void LobbyServer::selectSave(const std::string& name) {
        if (!m_savesMpDir.empty()) {
            const content::ReadSaveResult read = content::readSave(savePath(name), m_data.rulesFingerprint);
            if (m_data.sim != nullptr && read.save && !read.save->session.netMatch.hands.empty()) {
                host::LobbySave save = host::describeSave(name, *read.save, *m_data.sim);
                const auto seated =
                    std::ranges::count(state().slots, net::LobbySlotKind::Human, &net::LobbySlotState::kind);
                if (static_cast<std::size_t>(seated) > save.hands.size()) {
                    return; // the save stays offered for a room with fewer players
                }
                if (m_room.enterSaveMode(std::move(save))) {
                    return;
                }
            }
        }
        m_room.refuseSave(name);
    }

    void LobbyServer::logEntry(const net::Received& received) {
        switch (received.kind) {
        case net::ReceivedKind::Connected:
            m_connected.insert(received.from);
            m_log.log(core::LogLevel::Info, "event=connect peer={}", received.from);
            return;
        case net::ReceivedKind::Disconnected:
            m_connected.erase(received.from);
            m_log.log(core::LogLevel::Info, "event=disconnect peer={} reason={}", received.from,
                      reasonName(received.reason));
            return;
        case net::ReceivedKind::Data:
            return;
        }
    }

    void LobbyServer::logChanges(const net::LobbyState& before) {
        const net::LobbyState& after = state();
        for (std::size_t row = 0; row < after.slots.size(); ++row) {
            const net::LobbySlotState& slot = after.slots[row];
            if (slot.kind != net::LobbySlotKind::Human) {
                continue;
            }
            const net::LobbySlotState* old = humanOf(before, slot.peer);
            if (old == nullptr) {
                m_log.log(core::LogLevel::Info, "event=join peer={} row={} name={}", slot.peer, row,
                          logValue(slot.name));
            } else if (old->ready != slot.ready) {
                m_log.log(core::LogLevel::Info, "event=ready peer={} ready={}", slot.peer,
                          slot.ready ? 1 : 0);
            }
        }
        for (const net::LobbySlotState& slot : before.slots) {
            if (slot.kind == net::LobbySlotKind::Human && humanOf(after, slot.peer) == nullptr) {
                m_log.log(core::LogLevel::Info, "event=leave peer={} name={}", slot.peer,
                          logValue(slot.name));
            }
        }
        if (after.mapKey != before.mapKey || after.mapHash != before.mapHash) {
            m_log.log(core::LogLevel::Info, "event=map key={} hash={:08x}", logValue(after.mapKey),
                      after.mapHash);
        }
    }

    void serveUntilStopped(LobbyServer& server, const std::atomic<bool>& stop,
                           const std::function<void(std::uint64_t)>& afterStep) {
        const auto begin = std::chrono::steady_clock::now();
        do {
            const auto elapsed = std::chrono::steady_clock::now() - begin;
            const auto nowMs = static_cast<std::uint64_t>(
                std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count());
            server.step(nowMs);
            if (afterStep) {
                afterStep(nowMs);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        } while (!stop.load());
        server.shutdown();
    }

    bool runServe(const ServeOptions& options, core::Logger& log, const std::atomic<bool>& stop) {
        const std::optional<std::uint64_t> fingerprint =
            content::rulesFingerprint(options.dataDir, options.dataDir / "packs");
        if (!fingerprint) {
            log.log(core::LogLevel::Error, "event=error what=data dir={}",
                    logValue(options.dataDir.string()));
            return false;
        }
        // Loaded once and kept for every match of the process.
        const content::SimDataResult sim = content::loadSimData(options.dataDir, options.dataDir / "packs");
        if (!sim.ok()) {
            log.log(core::LogLevel::Error, "event=error what=data error={}", logValue(sim.error));
            return false;
        }
        for (const std::string& warning : sim.warnings) {
            log.log(core::LogLevel::Warning, "event=load note={}", logValue(warning));
        }
        const content::ImportDataResult imported =
            content::loadImportData(options.dataDir, options.dataDir / "packs", *sim.data);
        if (!imported.ok()) {
            log.log(core::LogLevel::Error, "event=error what=data error={}", logValue(imported.error));
            return false;
        }
        for (const std::string& warning : imported.warnings) {
            log.log(core::LogLevel::Warning, "event=load note={}", logValue(warning));
        }
        const std::vector<std::string> languages{"eng"};
        const content::MapCatalog catalog =
            content::MapCatalog::scan(options.mapsDir, languages, std::span{imported.data->playerColors});
        const net::EnetLibrary library;
        if (!library.ok()) {
            log.log(core::LogLevel::Error, "event=error what=network");
            return false;
        }
        LobbyServerSetup setup;
        setup.port = options.port;
        setup.maxPlayers = options.maxPlayers;
        setup.policy = {.label = core::versionLabel(), .rulesFingerprint = *fingerprint, .playerBuild = true};
        setup.maps = catalog.maps();
        setup.savesMpDir = options.savesMpDir;
        setup.data = {.sim = &*sim.data, .importData = &*imported.data, .rulesFingerprint = *fingerprint};
        // The room's draws need only differ between runs; they are not replayed.
        setup.entropy =
            static_cast<std::uint64_t>(std::chrono::system_clock::now().time_since_epoch().count());
        const std::unique_ptr<LobbyServer> server = LobbyServer::listen(library, std::move(setup), log);
        if (!server) {
            log.log(core::LogLevel::Error, "event=error what=port port={}", options.port);
            return false;
        }
        log.log(core::LogLevel::Info, "event=listening port={} name={} max_players={} maps={} version={}",
                server->port(), logValue(options.name), options.maxPlayers, catalog.maps().size(),
                logValue(core::versionLabel()));
        net::BeaconAnnouncer beacon(options.beacon ? net::openBeaconSender() : nullptr);
        std::function<void(std::uint64_t)> announce;
        bool warned = false;
        if (options.beacon && !beacon.instanceId()) {
            log.log(core::LogLevel::Warning, "event=beacon_failed what=setup port={}", net::kBeaconPort);
        } else if (options.beacon &&
                   net::encodeBeacon(*beacon.instanceId(), server->beaconSnapshot(options)).empty()) {
            log.log(core::LogLevel::Warning, "event=beacon_failed what=name");
        } else if (options.beacon) {
            log.log(core::LogLevel::Info, "event=beacon_started port={}", net::kBeaconPort);
            announce = [&](std::uint64_t nowMs) {
                const auto details = [&] { return net::lanDetailsFromLobby(server->state()); };
                if (!beacon.tick(nowMs, server->beaconSnapshot(options), details) && !warned) {
                    log.log(core::LogLevel::Warning, "event=beacon_failed what={} port={}",
                            beacon.snapshotRejected() ? "snapshot" : "send", net::kBeaconPort);
                    warned = true;
                }
            };
        }
        serveUntilStopped(*server, stop, announce);
        return true;
    }

}
