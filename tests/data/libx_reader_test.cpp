#include <kr/data/libx_file.hpp>
#include <kr/data/localized_texts.hpp>

#include <catch2/catch_test_macros.hpp>

#include <string>

using kr::data::languageChain;
using kr::data::LocalizedTexts;
using kr::data::parseLibx;
using kr::data::parseLocales;
using kr::data::readLibx;
using kr::data::TextFileError;
using kr::data::TextLibrary;

namespace {

    constexpr const char* kLocales =
        "\n//Code, Title, Codepage, FullFonts, FlagSpriteID, Fallback Locale, TranslatorCredit\n"
        "\n"
        "cze,    Czech,   1250, 0, 49, svk, Jolinar_CZ, Milan\n"
        "eng,    English, 1252, 0, 45, ,\n"
        "chn,    Chinese, 1252, 1, 69, ,   Team\n"
        "svk,    Slovak,  1250, 0, 50, cze, Somebody\n"
        "pol,    Polish,  1250, 0, 47, ,    Tiank\n"
        "broken, only, three\n";

}

TEST_CASE("parseLibx reads id:text lines", "[data][libx]") {
    const std::string source = "\xEF\xBB\xBF"
                               "0:Zero\r\n"
                               "  1 :Wiodace spacje przed id\n"
                               "2: spacja zostaje ::dwukropek\r"
                               "\n\n"
                               "bez dwukropka\n"
                               "abc:nie liczba\n"
                               "3:Jeden\\nDwa\\Ntrzy\\\\cztery\n"
                               "5:pierwsza\n"
                               "5:druga\n"
                               "6:\n"
                               "9:Select|group\n";
    const TextLibrary library = parseLibx(source);

    REQUIRE(library.find(0) != nullptr);
    CHECK(*library.find(0) == "Zero");
    CHECK(*library.find(1) == "Wiodace spacje przed id");
    CHECK(*library.find(2) == " spacja zostaje ::dwukropek");
    CHECK(*library.find(3) == "Jeden\nDwa\ntrzy\\cztery");
    CHECK(*library.find(5) == "druga");
    CHECK(library.find(4) == nullptr);
    CHECK(library.find(6) == nullptr); // empty text counts as absent
    CHECK(*library.find(9) == "Select|group");
    CHECK(library.find(10) == nullptr);
    CHECK(library.find(100000) == nullptr);
}

TEST_CASE("parseLibx ignores ids beyond the Word range", "[data][libx]") {
    const TextLibrary library = parseLibx("70000:za duzo\n7:ok\n");
    CHECK(library.find(70000) == nullptr);
    CHECK(library.idCount() == 8);
}

TEST_CASE("parseLocales reads the seven fields and skips junk lines", "[data][libx]") {
    const auto list = parseLocales(kLocales);
    REQUIRE(list.locales.size() == 5);

    const auto* cze = list.find("cze");
    REQUIRE(cze != nullptr);
    CHECK(cze->title == "Czech");
    CHECK(cze->codepage == 1250);
    CHECK_FALSE(cze->needsFullFonts);
    CHECK(cze->flagSpriteId == 49);
    CHECK(cze->fallbackCode == "svk");
    CHECK(cze->translatorCredit == "Jolinar_CZ, Milan");

    CHECK(list.find("eng")->fallbackCode.empty());
    CHECK(list.find("chn")->needsFullFonts);
    CHECK(list.find("broken") == nullptr);
    CHECK(list.find("vie") == nullptr);
}

TEST_CASE("parseLocales skips lines whose codes are not three lower-case letters", "[data][libx]") {
    const auto list = parseLocales("../a, Path,   1250, 0, 1, ,    X\n"
                                   "PL,  Upper,  1250, 0, 2, ,    X\n"
                                   "abcd, Long,  1250, 0, 3, ,    X\n"
                                   "ab1, Digit,  1250, 0, 4, ,    X\n"
                                   "pol, BadFb,  1250, 0, 5, ../x, X\n"
                                   "cze, Czech,  1250, 0, 6, svk, X\n"
                                   "eng, English, 1252, 0, 7, ,   X\n");
    REQUIRE(list.locales.size() == 2);
    CHECK(list.locales[0].code == "cze");
    CHECK(list.locales[1].code == "eng");
}

TEST_CASE("languageChain is language, its fallback, English", "[data][libx]") {
    const auto list = parseLocales(kLocales);
    CHECK(languageChain(list, "pol") == std::vector<std::string>{"pol", "eng"});
    CHECK(languageChain(list, "cze") == std::vector<std::string>{"cze", "svk", "eng"});
    CHECK(languageChain(list, "eng") == std::vector<std::string>{"eng"});
    CHECK(languageChain(list, "xxx").empty());
}

TEST_CASE("languageChain leaves out a fallback or English missing from locales.txt", "[data][libx]") {
    const auto list = parseLocales("cze, Czech, 1250, 0, 49, svk, A\n"
                                   "pol, Polish, 1250, 0, 47, , B\n");
    CHECK(languageChain(list, "cze") == std::vector<std::string>{"cze"});
    CHECK(languageChain(list, "pol") == std::vector<std::string>{"pol"});
}

TEST_CASE("LocalizedTexts falls through the chain and ends with the visible error text", "[data][libx]") {
    LocalizedTexts texts(
        {parseLibx("1:pierwszy\n2:\n"), parseLibx("2:drugi\n3:trzeci\n"), parseLibx("1:first\n4:czwarty\n")});

    CHECK(texts.text(1) == "pierwszy");
    CHECK(texts.text(2) == "drugi"); // empty in the chosen language
    CHECK(texts.text(3) == "trzeci");
    CHECK(texts.text(4) == "czwarty");
    CHECK(texts.text(5) == "~~~String 5 out of range!~~~");
    CHECK(texts.find(5) == nullptr);
}

TEST_CASE("readLibx reports a missing file", "[data][libx]") {
    CHECK(readLibx("does/not/exist.libx").error == TextFileError::CannotReadFile);
}
