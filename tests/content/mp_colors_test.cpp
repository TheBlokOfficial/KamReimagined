#include <kr/content/mp_colors.hpp>
#include <kr/data/own_texts.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <filesystem>
#include <set>
#include <string>

using namespace kr;

// A colour without a name shows an empty hint, which only hovering that one swatch would reveal.
TEST_CASE("player colours: each has its own name in every language", "[content][texts]") {
    const auto path = std::filesystem::path(KR_ASSETS_DIR) / "texts" / "ui_texts.json";
    for (const char* language : {"eng", "pol"}) {
        const auto result = data::readOwnTexts(path, {language});
        REQUIRE(result.ok());
        std::set<std::string> names;
        for (std::uint32_t i = 0; i < content::kMpColorCount; ++i) {
            INFO(language << " " << i);
            const auto name = result.libraries[0].find(data::kTextColorNameBase + i);
            REQUIRE(name != nullptr);
            CHECK(names.insert(*name).second);
        }
    }
}
