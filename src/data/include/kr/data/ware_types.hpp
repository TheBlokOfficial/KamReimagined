#pragma once

#include <kr/data/color.hpp>
#include <kr/data/json.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace kr::data {

    // Ware types (assets_src/wares/wares.json): the 28 goods of KaM Remake's TKMWareType, wtTrunk..wtFish.
    //
    // File format:
    //   {"wares": [{"id": 0, "key": "trunk", "nameText": 30, "icon": 351},
    //              {"id": 10, "key": "bread", "nameText": 40, "icon": 361, "group": "food"}, ...]}
    // `id` is the ware saved in game state, so it never changes once given: ids are unique and cover 0..N-1,
    // in any file order. `nameText` is the index of the ware's name in the game texts, `icon` its GUI sprite.
    // `group` (optional) is "food" (what the inn serves) or "arms" (what the barracks accepts, horse
    // included). `foodRestore` (1..65535, food group only, required there) is the condition one meal of the
    // ware restores. `color` (optional, "#RRGGBB") is the ware's line in the results chart. KaM's
    // pseudo-wares for the UI (all, warfare, food) are not wares and have no entry.

    enum class WareGroup : std::uint8_t { None, Food, Arms };

    struct WareDefinition {
        std::uint8_t id = 0; // index into WareTable::types
        std::string key;     // snake_case, e.g. "iron_ore"
        std::uint16_t nameText = 0;
        std::uint16_t icon = 0;
        WareGroup group = WareGroup::None;
        std::uint16_t foodRestore = 0; // condition one meal gives; only for the food group
        Rgb8 color{255, 255, 255};     // the Resources chart's line, "#RRGGBB" in the file; white when absent
    };

    struct WareTable {
        std::vector<WareDefinition> types; // indexed by id

        // Id of the ware with this key; nullopt when there is none.
        [[nodiscard]] std::optional<std::size_t> idOfKey(std::string_view key) const noexcept;
    };

    struct WaresResult {
        WareTable table; // meaningful only when ok()
        JsonError error;

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    [[nodiscard]] WaresResult parseWares(std::string_view json);

    // Reads `path` from disk and parses it; the error's `file` is set to the path.
    [[nodiscard]] WaresResult readWares(const std::filesystem::path& path);

}
