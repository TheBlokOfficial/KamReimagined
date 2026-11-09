#pragma once

#include <kr/data/house_types.hpp>
#include <kr/data/json.hpp>

#include <cstdint>
#include <filesystem>
#include <string_view>
#include <vector>

namespace kr::data {

    // The order of the houses in the build tab of the side panel (assets_src/houses/build_menu.json): the
    // original's own grid order, which is not the houses.json order.
    //
    // File format:
    //   {"houses": ["school", "inn", "quarry", ...]}
    // The entries are house keys of houses.json, each at most once; a house left out has no button.

    struct BuildMenu {
        std::vector<std::uint8_t> houses; // house type ids, in grid order (row by row)
    };

    struct BuildMenuResult {
        BuildMenu menu; // meaningful only when ok()
        JsonError error;

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    // Resolves the keys against `types`; an unknown or repeated key is an error.
    [[nodiscard]] BuildMenuResult parseBuildMenu(std::string_view json, const HouseTypeTable& types);

    // Reads `path` from disk and parses it; the error's `file` is set to the path.
    [[nodiscard]] BuildMenuResult readBuildMenu(const std::filesystem::path& path,
                                                const HouseTypeTable& types);

}
