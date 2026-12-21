#include <kr/content/map_catalog.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/data/libx_file.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/data/settings.hpp>
#include <kr/menu/lobby_page.hpp>
#include <kr/ui/widgets.hpp>

#include <catch2/catch_test_macros.hpp>

#include <filesystem>

using kr::menu::LobbyPage;
using kr::menu::LobbyPlayers;
using kr::menu::LobbyRole;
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

TEST_CASE("An external lobby page takes the host role while the state names its row as owner",
          "[menu][lobby]") {
    const kr::data::LocalizedTexts texts(std::vector<kr::data::TextLibrary>{
        kr::data::parseLibx("545:Ready\n547:Start!\n567:You are the host\n")});
    const auto maps =
        kr::content::MapCatalog::scan(std::filesystem::temp_directory_path() / "kr_lobby_none", {});
    kr::ui::UiTree tree{kr::ui::UiAssets{}};
    const kr::ui::ControlId root = tree.addPanel({0, 0, 1024, 768}, kr::ui::kNoControl);
    kr::menu::ChatLog chatLog;
    LobbyPage page(tree, root, texts, kr::data::MenuMemory{}, maps, kr::content::ImportData{},
                   kr::content::MapPreviewRules{}, chatLog, false);

    const auto state = [](int hostRow, int myRow) {
        LobbyPlayers players;
        for (int row = 0; row < 2; ++row) {
            players.slots[static_cast<std::size_t>(row)].kind = kr::menu::LobbySlotKind::Human;
        }
        players.hostRow = hostRow;
        players.myRow = myRow;
        return players;
    };

    page.open(tree, LobbyRole::Guest, LobbyRoom{}, state(0, 1), true);
    CHECK(page.role() == LobbyRole::Guest);
    CHECK_FALSE(tree.control(page.settingsButton()).visible);

    page.setPlayers(tree, state(1, 1));
    CHECK(page.role() == LobbyRole::Host);
    CHECK(tree.control(page.settingsButton()).visible);

    page.setPlayers(tree, state(0, 1));
    CHECK(page.role() == LobbyRole::Guest);
    CHECK_FALSE(tree.control(page.settingsButton()).visible);

    page.setPlayers(tree, state(-1, 1));
    CHECK(page.role() == LobbyRole::Guest);
}
