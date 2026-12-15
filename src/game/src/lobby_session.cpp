#include "lobby_session.hpp"

#include <kr/menu/lobby_setup.hpp>

#include <algorithm>
#include <cstddef>
#include <utility>

namespace kr::game {

    namespace {

        // The menu's slot-type values (PlayersEventKind::SlotType); the computer kinds have no wire kind.
        constexpr int kMenuSlotOpen = 0;
        constexpr int kMenuSlotClosed = 1;

        // The options word of SetOptions: bit 0 fight mode, bit 1 fog, bits 8..15 speed step.
        constexpr std::uint32_t kFightBit = 1U;
        constexpr std::uint32_t kFogBit = 2U;
        constexpr std::uint32_t kSpeedShift = 8U;
        constexpr int kMaxSpeedStep = 0xFF;

        // The flags word of SetFlags: bit 0 the host configures the players, bit 1 random locations in teams.
        constexpr std::uint32_t kHostSetsBit = 1U;
        constexpr std::uint32_t kRandomizeBit = 2U;

        net::LobbyRequest wireRequest(net::LobbyRequestKind kind, std::uint8_t row, std::uint32_t value) {
            return {.kind = kind, .row = row, .value = value, .text = {}};
        }

        // The rows of the panel's player seats that the wire's state also has.
        std::size_t playerRows(const net::LobbyState& state) noexcept {
            return std::min(state.slots.size(), static_cast<std::size_t>(menu::kLobbyPlayerSlots));
        }

        void playersRequest(const menu::PlayersEvent& event, const net::LobbyState& state,
                            std::vector<net::Message>& out) {
            if (event.row < 0 || static_cast<std::size_t>(event.row) >= net::kMaxLobbySlots) {
                return;
            }
            const auto row = static_cast<std::uint8_t>(event.row);
            switch (event.kind) {
            case menu::PlayersEventKind::SlotType:
                if (event.value == kMenuSlotOpen || event.value == kMenuSlotClosed) {
                    const net::LobbySlotKind kind =
                        event.value == kMenuSlotOpen ? net::LobbySlotKind::Open : net::LobbySlotKind::Closed;
                    out.emplace_back(wireRequest(net::LobbyRequestKind::SetSlotKind, row,
                                                 static_cast<std::uint32_t>(kind)));
                }
                break;
            case menu::PlayersEventKind::AllSlots:
                if (event.value == kMenuSlotOpen || event.value == kMenuSlotClosed) {
                    const net::LobbySlotKind kind =
                        event.value == kMenuSlotOpen ? net::LobbySlotKind::Open : net::LobbySlotKind::Closed;
                    for (std::size_t i = 0; i < playerRows(state); ++i) {
                        const net::LobbySlotKind current = state.slots[i].kind;
                        if (current != net::LobbySlotKind::Human && current != kind) {
                            out.emplace_back(wireRequest(net::LobbyRequestKind::SetSlotKind,
                                                         static_cast<std::uint8_t>(i),
                                                         static_cast<std::uint32_t>(kind)));
                        }
                    }
                }
                break;
            case menu::PlayersEventKind::Location:
                if (const std::optional<std::uint8_t> location = wireLocation(event.value)) {
                    out.emplace_back(wireRequest(net::LobbyRequestKind::SetLocation, row, *location));
                }
                break;
            case menu::PlayersEventKind::Team:
                if (event.value >= 0 && event.value <= net::kMaxLobbyTeam) {
                    out.emplace_back(wireRequest(net::LobbyRequestKind::SetTeam, row,
                                                 static_cast<std::uint32_t>(event.value)));
                }
                break;
            case menu::PlayersEventKind::Color:
                // The menu's colour index is the wire's.
                if (event.value >= 0 && event.value <= net::kMaxLobbyColor) {
                    out.emplace_back(wireRequest(net::LobbyRequestKind::SetColor, row,
                                                 static_cast<std::uint32_t>(event.value)));
                }
                break;
            case menu::PlayersEventKind::Kick:
                out.emplace_back(wireRequest(net::LobbyRequestKind::Kick, row, 0));
                break;
            case menu::PlayersEventKind::Ban:
                out.emplace_back(wireRequest(net::LobbyRequestKind::Ban, row, 0));
                break;
            case menu::PlayersEventKind::Promote:
                out.emplace_back(wireRequest(net::LobbyRequestKind::Promote, row, 0));
                break;
            case menu::PlayersEventKind::HostDoesSetup:
            case menu::PlayersEventKind::Randomize: {
                const bool hostSets = event.kind == menu::PlayersEventKind::HostDoesSetup
                                          ? event.value != 0
                                          : state.hostDoesSetup;
                const bool randomize = event.kind == menu::PlayersEventKind::Randomize
                                           ? event.value != 0
                                           : state.randomizeTeamLocations;
                out.emplace_back(
                    wireRequest(net::LobbyRequestKind::SetFlags, 0,
                                (hostSets ? kHostSetsBit : 0U) | (randomize ? kRandomizeBit : 0U)));
                break;
            }
            case menu::PlayersEventKind::None:
            case menu::PlayersEventKind::Spectators:
            case menu::PlayersEventKind::Mute:
                break;
            }
        }

    }

