#include <kr/menu/server_list_page.hpp>
#include <kr/menu/server_port.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

using kr::menu::GameState;
using kr::menu::ServerRoom;
using kr::menu::ServerType;

namespace {

    ServerRoom room(std::string name, ServerType type = ServerType::Client, int ping = 0, int players = 0,
                    GameState state = GameState::Lobby, bool locked = false) {
        ServerRoom r;
        r.name = std::move(name);
        r.type = type;
        r.ping = ping;
        r.playerCount = players;
        r.state = state;
        r.locked = locked;
        return r;
    }

}

TEST_CASE("A port is read from a field, empty or invalid text gives none", "[menu][server]") {
    using kr::menu::parsePort;
    CHECK(parsePort("56789") == 56789);
    CHECK(parsePort(" 80 ") == 80);
    CHECK(parsePort("65535") == 65535);
    CHECK(parsePort("1") == 1);
    CHECK_FALSE(parsePort("").has_value());
    CHECK_FALSE(parsePort("   ").has_value());
    CHECK_FALSE(parsePort("0").has_value());
    CHECK_FALSE(parsePort("65536").has_value());
    CHECK_FALSE(parsePort("99999999999999999999").has_value());
    CHECK_FALSE(parsePort("abc").has_value());
    CHECK_FALSE(parsePort("80a").has_value());
    CHECK_FALSE(parsePort("-80").has_value());
    CHECK(parsePort("").value_or(kr::menu::kDefaultServerPort) == 56789);
}

TEST_CASE("A room's name shows its number only on a server with several rooms", "[menu][server]") {
    ServerRoom r = room("Arena");
    CHECK(kr::menu::roomNameText(r) == "Arena");
    r.roomCount = 3;
    r.roomId = 1;
    CHECK(kr::menu::roomNameText(r) == "Arena #2");
}

TEST_CASE("The ping colour changes at 300, 600 and 1000 ms", "[menu][server]") {
    using kr::menu::pingColor;
    CHECK(pingColor(0) == pingColor(299));
    CHECK(pingColor(299) != pingColor(300));
    CHECK(pingColor(300) == pingColor(599));
    CHECK(pingColor(599) != pingColor(600));
    CHECK(pingColor(600) == pingColor(999));
    CHECK(pingColor(999) != pingColor(1000));
    CHECK(pingColor(1000) == pingColor(5000));
}

TEST_CASE("Rooms sort per column and direction, LAN rooms stay on top", "[menu][server]") {
    using kr::menu::sortedRoomOrder;
    const std::vector<ServerRoom> rooms = {
        room("beta", ServerType::Client, 50, 2, GameState::Game),
        room("Alpha", ServerType::Dedicated, 400, 5, GameState::None),
        room("lan", ServerType::Local, 900, 1, GameState::Loading, true),
        room("gamma", ServerType::Client, 20, 5, GameState::Lobby, true),
    };
    using Order = std::vector<std::size_t>;

    CHECK(sortedRoomOrder(rooms, 2, true) == Order{2, 1, 0, 3});  // A-Z, case-insensitive
    CHECK(sortedRoomOrder(rooms, 2, false) == Order{2, 3, 0, 1}); // Z-A
    CHECK(sortedRoomOrder(rooms, 5, true) == Order{2, 3, 0, 1});  // lowest ping
    CHECK(sortedRoomOrder(rooms, 5, false) == Order{2, 1, 0, 3});
    CHECK(sortedRoomOrder(rooms, 4, true) == Order{2, 1, 3, 0}); // most players, ties in source order
    CHECK(sortedRoomOrder(rooms, 4, false) == Order{2, 0, 1, 3});
    CHECK(sortedRoomOrder(rooms, 3, true) == Order{2, 3, 0, 1}); // Lobby, Loading, Game, None
    CHECK(sortedRoomOrder(rooms, 1, true) == Order{2, 3, 0, 1}); // locked first
    CHECK(sortedRoomOrder(rooms, 1, false) == Order{2, 0, 1, 3});
    CHECK(sortedRoomOrder(rooms, 0, true) == Order{2, 0, 3, 1}); // client, dedicated, local
    CHECK(sortedRoomOrder(rooms, 0, false) == Order{2, 1, 0, 3});
}

