#pragma once

#include <kr/data/color.hpp>
#include <kr/data/mission_script.hpp>

#include <cstdint>
#include <span>
#include <vector>

namespace kr::content {

    // The flag colour a map's .dat gives a location. The palette index is kept raw: resolving it needs
    // pal0.bbm, which the catalogue scan does not load (colour `palette[index & 0xFF]`, as the match does).
    struct LocationColor {
        enum class Kind : std::uint8_t {
            Default, // no command: the caller's default colour of the location
            Palette, // SET_MAP_COLOR: `paletteIndex` into pal0.bbm
            Rgb,     // SET_RGB_COLOR: `rgb` already resolved
        };
        Kind kind = Kind::Default;
        int paletteIndex = 0;
        data::Rgb8 rgb{};
    };

    struct LocationInfo {
        bool canBeHuman = false;
        bool canBeClassicAI = false;
        bool canBeAdvancedAI = false;
        LocationColor color;
    };

    // What the menu shows per location of a map, read from the command list of its .dat the way KaM Remake's
    // map info pass does (SET_CURR_PLAYER selects the target of the per-player commands).
    struct MapLocations {
        std::vector<LocationInfo> locations; // index = location, size = locCount
        int defaultHuman = 0;                // the last SET_HUMAN_PLAYER in range, else 0
        // allied[from][to] is true after SET_ALLIANCE `to` 1 under `from`; every other pair is an enemy.
        // A location is not listed against itself (false). Size locCount x locCount.
        std::vector<std::vector<bool>> allied;
    };

    // Commands naming a location outside 0..locCount-1 are ignored.
    [[nodiscard]] MapLocations readMapLocations(std::span<const data::MissionCommand> commands, int locCount);

}
