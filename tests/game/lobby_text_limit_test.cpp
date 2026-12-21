#include <kr/menu/lobby_chat.hpp>
#include <kr/net/message.hpp>

#include <catch2/catch_test_macros.hpp>

// The chat and password edits are the only way a player's text reaches the wire; a longer line would be
// refused by the host's decoder with no feedback.
TEST_CASE("the lobby edits hold no more than a lobby message carries", "[game][lobby]") {
    STATIC_REQUIRE(kr::menu::kMaxLobbyEditChars <= kr::net::kMaxLobbyText);
}
