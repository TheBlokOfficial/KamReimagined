#include <kr/menu/server_windows.hpp>

#include <catch2/catch_test_macros.hpp>

using kr::menu::portFieldText;
using kr::menu::roomFromText;

TEST_CASE("the port field falls back to the default port", "[menu][server]") {
    CHECK(portFieldText("") == "56789");
    CHECK(portFieldText(" 80 ") == "80");
    CHECK(portFieldText("0") == "56789");
    CHECK(portFieldText("65536") == "56789");
    CHECK(portFieldText("abc") == "56789");
    CHECK(portFieldText("56789") == "56789");
}

TEST_CASE("the room field gives -1 for no usable number", "[menu][server]") {
    CHECK(roomFromText("") == -1);
    CHECK(roomFromText("abc") == -1);
    CHECK(roomFromText("99999999999999999999") == -1);
    CHECK(roomFromText("0") == 0);
    CHECK(roomFromText(" 12 ") == 12);
}
