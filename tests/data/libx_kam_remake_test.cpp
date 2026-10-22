// Real KaM Remake texts. Runs only when KR_KAM_REMAKE_DIR points at a KaM Remake installation
// (e.g. KR_KAM_REMAKE_DIR="D:\Games\KaM Remake"); otherwise the tests are skipped.
// Text ids: docs/research/kam-remake/gui-texts.md (Q3: unit name = 58 + unit id).

#include <kr/data/libx_file.hpp>
#include <kr/data/localized_texts.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <string>

namespace fs = std::filesystem;

using kr::data::loadLocalizedTexts;
using kr::data::readLocales;

namespace {

    constexpr std::uint32_t kUnitNameBase = 58;
    constexpr std::uint32_t kSerfUnitId = 0;

}

TEST_CASE("KaM Remake text libraries load and give unit names", "[data][libx][kam-remake]") {
    const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
    if (dir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR not set");
    }
    const fs::path dataDir = fs::path(dir) / "data";

    const auto locales = readLocales(dataDir / "locales.txt");
    REQUIRE(locales.ok());
    REQUIRE(locales.list.find("pol") != nullptr);
    REQUIRE(locales.list.find("eng") != nullptr);

    for (const char* code : {"pol", "eng"}) {
        INFO("language " << code);
        const auto result = loadLocalizedTexts(dataDir, code);
        REQUIRE(result.ok());
        const std::string* name = result.texts.find(kUnitNameBase + kSerfUnitId);
        REQUIRE(name != nullptr);
        CHECK_FALSE(name->empty());
    }
}