    std::optional<std::uint8_t> wireLocation(int menuLocation) noexcept {
        if (menuLocation == 0) {
            return net::kRandomLocation;
        }
        if (menuLocation < 1 || menuLocation > net::kRandomLocation) {
            return std::nullopt;
        }
        return static_cast<std::uint8_t>(menuLocation - 1);
    }

    int menuLocation(std::uint8_t wireLocation) noexcept {
        return wireLocation == net::kRandomLocation ? 0 : wireLocation + 1;
    }

    std::uint32_t menuColor(std::uint8_t wireColor) noexcept {
        const auto index = static_cast<std::size_t>(wireColor);
        return index == 0 || index > menu::kMpColorCount ? 0U : menu::kMpColors[index - 1];
    }

    const content::MapEntry* findLobbyMap(std::span<const content::MapEntry> maps,
                                          std::string_view key) noexcept {
        if (key.empty()) {
            return nullptr;
        }
        const auto found = std::ranges::find(maps, key, &content::MapEntry::name);
        return found == maps.end() ? nullptr : &*found;
    }

    std::vector<std::uint8_t> humanLocations(const content::MapEntry& map) {
        std::vector<std::uint8_t> result;
        const std::vector<content::LocationInfo>& locations = map.locations.locations;
        for (std::size_t i = 0; i < locations.size() && i < net::kRandomLocation; ++i) {
            if (locations[i].canBeHuman) {
                result.push_back(static_cast<std::uint8_t>(i));
            }
        }
        return result;
    }

    host::LobbyMap lobbyMap(const content::MapEntry& map, std::uint32_t contentHash) {
        return {.hash = contentHash,
                .humanLocations = humanLocations(map),
                .blockTeams = map.texts.blockTeamSelection,
                .blockColors = map.texts.blockColorSelection};
    }

    menu::LobbyPlayers lobbyPlayers(const net::LobbyState& state, net::PeerId self,
                                    const content::MapEntry* map, std::string_view locationFormat) {
        menu::LobbyPlayers players;
        players.mapName = state.mapKey;
        players.speedStep = std::min<int>(state.speedStep, menu::kLobbySpeedSteps);
        for (std::size_t row = 0; row < playerRows(state); ++row) {
            const net::LobbySlotState& wire = state.slots[row];
            menu::LobbySlot& slot = players.slots[row];
            switch (wire.kind) {
            case net::LobbySlotKind::Open:
                slot.kind = menu::LobbySlotKind::Open;
                continue;
            case net::LobbySlotKind::Closed:
                slot.kind = menu::LobbySlotKind::Closed;
                continue;
            case net::LobbySlotKind::Human:
                break;
            }
            slot.kind = menu::LobbySlotKind::Human;
            slot.name = wire.name;
            slot.playerId = wire.peer;
            slot.flagSprite = static_cast<int>(wire.flag);
            slot.colorAbgr = menuColor(wire.color);
            slot.team = wire.team;
            slot.location = menuLocation(wire.location);
            slot.ready = wire.ready;
            slot.hasMap = !state.mapKey.empty() && wire.mapBytesTotal == 0;
            slot.downloadDone = wire.mapBytesDone;
            slot.downloadTotal = wire.mapBytesTotal;
            slot.pingMs = wire.peer == self ? 0 : -1;
            if (wire.peer == state.owner) {
                players.hostRow = static_cast<int>(row);
            }
            if (wire.peer == self) {
                players.myRow = static_cast<int>(row);
            }
        }
        players.passwordSet = state.locked;
        players.hostDoesSetup = state.hostDoesSetup;
        players.randomizeTeamLocations = state.randomizeTeamLocations;
        players.mapSelected = map != nullptr && !map->texts.blockTeamSelection;
        if (map != nullptr) {
            for (const std::uint8_t location : humanLocations(*map)) {
                const int number = menuLocation(location);
                std::string name(locationFormat);
                if (const std::size_t at = name.find("%d"); at != std::string::npos) {
                    name.replace(at, 2, std::to_string(number));
                }
                players.locationNumbers.push_back(number);
                players.locationNames.push_back(std::move(name));
            }
        }
        return players;
    }