TEST_CASE("Unknown ping is blank and sorts after measured ping in either direction", "[menu][server]") {
    kr::ui::UiTree tree{kr::ui::UiAssets{}};
    const auto root = tree.addPanel({0, 0, 1024, 768}, kr::ui::kNoControl);
    kr::menu::ServerListPage page(tree, root, kr::data::LocalizedTexts{}, kr::data::MenuMemory{});
    page.open(tree);

    ServerRoom unknown;
    unknown.type = ServerType::Local;
    unknown.state = GameState::Lobby;
    unknown.beaconInstanceId = 0;
    const std::vector<ServerRoom> rooms = {unknown, room("Zero", ServerType::Local),
                                           room("Measured", ServerType::Local, 30), room("Remote")};
    page.setRooms(tree, rooms);

    const auto& rows = tree.columnList(page.list()).rows();
    REQUIRE(rows.size() == 4);
    CHECK(rows[0].cells[5].empty());
    CHECK(rows[1].cells[5] == "0");
    CHECK(rows[1].cellColor(5) == kr::menu::pingColor(0));
    CHECK(rows[2].cells[5] == "30");
    using Order = std::vector<std::size_t>;
    CHECK(kr::menu::sortedRoomOrder(rooms, 5, true) == Order{1, 2, 0, 3});
    CHECK(kr::menu::sortedRoomOrder(rooms, 5, false) == Order{2, 1, 0, 3});
}

TEST_CASE("Discovered server selection follows the beacon instance through list updates", "[menu][server]") {
    kr::ui::UiTree tree{kr::ui::UiAssets{}};
    const auto root = tree.addPanel({0, 0, 1024, 768}, kr::ui::kNoControl);
    kr::data::MenuMemory memory;
    memory.playerName = "Guest";
    kr::menu::ServerListPage page(tree, root, kr::data::LocalizedTexts{}, memory);
    page.open(tree);

    ServerRoom original = room("Original", ServerType::Local);
    original.address = "192.0.2.1";
    original.port = 56789;
    original.beaconInstanceId = 0;
    ServerRoom replacement = original;
    replacement.name = "Restarted";
    replacement.beaconInstanceId = 1;
    page.setRooms(tree, {original, replacement});
    const auto& list = tree.columnList(page.list());
    const int originalKey = list.rows().front().key;
    REQUIRE(originalKey != list.rows().back().key);

    kr::ui::UiUpdate selection;
    selection.selections.push_back({page.list(), originalKey});
    CHECK(page.update(tree, selection, kr::platform::Input{}) == kr::menu::ServerListAction::None);

    original.port = 56791;
    page.setRooms(tree, {replacement, original});
    REQUIRE(page.selectedRoom() != nullptr);
    CHECK(page.selectedRoom()->beaconInstanceId == original.beaconInstanceId);
    CHECK(list.selectedKey() == originalKey);

    kr::ui::UiUpdate activate;
    activate.activations.push_back({page.list(), originalKey});
    CHECK(page.update(tree, activate, kr::platform::Input{}) == kr::menu::ServerListAction::Join);
    CHECK(page.joinTarget().address == original.address);
    CHECK(page.joinTarget().port == original.port);

    page.setRooms(tree, {replacement});
    CHECK(page.selectedRoom() == nullptr);
    CHECK(list.rows().front().key != originalKey);
}

TEST_CASE("details text helpers follow Remake's formats", "[menu]") {
    using namespace kr::menu;
    CHECK(peaceText(10, 1.5F, 2.0F) == "10pt x1.5 x2");
    CHECK(peaceText(0, 0.5F, 1.0F) == "0pt x.5 x1");
    CHECK(gameTimeText(-1).empty());
    CHECK(gameTimeText(3723) == "01:02:03");
    CHECK(gameTimeText(72 * 3600 + 5) == "72:00:05");
    CHECK(mapNameText("Map", Difficulty::None, "") == "Map");
    CHECK(mapNameText("Map", Difficulty::Hard, "Hard") == "Map [$0099FF]( Hard )[]");
}

TEST_CASE("details player order is no team, teams ascending, spectators last", "[menu]") {
    using namespace kr::menu;
    std::vector<RoomPlayer> players(5);
    players[0].team = 2;
    players[1].spectator = true;
    players[2].team = 0;
    players[3].team = 1;
    players[4].team = 2;
    CHECK(playerListOrder(players) == std::vector<std::size_t>{2, 3, 0, 4, 1});
}

TEST_CASE("flag text colour is desaturated and lightened, alpha kept", "[menu]") {
    using kr::menu::flagTextColor;
    CHECK(flagTextColor(0xFF000000U) == 0xFF333333U); // black rises to the 0.2 floor
    CHECK(flagTextColor(0xFFFFFFFFU) == 0xFFFFFFFFU); // white stays white
    CHECK(flagTextColor(0x80000000U) == 0x80333333U);
    // Pure red keeps its hue with the saturation capped at 0.93.
    CHECK(flagTextColor(0xFF0000FFU) == 0xFF1212FFU);
}
