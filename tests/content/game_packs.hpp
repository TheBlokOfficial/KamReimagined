#pragma once

#include <filesystem>
#include <system_error>

namespace kr::content::testing {

    // The runtime packs the build imports into the game's data dir (ADR-0035); empty when they were not built
    // (no KR_KAM_REMAKE_DIR at configure time), so the caller skips.
    inline std::filesystem::path gamePackDir() {
        const std::filesystem::path dir = std::filesystem::path(KR_GAME_DATA_DIR) / "packs";
        std::error_code error;
        return std::filesystem::is_regular_file(dir / "manifest.json", error) ? dir : std::filesystem::path();
    }

}
