#include <kr/core/binary_stream.hpp>
#include <kr/menu/menu.hpp>
#include <kr/menu/navigation.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

using kr::menu::Page;

namespace {

    void writePreviewMap(const std::filesystem::path& root, const std::string& name, std::int32_t width) {
        const auto folder = root / name;
        std::filesystem::create_directories(folder);
        std::ofstream(folder / (name + ".dat")) << "!SET_MAX_PLAYER 1\n!SET_HUMAN_PLAYER 0\n";
        constexpr std::int32_t kHeight = 2;
        constexpr std::size_t kTileBytes = 23;
        constexpr std::size_t kFooterBytes = 22;
        kr::core::BinaryWriter data;
        data.writeI32(width);
        data.writeI32(kHeight);
        data.writeBytes(
            std::vector<std::byte>(static_cast<std::size_t>(width * kHeight) * kTileBytes + kFooterBytes));
        const auto bytes = data.takeBuffer();
        std::ofstream(folder / (name + ".map"), std::ios::binary)
            .write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    }

}

TEST_CASE("every page but Main and Loading has a back target that leads to Main", "[menu]") {
    for (std::size_t i = 0; i < static_cast<std::size_t>(Page::Count); ++i) {
        const auto page = static_cast<Page>(i);
        if (page == Page::Main || page == Page::Loading) {
            CHECK_FALSE(kr::menu::backTarget(page).has_value());
            continue;
        }
        Page at = page;
        std::size_t steps = 0;
        while (at != Page::Main) {
            const auto target = kr::menu::backTarget(at);
            REQUIRE(target.has_value());
            at = *target;
            REQUIRE(++steps < static_cast<std::size_t>(Page::Count));
        }
    }
}

TEST_CASE("Esc never leaves the lobby and never leaves under a modal popup", "[menu]") {
    CHECK_FALSE(kr::menu::escapeLeaves(Page::Lobby, false));
    CHECK(kr::menu::escapeLeaves(Page::ServerList, false));
    CHECK_FALSE(kr::menu::escapeLeaves(Page::Main, false));
    for (std::size_t i = 0; i < static_cast<std::size_t>(Page::Count); ++i) {
        CHECK_FALSE(kr::menu::escapeLeaves(static_cast<Page>(i), true));
    }
}

TEST_CASE("the map editor page goes back to Main, by Esc too", "[menu]") {
    CHECK(kr::menu::backTarget(Page::MapEditor) == Page::Main);
    CHECK(kr::menu::escapeLeaves(Page::MapEditor, false));
}

TEST_CASE("Map pages submit their own previews when taking turns on the shared image", "[menu]") {
    const auto root = std::filesystem::temp_directory_path() / "kr_menu_preview_navigation";
    writePreviewMap(root, "Solo", 2);
    writePreviewMap(root, "Lobby", 3);
    const auto maps = kr::content::MapCatalog::scan(root, {});
    kr::data::Settings settings;
    settings.menu.mapPerRadio[0] = "Solo";
    kr::menu::ChatLog chat;
    kr::core::Logger log(kr::core::LogLevel::Error, {});
    kr::menu::Menu menu({}, {}, maps, maps, {}, {}, settings.menu, settings, {}, {}, std::nullopt, {}, {},
                        false, {}, false, chat, log);

    const auto openLobby = [&] {
        kr::menu::LobbyPlayers players;
        players.mapName = "Lobby";
        menu.showLobby(kr::menu::LobbyRole::Guest, {}, std::move(players), true);
    };
    const auto click = [&](kr::platform::PointerPosition pointer) {
        kr::platform::Input input;
        input.onPointerMoved(pointer);
        input.onMouseButton(kr::platform::MouseButton::Left, true);
        const kr::platform::FramebufferSize screen{kr::menu::kPageWidth, kr::menu::kPageHeight};
        (void)menu.update(input, screen);
        input.beginFrame();
        input.onMouseButton(kr::platform::MouseButton::Left, false);
        (void)menu.update(input, screen);
    };
    const auto openSingleMap = [&] {
        menu.showMain();
        click({512.0F, 355.0F}); // Single Player
        click({512.0F, 515.0F}); // Play Single Map
    };
    const auto checkPreviewWidth = [&](int width) {
        const auto preview = menu.takeMapPreview();
        REQUIRE(preview);
        CHECK(preview->width == width);
        CHECK_FALSE(menu.takeMapPreview());
    };

    CHECK_FALSE(menu.takeMapPreview());
    openLobby();
    checkPreviewWidth(2);
    openSingleMap();
    checkPreviewWidth(1);
    openLobby();
    checkPreviewWidth(2);
    openSingleMap();
    checkPreviewWidth(1);
}
