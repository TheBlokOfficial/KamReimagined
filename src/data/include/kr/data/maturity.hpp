#pragma once

#include <kr/data/json.hpp>

#include <cstdint>
#include <filesystem>
#include <string_view>

namespace kr::data {

    // Maturity of the game's areas (ADR-0033 point 4, assets_src/ui/maturity.json). In player mode an area
    // that is not open is greyed out in the menus; developer mode opens everything. Opening an area is a
    // deliberate edit of the file plus a changelog line.
    //
    // File format: {"areas": {"singleMissions": "open", "loadGame": "inProgress", ...}}; a level is "open"
    // or "inProgress", a missing area counts as in progress. `skirmish` is reserved: no menu entry yet.
    enum class MaturityLevel : std::uint8_t { InProgress, Open };

    struct MaturityTable {
        MaturityLevel singleMissions = MaturityLevel::InProgress;
        MaturityLevel loadGame = MaturityLevel::InProgress;
        MaturityLevel campaigns = MaturityLevel::InProgress;
        MaturityLevel multiplayer = MaturityLevel::InProgress;
        MaturityLevel skirmish = MaturityLevel::InProgress;
    };

    // What the menus may offer: the table seen through the mode.
    struct AreaAccess {
        bool singleMissions = true;
        bool loadGame = true;
        bool campaigns = true;
        bool multiplayer = true;
        bool skirmish = true;

        // The main menu's Single Player entry leads to the three areas behind it.
        [[nodiscard]] bool anySinglePlayer() const noexcept {
            return singleMissions || loadGame || campaigns;
        }
    };

    [[nodiscard]] AreaAccess areaAccess(const MaturityTable& table, bool playerMode) noexcept;

    struct MaturityResult {
        MaturityTable table; // meaningful only when ok()
        JsonError error;

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    [[nodiscard]] MaturityResult parseMaturity(std::string_view json);

    // Reads `path` from disk and parses it; the error's `file` is set to the path.
    [[nodiscard]] MaturityResult readMaturity(const std::filesystem::path& path);

}
