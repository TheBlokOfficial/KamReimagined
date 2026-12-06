// houses.json "viewRowsAbove" (fog view extent of a house, ADR-0029 S11b, fog recon
// house-tree-vertex-visibility-map.md, in git history) recomputed from the Houses.rxx sprites: the sprite is
// drawn from y * 40 + pivotY, so it reaches floor(pivotY / 40) rows from the anchor row, and the rows above
// the footprint are the footprint's top row minus that, taken for the higher of the finished and the wooden
// picture. Opt-in: runs only when KR_KAM_REMAKE_DIR points at a KaM Remake installation.

#include <kr/data/house_dat.hpp>
#include <kr/data/house_footprint.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/market_look.hpp>
#include <kr/data/rxx_file.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <string>

namespace {

    namespace fs = std::filesystem;

    int floorDiv40(int value) {
        return value >= 0 ? value / 40 : -((-value + 39) / 40);
    }

    // Rows between the top of the higher sprite and the footprint's top row; the anchor row is 0.
    int rowsAbove(const kr::data::HouseTypeDefinition& type, const kr::data::RxxFile& houses,
                  std::int16_t stonePic, std::int16_t woodPic) {
        const int footprintTop = kr::data::footprintBounds(type, 0, 0).top;
        int spriteTop = 0;
        for (const std::int16_t pic : {stonePic, woodPic}) {
            REQUIRE(pic >= 0);
            REQUIRE(static_cast<std::size_t>(pic) < houses.sprites.size());
            spriteTop = std::min(spriteTop, floorDiv40(houses.sprites[static_cast<std::size_t>(pic)].pivotY));
        }
        return std::max(0, footprintTop - spriteTop);
    }

}

TEST_CASE("houses.json viewRowsAbove follows the Houses.rxx sprites", "[data][houses][kam-remake]") {
    const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
    if (dir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const fs::path kam(dir);
    const auto houses =
        kr::data::readRxx(kam / "data" / "Sprites" / "Houses.rxx", kr::data::RxxLayout::Standard);
    REQUIRE(houses.ok());
    const auto dat = kr::data::readHouseDat(kam / "data" / "defines" / "houses.dat");
    REQUIRE(dat.ok());
    const auto types = kr::data::readHouseTypes(KR_HOUSES_ASSETS_DIR "/houses.json");
    INFO(types.error.toString());
    REQUIRE(types.ok());
    const auto market = kr::data::readMarketLook(fs::path(KR_HOUSES_ASSETS_DIR) / "market.json");
    INFO(market.error.toString());
    REQUIRE(market.ok());

    std::string mismatches;
    std::size_t compared = 0;
    for (const auto& type : types.table.types) {
        kr::data::HouseDatRecord record;
        if (type.scriptId < kr::data::kHouseDatRecordCount) {
            REQUIRE(dat.file.records[type.scriptId]);
            record = *dat.file.records[type.scriptId];
        } else {
            record = market.look.asRecord(); // the marketplace has no houses.dat record
        }
        ++compared;
        const int want = rowsAbove(type, houses.file, record.stonePic, record.woodPic);
        if (want != type.viewRowsAbove) {
            mismatches += type.key + ": houses.json " + std::to_string(type.viewRowsAbove) + ", sprites " +
                          std::to_string(want) + "\n";
        }
    }
    INFO(mismatches);
    CHECK(compared == 29);
    CHECK(mismatches.empty());
}