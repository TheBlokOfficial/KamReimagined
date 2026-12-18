#pragma once

#include <kr/content/map_catalog.hpp>
#include <kr/content/match_request.hpp>
#include <kr/host/lobby_room.hpp>
#include <kr/net/message.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

// The glue between a map catalogue and the lobby room, shared by the game's own room and the dedicated
// server.
namespace kr::host {

    // The map of `maps` whose name is `key` (the catalogue's names are the lobby's map keys); null if none.
    [[nodiscard]] const content::MapEntry* findLobbyMap(std::span<const content::MapEntry> maps,
                                                        std::string_view key) noexcept;

    // The map's human locations, 0-based, in location order.
    [[nodiscard]] std::vector<std::uint8_t> humanLocations(const content::MapEntry& map);

    // What the room checks a SetMap against: `contentHash` (content::mapContentHash, the hash of the map's
    // .map, .dat and .txt bytes), the human locations (0-based) and the team and colour blocks.
    [[nodiscard]] LobbyMap lobbyMap(const content::MapEntry& map, std::uint32_t contentHash);

    // The content hash of a map, None when its files cannot be read.
    using MapHashLookup = std::function<std::optional<std::uint32_t>(const content::MapEntry&)>;

    // The match `start` orders, as the player `self` builds it: the map of `start.mapKey` from `maps`, the
    // Human slots with their locations, teams and colours, `self`'s hand and colour (none when `self` holds
    // no slot, as on a server), the room's seed (never 0, so the caller keeps it) and fog. None when the map
    // is not in `maps`, or when its content hash (`mapHash`) differs from the host's `start.mapHash` or
    // cannot be read: the start is refused.
    [[nodiscard]] std::optional<content::MatchRequest>
    lobbyMatchRequest(const net::MatchStart& start, net::PeerId self, std::span<const content::MapEntry> maps,
                      const MapHashLookup& mapHash);

}
