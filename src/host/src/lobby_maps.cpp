#include <kr/host/lobby_maps.hpp>
#include <kr/net/message.hpp>

#include <algorithm>
#include <cstddef>

namespace kr::host {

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

    LobbyMap lobbyMap(const content::MapEntry& map, std::uint32_t contentHash) {
        return {.hash = contentHash,
                .humanLocations = humanLocations(map),
                .blockTeams = map.texts.blockTeamSelection,
                .blockColors = map.texts.blockColorSelection};
    }

}
