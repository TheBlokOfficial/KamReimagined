#include <kr/data/locales_json.hpp>
#include <kr/data/own_texts.hpp>

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <string>
#include <tuple>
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
    for (const char* json :
         {R"({"10001": {"eng": "a"}, "10001": {"pol": "b"}})", R"({"10001": {"eng": "a", "eng": "b"}})"}) {
        INFO(json);
        REQUIRE_FALSE(parseOwnTexts(json, kPolishChain).ok()); // repeated id or language
    }
    const auto missing = readOwnTexts("no/such/ui_texts.json", kPolishChain);
    REQUIRE_FALSE(missing.ok());
}

TEST_CASE("game texts: a written library reads back, ids below the own base allowed with minId 0",
          "[data][texts]") {
    TextLibrary library;
    library.set(0, "zero");
    library.set(1604, "quote \" newline\n backslash \\ pipe | Pe\xC5\x82ny");
    library.set(7, ""); // absent, left out
    const std::string json = writeOwnTexts("pol", library);

    const auto result = parseOwnTexts(json, {"pol"}, 0);
    REQUIRE(result.ok());
    REQUIRE(result.libraries.size() == 1);
    CHECK(*result.libraries[0].find(0) == "zero");
    CHECK(*result.libraries[0].find(1604) == *library.find(1604));
    CHECK(result.libraries[0].find(7) == nullptr);
    CHECK_FALSE(parseOwnTexts(json, {"pol"}).ok()); // the own-texts file still starts at 10000
}

TEST_CASE("locales.json: a written list reads back, a bad one is an error", "[data][texts]") {
    LocaleList list;
    list.locales.push_back({"eng", "English", 1252, false, 0, "", "Remake team"});
    list.locales.push_back({"rus", "Russian", 1251, true, 7, "eng", ""});
    const auto result = parseLocalesJson(writeLocalesJson(list));
    REQUIRE(result.ok());
    REQUIRE(result.list.locales.size() == 2);
    for (std::size_t i = 0; i < 2; ++i) {
        const LocaleInfo& a = result.list.locales[i];
        const LocaleInfo& b = list.locales[i];
        CHECK(std::tie(a.code, a.title, a.codepage, a.needsFullFonts, a.flagSpriteId, a.fallbackCode,
                       a.translatorCredit) == std::tie(b.code, b.title, b.codepage, b.needsFullFonts,
                                                       b.flagSpriteId, b.fallbackCode, b.translatorCredit));
    }
    for (const char* json : {R"({"format": 2, "locales": []})",
                             R"({"format": 1, "locales": [{"code": "en"}]})", R"({"format": 1})", "[]"}) {
        INFO(json);
        CHECK_FALSE(parseLocalesJson(json).ok());
    }
    CHECK_FALSE(readLocalesJson("no/such/locales.json").ok());
}

TEST_CASE("own texts: the shipped file has English for every constant", "[data][texts]") {
    const auto result = readOwnTexts(std::filesystem::path(KR_TEXTS_ASSETS_DIR) / "ui_texts.json", {"eng"});
    REQUIRE(result.ok());
    for (const std::uint32_t id :
         {kTextFullscreenBorderless, kTextReimagined, kTextSaveIncompatible, kTextSaveUnreadable}) {
        REQUIRE(result.libraries[0].find(id) != nullptr);
    }
}

TEST_CASE("own texts: the shipped file has every text in English and Polish", "[data][texts]") {
    const auto path = std::filesystem::path(KR_TEXTS_ASSETS_DIR) / "ui_texts.json";
    const auto english = readOwnTexts(path, {"eng"});
    const auto polish = readOwnTexts(path, {"pol"});
    REQUIRE(english.ok());
    REQUIRE(polish.ok());
    const TextLibrary& eng = english.libraries[0];
    const TextLibrary& pol = polish.libraries[0];
    CHECK(eng.idCount() == pol.idCount());
    for (std::uint32_t id = 0; id < eng.idCount(); ++id) {
        INFO(id);
        CHECK((eng.find(id) != nullptr) == (pol.find(id) != nullptr));
    }
}
