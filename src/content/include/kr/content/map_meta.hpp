#pragma once

#include <cstdint>
#include <string>
#include <vector>

// What a map of the project's own format says about itself apart from its content.
namespace kr::content {

    // Who may take a location. Its flag colour, camera and computer player settings are in the map itself
    // (OriginalMap::playerColors, centerScreens, aiSetups), its relations in OriginalMap::alliances.
    struct MapLocationSetup {
        bool human = false;
        bool classicAi = false;
        bool advancedAi = false;

        friend bool operator==(const MapLocationSetup&, const MapLocationSetup&) = default;
    };

    // Texts are UTF-8 without control characters other than line breaks.
    struct MapMeta {
        std::string title;       // at most 200 bytes
        std::string description; // at most 4000 bytes
        std::string author;      // at most 200 bytes
        bool playableAsSp = false;
        bool special = false;
        bool coop = false;
        bool blockTeams = false;  // the lobby does not let players choose teams
        bool blockColors = false; // the player cannot choose a colour
        bool blockFullMapPreview = false;
        std::vector<MapLocationSetup> locations; // index = location (player number), at most kMaxPlayers
        std::uint8_t defaultHuman = 0;           // below the location count; 0 without locations

        friend bool operator==(const MapMeta&, const MapMeta&) = default;
    };

}
