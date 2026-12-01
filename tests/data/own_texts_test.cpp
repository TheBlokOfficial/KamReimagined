#include <kr/data/own_texts.hpp>

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <string>
#include <vector>

using namespace kr::data;

namespace {

    const std::vector<std::string> kPolishChain{"pol", "eng"};

}

TEST_CASE("own texts: one library per language of the chain", "[data][texts]") {
    const auto result = parseOwnTexts(
        R"({"10001": {"eng": "Full screen", "pol": "Pełny ekran"}, "10002": {"eng": "Only English"}})",
        kPolishChain);
    REQUIRE(result.ok());
    REQUIRE(result.libraries.size() == 2);
    REQUIRE(*result.libraries[0].find(10001) == "Pe\xC5\x82ny ekran");
    REQUIRE(result.libraries[0].find(10002) == nullptr); // a gap that the English library fills
    REQUIRE(*result.libraries[1].find(10002) == "Only English");
}

TEST_CASE("own texts: malformed files are errors, not exceptions", "[data][texts]") {
    for (const char* json : {"{", "[]", R"({"abc": {}})", R"({"5": {"eng": "x"}})", R"({"10001": "x"})",
                             R"({"10001": {"eng": 1}})"}) {
        INFO(json);
        const auto result = parseOwnTexts(json, kPolishChain);
        REQUIRE_FALSE(result.ok());
        REQUIRE_FALSE(result.error.message.empty());
    }
    for (const char* json : {R"({"10001": {"eng": "a"}, "10001": {"pol": "b"}})",
                             R"({"10001": {"eng": "a", "eng": "b"}})"}) {
        INFO(json);
        REQUIRE_FALSE(parseOwnTexts(json, kPolishChain).ok()); // repeated id or language
    }
    const auto missing = readOwnTexts("no/such/ui_texts.json", kPolishChain);
    REQUIRE_FALSE(missing.ok());
}

TEST_CASE("own texts: the shipped file has English for every constant", "[data][texts]") {
    const auto result = readOwnTexts(std::filesystem::path(KR_TEXTS_ASSETS_DIR) / "ui_texts.json", {"eng"});
    REQUIRE(result.ok());
    for (const std::uint32_t id :
         {kTextFullscreenBorderless, kTextReimagined, kTextSaveIncompatible, kTextSaveUnreadable}) {
        REQUIRE(result.libraries[0].find(id) != nullptr);
    }
}
