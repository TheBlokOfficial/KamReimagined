#pragma once

#include <kr/content/map_catalog.hpp>
#include <kr/menu/lobby_players.hpp>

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
        int mapType = 0;      // the radio index, a LobbyMapType
        int mapIndex = -1;    // index into the multiplayer catalogue, -1 none
        std::string saveName; // authoritative save selection, empty in map mode
        // For each location of the chosen map a human can play, in location order: its 1-based number and its
        // name "Location N"; empty without a map.
        std::vector<int> locationNumbers;
        std::vector<std::string> locationNames;

        // Match options. The speed bars hold 0..kLobbySpeedSteps, the multiplier is 1 + step / 10. The game
        // has no peacetime, so the peacetime stays 0 and its speed bar is unused.
        int peacetime = 0;      // minutes
        int speedPt = 0;        // game speed step during peacetime
        int speedAfterPt = 0;   // game speed step of the match
        bool dynamicFog = true; // the match's fog of war: dynamic, else classic
    };

    inline constexpr int kLobbySpeedSteps = 15;

    // The text of a speed bar's thumb for `step`: "x1.0" for step 0 up to "x2.5".
    [[nodiscard]] std::string lobbySpeedText(int step);

    // Whether the host's Start button is enabled: in map mode with a map chosen, every human (spectators
    // too) must be ready and have the map, and at least one slot must hold a player or an AI. With only
    // spectators the map must have a location only an AI can take. In save mode there must be a human and
    // every human must be ready, have the map and sit on a saved hand; untaken saved hands do not matter.
    [[nodiscard]] bool canStartMatch(const LobbyPlayers& players, const content::MapEntry* map);

    // Whether the lobby lists `entry` under `type` (Remake's filter): Building is not fight, not coop and not
    // special; Fighting is fight, not coop, not special; Coop is coop; Special is special. Random and Saved
    // list no catalogue map.
    [[nodiscard]] bool mapMatchesType(const content::MapEntry& entry, int type);

    // The radio item and catalogue index that show the map named `name`: the item `currentType` when it
    // lists the map, else the first item that does. A name that is empty or not in `maps` gives index -1
    // and keeps `currentType`.
    struct LobbyMapChoice {
        int mapType = 0;
        int mapIndex = -1;
    };
    [[nodiscard]] LobbyMapChoice lobbyMapChoice(std::span<const content::MapEntry> maps,
                                                std::string_view name, int currentType);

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
