#pragma once

#include <kr/data/color.hpp>
#include <kr/data/json.hpp>

#include <filesystem>
#include <string_view>
#include <vector>

namespace kr::data {

    // Default player flag colours (assets_src/players/player_colors.json): KaM Remake's
    // DEFAULT_PLAYERS_COLORS, indexed by player; a mission may override them (house-placement.md §6.5).
    //
    // File format: {"colors": ["#EB0000", "#F86C07", ...]}, at least one colour, each "#RRGGBB".

    struct PlayerColorsResult {
        std::vector<Rgb8> colors; // meaningful only when ok()
        JsonError error;

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    [[nodiscard]] PlayerColorsResult parsePlayerColors(std::string_view json);

    // Reads `path` from disk and parses it; the error's `file` is set to the path.
    [[nodiscard]] PlayerColorsResult readPlayerColors(const std::filesystem::path& path);

}
