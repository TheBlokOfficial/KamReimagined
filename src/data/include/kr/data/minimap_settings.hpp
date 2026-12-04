#pragma once

#include <kr/data/json.hpp>

#include <cstdint>
#include <filesystem>
#include <string_view>

namespace kr::data {

    // Minimap frame tuning (assets_src/ui/minimap.json, docs/design/minimap.md): the margin around the
    // explored tiles and the smallest frame, both in tiles. Tuned by the owner in game.
    //
    // File format: {"margin": 4, "minimumSize": 32}
    struct MinimapSettings {
        std::int32_t margin = 4;
        std::int32_t minimumSize = 32;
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
