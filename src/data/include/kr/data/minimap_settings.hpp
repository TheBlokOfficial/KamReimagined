#pragma once

#include <kr/data/color.hpp>
#include <kr/data/json.hpp>

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace kr::data {

    // Minimap frame tuning (assets_src/ui/minimap.json, docs/design/minimap.md): the margin around the
    // explored tiles and the smallest frame, both in tiles. Tuned by the owner in game.
    //
    // The objects' colours: the road, and each animal by its unit key (units.json), "#RRGGBB". Remake's
    // animal table is $BBGGRR; the file holds plain RGB.
    //
    // File format: {"margin": 4, "minimumSize": 32, "roadColor": "#C8B48C", "animalColors": {"wolf":
    // "#B0B0B0"}}
    struct MinimapAnimalColor {
        std::string key;
        Rgb8 color;
    };
    struct MinimapSettings {
        std::int32_t margin = 4;
        std::int32_t minimumSize = 32;
        Rgb8 roadColor{200, 180, 140};
        std::vector<MinimapAnimalColor> animalColors;
    };

    struct MinimapSettingsResult {
        MinimapSettings settings; // meaningful only when ok()
        JsonError error;

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    [[nodiscard]] MinimapSettingsResult parseMinimapSettings(std::string_view json);

    // Reads `path` from disk and parses it; the error's `file` is set to the path.
    [[nodiscard]] MinimapSettingsResult readMinimapSettings(const std::filesystem::path& path);

}