    std::vector<net::Message> wireRequests(const menu::LobbyRequest& request, const net::LobbyState& state,
                                           std::span<const content::MapEntry> maps,
                                           const MapHashLookup& mapHash) {
        std::vector<net::Message> out;
        switch (request.kind) {
        case menu::LobbyRequest::Kind::Players:
            playersRequest(request.players, state, out);
            break;
        case menu::LobbyRequest::Kind::SetMap:
            if (request.text.empty()) {
                out.emplace_back(net::LobbyRequest{
                    .kind = net::LobbyRequestKind::SetMap, .row = 0, .value = 0, .text = {}});
            } else if (const content::MapEntry* map = findLobbyMap(maps, request.text)) {
                if (const std::optional<std::uint32_t> hash = mapHash(*map)) {
                    out.emplace_back(net::LobbyRequest{
                        .kind = net::LobbyRequestKind::SetMap, .row = 0, .value = *hash, .text = map->name});
                }
            }
            break;
        case menu::LobbyRequest::Kind::SetOptions: {
            const auto speed = static_cast<std::uint32_t>(std::clamp(request.value, 0, kMaxSpeedStep));
            const std::uint32_t value =
                (state.fightMode ? kFightBit : 0U) | (state.fog ? kFogBit : 0U) | (speed << kSpeedShift);
            out.emplace_back(wireRequest(net::LobbyRequestKind::SetOptions, 0, value));
            break;
        }
        case menu::LobbyRequest::Kind::SetReady:
            out.emplace_back(wireRequest(net::LobbyRequestKind::SetReady, 0, request.value != 0 ? 1U : 0U));
            break;
        case menu::LobbyRequest::Kind::Chat:
            out.emplace_back(
                net::LobbyChatPost{.mode = static_cast<net::LobbyChatMode>(request.chatMode),
                                   .target = static_cast<std::uint8_t>(std::clamp(request.value, 0, 0xFF)),
                                   .text = request.text});
            break;
        case menu::LobbyRequest::Kind::Start:
            out.emplace_back(wireRequest(net::LobbyRequestKind::Start, 0, 0));
            break;
        case menu::LobbyRequest::Kind::SetPassword:
            out.emplace_back(net::LobbyRequest{
                .kind = net::LobbyRequestKind::SetPassword, .row = 0, .value = 0, .text = request.text});
            break;
        case menu::LobbyRequest::Kind::DownloadMap:
            break; // the file transfer has no wire message yet
        }
        return out;
    }

    std::optional<content::MatchRequest> lobbyMatchRequest(const net::MatchStart& start, net::PeerId self,
                                                           std::span<const content::MapEntry> maps,
                                                           const MapHashLookup& mapHash) {
        const content::MapEntry* map = findLobbyMap(maps, start.mapKey);
        if (map == nullptr) {
            return std::nullopt;
        }
        // A map of the same name with other content would build another world from tick 0.
        if (const std::optional<std::uint32_t> hash = mapHash(*map); !hash || *hash != start.mapHash) {
            return std::nullopt;
        }
        content::MatchRequest request{.mapPath = map->mapPath,
                                      .seed = start.seed,
                                      .hand = std::nullopt,
                                      .color = std::nullopt,
                                      .fightMode = map->fightMode,
                                      .dynamicFog = start.fog,
                                      .slots = {}};
        for (const net::MatchStartSlot& slot : start.slots) {
            if (slot.kind != net::LobbySlotKind::Human) {
                continue;
            }
            std::optional<data::Rgb8> color;
            if (const std::uint32_t abgr = menuColor(slot.color); abgr != 0) {
                color = data::Rgb8{.r = static_cast<std::uint8_t>(abgr & 0xFFU),
                                   .g = static_cast<std::uint8_t>((abgr >> 8U) & 0xFFU),
                                   .b = static_cast<std::uint8_t>((abgr >> 16U) & 0xFFU)};
            }
            request.slots.push_back({.kind = content::SlotKind::Human,
                                     .location = slot.location,
                                     .team = slot.team,
                                     .color = color});
            if (slot.peer == self) {
                request.hand = slot.hand;
                request.color = color;
            }
        }
        return request;
    }

