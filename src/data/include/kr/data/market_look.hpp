#pragma once

#include <kr/data/house_dat.hpp>
#include <kr/data/json.hpp>
#include <kr/data/market_ratios.hpp>

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

namespace kr::data {

    // How the marketplace looks (assets_src/houses/market.json): the numbers KaM Remake hard-codes because
    // the marketplace has no houses.dat record (sprites-houses.md §1, §3).
    //
    // File format:
    //   {"stonePic": 150, "woodPic": 151, "sight": 10,
    //    "buildSupply": {"timber": [[x, y] * 6], "stone": [[x, y] * 6]},
    //    "wareBase": 1724, "wareOffsetX": -93, "wareOffsetY": -88,
    //    "wares": [{"ware": "trunk", "off": 237, "count": 20}, ...]}
    // The pictures are 0-based Houses.rxx slots like houses.dat's. `wares` lists the 28 ware keys of
    // wares.json in its order; the ware's stack sprite is slot wareBase + off + min(n, count) - 1 for n >= 1
    // wares, `count` 0 meaning the ware has no stack sprites. Other members (e.g. "comment") are ignored.

    struct MarketWareLook {
        std::string key;
        std::int32_t off = 0;
        std::uint8_t count = 0; // stack sprites, 0..255
    };

    struct MarketLook {
        std::int16_t stonePic = 0;
        std::int16_t woodPic = 0;
        // Sight radius in tiles: the marketplace has no houses.dat record, so no sight there (Remake: 10).
        std::int16_t sight = 0;
        // [0] = timber, [1] = stone, as HouseDatRecord::buildSupply.
        std::array<std::array<HouseBuildSupplyOffset, kHouseBuildSupplyLevels>, 2> buildSupply{};
        std::int32_t wareBase = 0;
        std::int32_t wareOffsetX = 0;
        std::int32_t wareOffsetY = 0;
        std::array<MarketWareLook, kMarketWareCount> wares{}; // by ware id

        // Slot of the stack sprite of `n` wares of `ware`; -1 when n is 0 or the ware has no stack. The sum
        // cannot overflow (each part is at most 100000 + 255); the caller bounds it by its sprite table, as
        // the world sprite layer does.
        [[nodiscard]] std::int32_t wareSlot(std::size_t ware, std::uint32_t n) const noexcept {
            if (ware >= wares.size() || n == 0 || wares[ware].count == 0) {
                return -1;
            }
            return wareBase + wares[ware].off +
                   static_cast<std::int32_t>(n < wares[ware].count ? n : wares[ware].count) - 1;
        }

        // The record the world sprite layer draws the marketplace body and construction site from.
        [[nodiscard]] HouseDatRecord asRecord() const noexcept {
            HouseDatRecord record;
            record.stonePic = stonePic;
            record.woodPic = woodPic;
            record.buildSupply = buildSupply;
            return record;
        }
    };

    struct MarketLookResult {
        MarketLook look; // meaningful only when ok()
        JsonError error;
        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    [[nodiscard]] MarketLookResult parseMarketLook(std::string_view json);

    // Reads `path` from disk and parses it; the error's `file` is set to the path.
    [[nodiscard]] MarketLookResult readMarketLook(const std::filesystem::path& path);

}
