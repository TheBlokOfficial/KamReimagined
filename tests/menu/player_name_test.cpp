#include <kr/menu/player_name.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <string>

using kr::menu::NameError;
using kr::menu::validatePlayerName;

TEST_CASE("player name validation", "[menu][name]") {
    const std::array<std::string, 4> reserved = {"Closed", "Open", "Classic AI Player",
                                                 " Advanced AI Player "};
    const auto check = [&](const std::string& name) { return validatePlayerName(name, reserved); };

    CHECK(check("NoName") == NameError::None);
    CHECK(check("1234567890123456") == NameError::None); // 16 characters
    CHECK(check("Two words") == NameError::None);

    CHECK(check("") == NameError::Blank);
    CHECK(check("   ") == NameError::Blank);
    CHECK(check(" Bob") == NameError::Blank);
    CHECK(check("Bob ") == NameError::Blank);

    CHECK(check("Closed") == NameError::Reserved);
    CHECK(check("Open") == NameError::Reserved);
    CHECK(check("Advanced AI Player") == NameError::Reserved); // reserved texts are trimmed
    CHECK(check("closed") == NameError::None);
    // Blank outranks reserved: the padded text is not the name.
    CHECK(check(" Closed ") == NameError::Blank);

    CHECK(check("12345678901234567") == NameError::TooLong);
    // Too long wins over illegal.
    CHECK(check("a|aaaaaaaaaaaaaaaa") == NameError::TooLong);

    CHECK(check("a|b") == NameError::Illegal);
    CHECK(check("a[$b") == NameError::Illegal);
    CHECK(check("a[]b") == NameError::Illegal);
    CHECK(check("a<$b") == NameError::Illegal);
    CHECK(check(std::string("a\xC8z")) == NameError::Illegal); // char 200
    CHECK(check("a\tb") == NameError::Illegal);
    CHECK(check("a[b") == NameError::None);
}
