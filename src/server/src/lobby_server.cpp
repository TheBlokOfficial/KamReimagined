#include <kr/content/save_file.hpp>
#include <kr/core/version.hpp>
#include <kr/host/lobby_maps.hpp>
#include <kr/server/lobby_server.hpp>

#include <chrono>
#include <format>
#include <thread>
#include <utility>
#include <variant>

namespace kr::server {

    namespace {

        // The listener's room for peers that connected but hold no slot yet.
        constexpr std::size_t kPendingPeers = 4;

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
        m_seen.insert(m_seen.end(), entries.begin(), entries.end());
        return entries;
    }

    std::vector<net::Received> LobbyServer::Tap::take() {
        return std::exchange(m_seen, {});
    }

    std::unique_ptr<LobbyServer> LobbyServer::listen(const net::EnetLibrary& library, LobbyServerSetup setup,
                                                     core::Logger& log) {
        auto listener = net::EnetTransport::listen(library, kFirstPeer, setup.port,
                                                   net::kMaxLobbySlots + kPendingPeers, setup.loopbackOnly);
        if (!listener) {
            return nullptr;
        }
        return std::unique_ptr<LobbyServer>(new LobbyServer(std::move(listener), std::move(setup), log));
    }

    LobbyServer::LobbyServer(std::unique_ptr<net::EnetTransport> listener, LobbyServerSetup setup,
                             core::Logger& log)
        : m_log(log), m_maps(std::move(setup.maps)), m_listener(std::move(listener)), m_tap(*m_listener),
          m_room(
              kFirstPeer, [this](std::string_view key) { return lookup(key); }, setup.entropy),
          m_router(m_room) {
        m_room.setJoinPolicy(std::move(setup.policy));
        m_room.setRemoteOwner();
        m_router.addEndpoint(m_tap);
    }

    std::uint16_t LobbyServer::port() const {
        return m_listener->port();
    }

    std::optional<host::LobbyMap> LobbyServer::lookup(std::string_view key) {
        const content::MapEntry* map = host::findLobbyMap(m_maps, key);
        if (map == nullptr) {
            return std::nullopt;
        }
        auto cached = m_mapHashes.find(key);
        if (cached == m_mapHashes.end()) {
            const std::optional<std::uint32_t> hash = content::mapContentHash(*map);
            if (!hash) {
                return std::nullopt;
            }
            cached = m_mapHashes.emplace(std::string(key), *hash).first;
        }
        return host::lobbyMap(*map, cached->second);
    }

    void LobbyServer::step(std::uint64_t nowMs) {
        const net::LobbyState before = state();
        m_router.poll(nowMs);
        for (const net::Received& received : m_tap.take()) {
            logEntry(received);
        }
        for (const host::PeerLoss& loss : m_router.takeLost()) {
            if (loss.peer == state().owner) {
                // The room cannot hand its ownership over yet, so nobody can pick a map or start until the
                // server restarts.
                m_log.log(core::LogLevel::Warning, "event=owner_left peer={} room=ownerless", loss.peer);
            }
        }
        logChanges(before);
        if (m_room.started() && m_router.phase() == host::RouterPhase::Start) {
            const net::MatchStart& start = *m_room.matchStart();
            m_log.log(core::LogLevel::Info, "event=start start_id={} map={}", start.startId,
                      logValue(start.mapKey));
            // This server does not run matches yet: the start is abandoned at once and the room reopens.
            m_router.abortStart(net::StartFailedReason::Other);
            static_cast<void>(m_router.takeAborts());
            m_log.log(core::LogLevel::Info, "event=start_aborted reason=not_supported");
        }
    }

    void LobbyServer::logEntry(const net::Received& received) {
        switch (received.kind) {
        case net::ReceivedKind::Connected:
            m_log.log(core::LogLevel::Info, "event=connect peer={}", received.from);
            return;
        case net::ReceivedKind::Disconnected:
            m_log.log(core::LogLevel::Info, "event=disconnect peer={} reason={}", received.from,
                      reasonName(received.reason));
            return;
        case net::ReceivedKind::Data:
            break;
        }
        const std::optional<net::Message> message = net::decodeMessage(received.bytes);
        if (const auto* post = message ? std::get_if<net::LobbyChatPost>(&*message) : nullptr) {
            m_log.log(core::LogLevel::Info, "event=chat peer={} mode={} text={}", received.from,
                      chatModeName(post->mode), logValue(post->text));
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

    bool runServe(const ServeOptions& options, core::Logger& log) {
        const std::optional<std::uint64_t> fingerprint =
            content::rulesFingerprint(options.dataDir, options.dataDir / "packs");
        if (!fingerprint) {
            log.log(core::LogLevel::Error, "event=error what=data dir={}",
                    logValue(options.dataDir.string()));
            return false;
        }
        const std::vector<std::string> languages{"eng"};
        const content::MapCatalog catalog = content::MapCatalog::scan(options.mapsDir, languages);
        const net::EnetLibrary library;
        if (!library.ok()) {
            log.log(core::LogLevel::Error, "event=error what=network");
            return false;
        }
        LobbyServerSetup setup;
        setup.port = options.port;
        setup.policy = {.label = core::versionLabel(), .rulesFingerprint = *fingerprint, .playerBuild = true};
        setup.maps = catalog.maps();
        // The room's draws need only differ between runs; they are not replayed.
        setup.entropy =
            static_cast<std::uint64_t>(std::chrono::system_clock::now().time_since_epoch().count());
        const std::unique_ptr<LobbyServer> server = LobbyServer::listen(library, std::move(setup), log);
        if (!server) {
            log.log(core::LogLevel::Error, "event=error what=port port={}", options.port);
            return false;
        }
        log.log(core::LogLevel::Info, "event=listening port={} maps={} version={}", server->port(),
                catalog.maps().size(), logValue(core::versionLabel()));
        const auto begin = std::chrono::steady_clock::now();
        for (;;) {
            const auto elapsed = std::chrono::steady_clock::now() - begin;
            server->step(static_cast<std::uint64_t>(
                std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count()));
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }

}
