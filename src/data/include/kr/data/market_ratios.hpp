#pragma once

#include <kr/data/json.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace kr::data {

    // Market trade ratios (assets_src/wares/market_ratios.json), written by tools/market_ratios, which
    // reproduces Remake's price formula offline: the game never sees a price.
    //
    // File format:
    //   {"wares": ["trunk", "stone", ...],              // the 28 ware keys, the order of wares.json
    //    "ratios": [[[1,1], [3,1], ...], ...],           // ratios[from][to] = [ratioFrom, ratioTo]
    //    "nearTies": [["stone", "timber"], ...]}         // informational, pairs by ware key
    // `ratioFrom` wares are consumed and `ratioTo` produced per trade; both are 1..255 and one of each pair
    // is 1. The diagonal (same ware) is 1/1. Other members (e.g. "comment") are ignored.
    inline constexpr std::size_t kMarketWareCount = 28;

    struct MarketRatio {
        std::uint8_t from = 1; // wares consumed per trade
        std::uint8_t to = 1;   // wares produced per trade
    };

    struct MarketRatios {
        std::vector<std::string> wareKeys; // row and column order
        std::array<std::array<MarketRatio, kMarketWareCount>, kMarketWareCount> ratios{};
        std::vector<std::pair<std::uint8_t, std::uint8_t>> nearTies; // ware ids (from, to), informational

        [[nodiscard]] const MarketRatio& ratio(std::size_t from, std::size_t to) const noexcept {
            return ratios[from][to];
        }
    };

    struct MarketRatiosResult {
        MarketRatios table; // meaningful only when ok()
        JsonError error;
        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    [[nodiscard]] MarketRatiosResult parseMarketRatios(std::string_view json);

    // Reads `path` from disk and parses it; the error's `file` is set to the path.
    [[nodiscard]] MarketRatiosResult readMarketRatios(const std::filesystem::path& path);

}
