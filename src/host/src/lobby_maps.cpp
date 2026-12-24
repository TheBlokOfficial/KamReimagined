#include <kr/content/map_bundle.hpp>
#include <kr/content/match_assembly.hpp>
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

    const content::MapEntry* findLobbyMap(std::span<const content::MapEntry> maps, std::string_view key,
                                          std::uint32_t hash) {
        if (key.empty()) {
            return nullptr;
        }
        const content::MapEntry* downloaded = findLobbyMap(maps, content::downloadedMapName(key, hash));
        return downloaded != nullptr ? downloaded : findLobbyMap(maps, key);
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

    std::vector<std::uint8_t> takenColors(const content::MapEntry& map,
                                          const content::ImportData& importData) {
        const auto defaults = content::defaultPlayerColors(importData);
        std::vector<std::uint8_t> result;
        for (std::uint8_t number = 1; number <= content::kMpColorCount; ++number) {
            const data::Rgb8 color = *content::mpColor(number);
            const std::span<const data::Rgb8> choice{&color, 1};
            if (content::selectableColors(map.locations, choice, defaults, importData.palette).empty()) {
                result.push_back(number);
            }
        }
        return result;
    }

    LobbyMap lobbyMap(const content::MapEntry& map, std::uint32_t contentHash,
                      const content::ImportData* importData) {
        return {.hash = contentHash,
                .humanLocations = humanLocations(map),
                .blockTeams = map.texts.blockTeamSelection,
                .blockColors = map.texts.blockColorSelection,
                .fog = map.texts.fog,
                .takenColors =
                    importData != nullptr ? takenColors(map, *importData) : std::vector<std::uint8_t>{}};
    }

    std::optional<content::MatchRequest> lobbyMatchRequest(const net::MatchStart& start, net::PeerId self,
                                                           std::span<const content::MapEntry> maps,
                                                           const MapHashLookup& mapHash) {
        const content::MapEntry* map = findLobbyMap(maps, start.mapKey, start.mapHash);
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
