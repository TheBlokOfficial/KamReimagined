#pragma once

#include <kr/content/map_catalog.hpp>
#include <kr/host/lobby_room.hpp>

#include <cstdint>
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

}
