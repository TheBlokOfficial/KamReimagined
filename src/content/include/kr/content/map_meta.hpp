#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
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

    inline constexpr std::size_t kMaxMapTitleBytes = 200; // of the title and of the author
    inline constexpr std::size_t kMaxMapDescriptionBytes = 4'000;

    // Any bytes as a text a map may hold: a tab or other control character becomes a space, a carriage
    // return is dropped, a byte that is no UTF-8 becomes '?', and the result is cut to at most `maxBytes`
    // bytes between two characters.
    [[nodiscard]] std::string toMapText(std::string_view text, std::size_t maxBytes);

    // What a map says about the fog of war of a match on it.
    struct MapFog {
        bool dynamic = true; // the default: dynamic fog, else classic
        bool locked = false; // the player and the lobby's host cannot change it

        friend bool operator==(const MapFog&, const MapFog&) = default;
    };

    // Texts are UTF-8 without control characters other than line breaks.
    struct MapMeta {
        std::string title;       // at most kMaxMapTitleBytes
        std::string description; // at most kMaxMapDescriptionBytes
        std::string author;      // at most kMaxMapTitleBytes
        bool playableAsSp = false;
        bool special = false;
        bool coop = false;
        bool blockTeams = false;  // the lobby does not let players choose teams
        bool blockColors = false; // the player cannot choose a colour
        bool blockFullMapPreview = false;
        std::vector<MapLocationSetup> locations; // index = location (player number), at most kMaxPlayers
        std::uint8_t defaultHuman = 0;           // below the location count; 0 without locations
        std::optional<MapFog> fog{};             // empty: the map says nothing

        friend bool operator==(const MapMeta&, const MapMeta&) = default;
    };

}
