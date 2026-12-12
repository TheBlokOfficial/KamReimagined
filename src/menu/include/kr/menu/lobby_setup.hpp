#pragma once

#include <kr/content/map_catalog.hpp>

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace kr::menu {

    // The items of the lobby's map type radio, in order.
    enum class LobbyMapType : int { Building, Fighting, Coop, Special, Random, Saved };
    inline constexpr int kLobbyMapTypeCount = 6;

    // The most human players a multiplayer map counts (the lobby has twelve player seats).
    inline constexpr int kLobbyMaxHumans = 12;

    // What the host has chosen in the Setup panel. A UI model: the match takes its settings from it later.
    struct LobbySetup {
        int mapType = 0;   // the radio index, a LobbyMapType
        int mapIndex = -1; // index into the multiplayer catalogue, -1 none
        // "Location N" for each location of the chosen map a human can play, in location order; empty without
        // a map.
        std::vector<std::string> locationNames;
    };

    // Whether the lobby lists `entry` under `type` (Remake's filter): Building is not fight, not coop and not
    // special; Fighting is fight, not coop, not special; Coop is coop; Special is special. Random and Saved
    // list no catalogue map.
    [[nodiscard]] bool mapMatchesType(const content::MapEntry& entry, int type);

    // The locations a human can play, at most kLobbyMaxHumans.
    [[nodiscard]] int humanLocationCount(const content::MapEntry& entry);

    // Natural order of names: ASCII letters compare case-insensitively and a run of digits by its number, so
    // "Map 2" comes before "Map 10". Names equal in that order are ordered by their exact text, so the order
    // is total.
    [[nodiscard]] bool naturalLess(std::string_view a, std::string_view b);

    // The list columns the header can sort by.
    enum class LobbySortColumn : int { Favourite, Name, Humans, Size };

    // The indices into `maps` that pass the filter of `type`, sorted by `column` (Favourite sorts as Name),
    // ascending or descending. Maps equal in the column keep the natural A-Z order of their names.
    [[nodiscard]] std::vector<int> lobbyMapOrder(std::span<const content::MapEntry> maps, int type,
                                                 int column, bool descending);

}
