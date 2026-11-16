#pragma once

#include <kr/data/house_types.hpp>
#include <kr/data/json.hpp>
#include <kr/data/ware_types.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace kr::data {

    // The ware distribution table (assets_src/houses/ware_distribution.json, economy-g5-market-panel.md R1):
    // which (ware, house type) pairs a hand may ration, in the order of the distribution page, and the value
    // each starts with.
    //
    // File format:
    //   {"rows": [{"ware": "iron",                               // a wares.json key
    //              "slots": [{"house": "weapon_smithy", "default": 5}, ...]}, ...]}  // houses.json keys
    // At most kDistributionRows rows of 1..kDistributionSlots slots; a ware appears in one row, a house type
    // once per row, and every default is 0..kMaxDistribution. Other members (e.g. "comment") are ignored at
    // the root only.
    inline constexpr std::size_t kDistributionRows = 4;
    inline constexpr std::size_t kDistributionSlots = 4;
    // Also what every pair outside the table reads (the plain input cap).
    inline constexpr std::uint8_t kMaxDistribution = 5;

    struct DistributionSlot {
        std::string house;          // houses.json key
        std::uint8_t houseType = 0; // id, set by resolveWareDistribution
        std::uint8_t initial = 0;   // the value every hand starts with
    };

    struct DistributionRow {
        std::string ware;    // wares.json key
        std::uint8_t id = 0; // ware id, set by resolveWareDistribution
        std::vector<DistributionSlot> slots;
    };

    struct WareDistribution {
        std::vector<DistributionRow> rows; // page order
    };

    struct WareDistributionResult {
        WareDistribution table; // meaningful only when ok()
        JsonError error;
        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    [[nodiscard]] WareDistributionResult parseWareDistribution(std::string_view json);

    // Reads `path` from disk and parses it; the error's `file` is set to the path.
    [[nodiscard]] WareDistributionResult readWareDistribution(const std::filesystem::path& path);

    // Checks the keys against the other files and sets the ids: every ware is in `wares`, every house type
    // in `houses` and takes the row's ware among its `inputs`. Empty on success, else the first problem.
    [[nodiscard]] std::string resolveWareDistribution(WareDistribution& table, const WareTable& wares,
                                                      const HouseTypeTable& houses);

}
