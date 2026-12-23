#include <kr/menu/save_name.hpp>

#include <catch2/catch_test_macros.hpp>

using kr::menu::isValidSaveName;

TEST_CASE("A plain save name is valid", "[menu][save]") {
    CHECK(isValidSaveName("My game 2"));
    CHECK(isValidSaveName("a.b"));
    CHECK(isValidSaveName("autosaves"));
    CHECK(isValidSaveName("autosave1"));
    CHECK(isValidSaveName("console"));
}

TEST_CASE("Empty names and names with edge spaces or a trailing dot are refused", "[menu][save]") {
    CHECK_FALSE(isValidSaveName(""));
    CHECK_FALSE(isValidSaveName(" a"));
    CHECK_FALSE(isValidSaveName("a "));
    CHECK_FALSE(isValidSaveName("a."));
}

TEST_CASE("Forbidden, control and degree characters are refused", "[menu][save]") {
    for (const char c : {'<', '>', '|', '"', '\\', '/', ':', '*', '?', '\t', '\x01', '\x7F'}) {
        CHECK_FALSE(isValidSaveName(std::string("a") + c + "b"));
    }
    CHECK_FALSE(isValidSaveName("a\xC2\xB0"
                                "b"));
    CHECK(isValidSaveName("\xD0\xB0")); // Cyrillic a, which ends in the degree sign's second byte
}

TEST_CASE("Windows device names and autosave stems are reserved", "[menu][save]") {
    for (const char* name : {"CON", "con", "Prn", "AUX", "nul", "COM1", "com9", "LPT5", "con.x"}) {
        CHECK_FALSE(isValidSaveName(name));
    }
    CHECK(isValidSaveName("COM0"));
    CHECK(isValidSaveName("COM10"));
    for (const char* name : {"autosave", "AutoSave", "autosave01", "autosave99"}) {
        CHECK_FALSE(isValidSaveName(name));
    }
}