    LobbySession::LobbySession(std::span<const content::MapEntry> maps, std::string locationFormat,
                               std::uint64_t entropy, std::string name, std::uint32_t flag)
        : m_maps(maps), m_locationFormat(std::move(locationFormat)),
          m_link(net::makeLoopbackPair(kRoomPeer, kOwnerPeer)),
          m_room(
              kOwnerPeer,
              [this, maps](std::string_view key) -> std::optional<host::LobbyMap> {
                  if (const content::MapEntry* map = findLobbyMap(maps, key)) {
                      if (const std::optional<std::uint32_t> hash = cachedMapHash(*map)) {
                          return lobbyMap(*map, *hash);
                      }
                  }
                  return std::nullopt;
              },
              entropy) {
        static_cast<void>(m_room.addPeer(*m_link.first, kOwnerPeer));
        sendToRoom(net::LobbyJoin{.name = std::move(name), .flag = flag});
    }

    std::optional<std::uint32_t> LobbySession::cachedMapHash(const content::MapEntry& map) {
        if (const auto found = m_mapHashes.find(map.name); found != m_mapHashes.end()) {
            return found->second;
        }
        const std::optional<std::uint32_t> hash = content::mapContentHash(map);
        if (hash) {
            m_mapHashes.emplace(map.name, *hash);
        }
        return hash;
    }

    void LobbySession::sendToRoom(const net::Message& message) {
        static_cast<void>(m_link.second->send(kRoomPeer, net::encodeMessage(message)));
    }

    void LobbySession::send(const menu::LobbyRequest& request) {
        for (const net::Message& message :
             wireRequests(request, m_state, m_maps,
                          [this](const content::MapEntry& map) { return cachedMapHash(map); })) {
            sendToRoom(message);
        }
    }

    void LobbySession::reopen(std::uint64_t entropy) {
        // The first poll takes the old MatchStart and, with it, whatever queued behind it: poll() stops at a
        // MatchStart, so anything left for later would be read after the new state.
        static_cast<void>(poll());
        m_room.reopen(entropy);
        static_cast<void>(poll());
    }

    void LobbySession::syncState() {
        static_cast<void>(m_link.second->poll());
        m_state = m_room.state();
    }

    menu::LobbyPlayers LobbySession::players() const {
        return lobbyPlayers(m_state, kOwnerPeer, findLobbyMap(m_maps, m_state.mapKey), m_locationFormat);
    }

    std::vector<LobbyEvent> LobbySession::poll() {
        if (!m_routed) {
            m_room.poll();
        }
        std::vector<LobbyEvent> events;
        for (const net::Received& received : m_link.second->poll()) {
            const std::optional<net::Message> message = net::decodeMessage(received.bytes);
            if (!message) {
                continue;
            }
            if (const auto* state = std::get_if<net::LobbyStateMsg>(&*message)) {
                // A state older than the one shown is stale.
                if (state->state.version < m_state.version) {
                    continue;
                }
                m_state = state->state;
                events.emplace_back(lobbyPlayers(m_state, kOwnerPeer, findLobbyMap(m_maps, m_state.mapKey),
                                                 m_locationFormat));
            } else if (const auto* line = std::get_if<net::LobbyChatLine>(&*message)) {
                events.emplace_back(LobbyChat{.senderRow = line->senderRow,
                                              .mode = static_cast<menu::ChatMode>(line->mode),
                                              .text = line->text});
            } else if (const auto* start = std::get_if<net::MatchStart>(&*message)) {
                if (std::optional<content::MatchRequest> request =
                        lobbyMatchRequest(*start, kOwnerPeer, m_maps, [this](const content::MapEntry& map) {
                            return cachedMapHash(map);
                        })) {
                    events.emplace_back(std::move(*request));
                    break;
                }
            }
        }
        return events;
    }

}
