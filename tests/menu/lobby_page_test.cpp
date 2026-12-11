#include <kr/menu/lobby_page.hpp>

#include <catch2/catch_test_macros.hpp>

using kr::menu::LobbyRoom;
using kr::menu::lobbyTitle;

TEST_CASE("The lobby title joins name, room number and address as Remake does", "[menu][lobby]") {
    LobbyRoom room{.serverName = "KaM Server",
                   .roomIndex = 0,
                   .address = "1.2.3.4",
                   .port = 56789,
                   .description = {},
                   .password = {}};
    CHECK(lobbyTitle(room) == "KaM Server #1  1.2.3.4 : 56789");
    room.roomIndex = 4;
    CHECK(lobbyTitle(room) == "KaM Server #5  1.2.3.4 : 56789");
}
