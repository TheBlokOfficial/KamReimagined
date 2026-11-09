#include <kr/data/house_dat.hpp>
#include <kr/data/rxx_file.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <set>

namespace {

    // The mask of a house body sprite orders the reveal: 255 - round(v / steps * 255) for v in 0..steps. Any
    // other value is team colour sharing the array (design economy-g2-build-ui.md C4).
    bool maskFitsSteps(const kr::data::RxxSprite& sprite, int steps) {
        std::set<int> values(sprite.mask.begin(), sprite.mask.end());
        if (!sprite.hasMask || static_cast<int>(values.size()) > steps + 1) {
            return false;
        }
        std::set<int> allowed;
        for (int v = 0; v <= steps; ++v) {
            allowed.insert(255 - static_cast<int>(std::nearbyint(static_cast<double>(v) / steps * 255)));
        }
        return std::ranges::all_of(values, [&](int value) { return allowed.contains(value); });
    }

}

TEST_CASE("house body sprites carry a pure build-reveal mask", "[data][houses][kam-remake]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const std::filesystem::path kam(kamDir);
    const auto houses =
        kr::data::readRxx(kam / "data" / "Sprites" / "Houses_a.rxx", kr::data::RxxLayout::Standard);
    REQUIRE(houses.ok());
    const auto dat = kr::data::readHouseDat(kam / "data" / "defines" / "houses.dat");
    REQUIRE(dat.ok());

    for (std::size_t i = 0; i < dat.file.records.size(); ++i) {
        const auto& record = dat.file.records[i];
        if (!record) {
            continue;
        }
        INFO("house record " << i);
        const std::int16_t slots[2] = {record->woodPic, record->stonePic};
        const int steps[2] = {record->woodPicSteps, record->stonePicSteps};
        for (int part = 0; part < 2; ++part) {
            INFO((part == 0 ? "wood" : "stone") << " slot " << slots[part] << " steps " << steps[part]);
            REQUIRE(slots[part] >= 0);
            REQUIRE(static_cast<std::size_t>(slots[part]) < houses.file.sprites.size());
            REQUIRE(steps[part] > 0);
            CHECK(maskFitsSteps(houses.file.sprites[static_cast<std::size_t>(slots[part])], steps[part]));
        }
    }
}
