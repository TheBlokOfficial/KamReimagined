#include <kr/content/mp_colors.hpp>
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
                .blockColors = map.texts.blockColorSelection,
                .fog = map.texts.fog};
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
            const std::optional<data::Rgb8> color = content::mpColor(slot.color);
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

}
