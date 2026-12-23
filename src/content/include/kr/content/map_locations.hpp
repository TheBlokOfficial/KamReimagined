#pragma once

#include <kr/data/color.hpp>
#include <kr/data/mission_script.hpp>
#include <kr/data/palette.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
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

    // The colours of `palette` that stay selectable next to `fixedColors` (the flag colours of the locations
    // only an AI plays): those closer than 0.15 to one of them (Euclidean over RGB scaled to 0..1, as
    // Remake's IsColorCloseToColors) are dropped. Keeps the palette's order.
    [[nodiscard]] std::vector<data::Rgb8> colorsAwayFrom(std::span<const data::Rgb8> palette,
                                                         std::span<const data::Rgb8> fixedColors);

    // A location's flag colour: its .dat colour, else the default of its index `loc` (black past the end of
    // `defaults`). A palette index is resolved through `palette` when there is one.
    [[nodiscard]] data::Rgb8 locationColor(const LocationColor& color, std::size_t loc,
                                           std::span<const data::Rgb8> defaults,
                                           const std::optional<data::Palette>& palette);

    // The colours of `choices` a player may take on `map`, in their order: all but those colorsAwayFrom drops
    // for the flag colours (locationColor with `defaults` and `palette`) of the locations only an AI plays.
    [[nodiscard]] std::vector<data::Rgb8> selectableColors(const MapLocations& map,
                                                           std::span<const data::Rgb8> choices,
                                                           std::span<const data::Rgb8> defaults,
                                                           const std::optional<data::Palette>& palette);

    // The number of locations a .dat declares: its first SET_MAX_PLAYER, clamped to 0..sim::kMaxPlayers;
    // 0 without one. Maps are downloaded files, so the script's own number sizes nothing unclamped.
    [[nodiscard]] int declaredPlayerCount(std::span<const data::MissionCommand> commands);

    // Commands naming a location outside 0..locCount-1 are ignored.
    [[nodiscard]] MapLocations readMapLocations(std::span<const data::MissionCommand> commands, int locCount);

}
