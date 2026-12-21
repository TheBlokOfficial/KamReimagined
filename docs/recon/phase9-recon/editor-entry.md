# editor-entry

Source main: **4638fcc1**. Line spans are inclusive and refer to this baseline.

Queue row 7. Requires MatchLauncher and earlier screen/flow work. Use the project's generic toolkit and a distinct layout for this new integration placeholder.

| Order | Element and wiring | Acceptance |
|---:|---|---|
| 1 | Enable the existing main-menu editor action. Its destination is a menu page with a size picker and New action, a catalog-selection area and Back. Lay out a compact size row and a separate catalog section, with the preview beside or below the selection according to frame space. Use existing menu fonts, colour tokens, focus, margins and anchors. | Enter from main and Back/Esc returns to main. The persistent menu retains selection, filters and last size when covered. No new graphics. |
| 2 | For the catalog placeholder, expose available scanned entries and their kind, filter with existing catalog metadata when wired, and feed the selected file preview through Menu::takeMapPreview and GameUi::setMenuPreview. | Changing a filter updates selection/preview coherently and an old preview does not leak to a different file. Empty selection disables Open. |
| 3 | OpenEditor sends either a validated tile size or file and kind into ScreenFlow. Construct EditorScreen over the menu with its authoring source and independent screen-local state. Provide a compact command area containing Quick play and Quit (Back/Esc); reserve Resize, Load, Save and Settings integration for available Phase 10 operations. Use ordinary buttons and labels, with the normal disabled style when needed. | Opening a file or choosing New prepares the expected placeholder. Quit returns to the editor page. |
| 4 | Quick play is enabled for a saved file accepted by the launcher. Package it as FromMap with a single-player request and Editor origin. Failed launch keeps the editor alive and presents an error in the current flow. Match results Back pops to the same editor, and Restart repeats the saved request while preserving the suspended editor. | Existing supported saved file can start and return with the same editor state; a new unsaved placeholder cannot start play. Authoring-source type is independent of FromMap playback. Test an error too. |
| 5 | Apply entry-time rebind for terrain-owning screens. When the placeholder has no World, resume its own view/panel state and leave map binding ready for Phase 10. Use a recording binding in a same-size test of seed/look restoration and newly created fog texture. | Editor and match fake binders with equal dimensions but different terrain/seed/look receive full binds on cover and resume. Early editor return restores the same instance and state. No change to legacy --terrain-editor. |

Phase 10 owns native format, document mutation and dirty prompts, rename/delete/move, resize, Load, Save and settings behavior. Format, game/menu filters and full quick suite through tools/check.ps1.

## Size and fit

**Status size: 717/732.** The read count is unique baseline lines beyond the 257 excerpt lines below. The spans list the relevant regions, including pasted lines where a region overlaps. Write estimates count authored or transplanted destination lines and new test lines. Use the corresponding regions in the updated implementation after prerequisites land.

At 24 tokens per source or written line plus the 40k fixed allowance, the estimate is **80.944 k tokens** of 150k for Sonnet. Read the updated design and prerequisites as part of the fixed allowance.

| Extra source file | Inclusive baseline spans | Unique lines |
|---|---|---:|
| src/menu/src/main_page.cpp | 1–98 | 44 |
| src/menu/src/menu.cpp | 22–215, 236–269 | 112 |
| src/menu/include/kr/menu/menu.hpp | 35–231 | 197 |
| src/menu/src/navigation.cpp | 1–32 | 32 |
| src/menu/include/kr/menu/navigation.hpp | 1–32 | 0 |
| src/content/include/kr/content/map_catalog.hpp | 15–71 | 46 |
| src/content/include/kr/content/match_request.hpp | 18–55 | 15 |
| src/game/src/shell.cpp | 658–701, 766–778, 1477–1489 | 49 |
| src/game/src/game_ui.cpp | 274–326 | 53 |
| src/game/src/match_screen.cpp | 182–204 | 23 |
| src/render/src/terrain_renderer.cpp | 426–453 | 28 |
| src/menu/CMakeLists.txt | 1–33 | 33 |
| src/game/CMakeLists.txt | 1–49 | 49 |
| tests/CMakeLists.txt | 320–355 | 36 |

| Proposed write destination | Lines |
|---|---:|
| src/menu/include/kr/menu/main_page.hpp | 5 |
| src/menu/src/main_page.cpp | 20 |
| src/menu/include/kr/menu/navigation.hpp | 4 |
| src/menu/src/navigation.cpp | 8 |
| src/menu/include/kr/menu/menu.hpp | 15 |
| src/menu/src/menu.cpp | 40 |
| src/menu editor_page.hpp | 65 |
| src/menu editor_page.cpp | 155 |
| src/game transition.hpp | 24 |
| src/game/src/screen_flow.hpp | 14 |
| src/game/src/screen_flow.cpp | 58 |
| src/game menu_screen.cpp | 22 |
| src/game/src/editor_screen.hpp | 50 |
| src/game/src/editor_screen.cpp | 125 |
| src/menu/CMakeLists.txt | 3 |
| src/game/CMakeLists.txt | 4 |
| tests/CMakeLists.txt | 3 |
| tests/game/screen_flow_test.cpp | 105 |
| tests/menu/navigation_test.cpp | 12 |

## Source excerpts

**src/menu/src/main_page.cpp:18–29**

~~~cpp
        // Map Editor, Replays and Credits are shown disabled.
        constexpr std::array<ButtonSpec, 7> kButtons{{{284, 0, true},
                                                      {234, 40, false},
                                                      {285, 80, false},
                                                      {625, 120, false},
                                                      {235, 160, true},
                                                      {236, 200, false},
                                                      {237, 290, true}}};
        constexpr int kButtonX = 337;
        constexpr int kButtonTop = 340;
        constexpr int kButtonWidth = 350;
        constexpr int kButtonHeight = 30;
~~~

**src/menu/src/main_page.cpp:54–95**

~~~cpp
    MainPage::MainPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                       const data::AreaAccess& access) {
        addPageDecor(tree, page, texts);
        for (std::size_t i = 0; i < kButtonCount; ++i) {
            const ButtonSpec& spec = kButtons[i];
            const ui::ControlId button = tree.addMenuButton(
                {kButtonX, kButtonTop + spec.y, kButtonWidth, kButtonHeight}, texts.text(spec.text), page);
            // Single Player is the door to the areas behind it, Multiplayer follows its own maturity.
            tree.control(button).enabled =
                i == 0 ? access.anySinglePlayer() : (i == 1 ? access.multiplayer : spec.enabled);
            if (i == 0) {
                m_single = button;
            } else if (i == 1) {
                m_multiplayer = button;
            } else if (i == 4) {
                m_options = button;
            } else if (i == kButtonCount - 1) {
                m_exit = button;
            }
        }
        m_version = tree.addLabel({8, 8, 400, 20}, core::versionLabel(), ui::FontId::Antiqua);
    }

    MainAction MainPage::update(const ui::UiUpdate& update) const {
        for (const ui::UiClick& click : update.clicks) {
            if (click.button != platform::MouseButton::Left) {
                continue;
            }
            if (click.control == m_single) {
                return MainAction::SinglePlayer;
            }
            if (click.control == m_multiplayer) {
                return MainAction::Multiplayer;
            }
            if (click.control == m_options) {
                return MainAction::Options;
            }
            if (click.control == m_exit) {
                return MainAction::Quit;
            }
        }
        return MainAction::None;
~~~

**src/menu/src/menu.cpp:83–118**

~~~cpp
    void Menu::show(Page page) {
        if (m_current == Page::CampaignMap && page != Page::CampaignMap) {
            m_campaignMap.stopAudio(); // leaving the map ends the briefing
        }
        m_current = page;
        ui::ControlId keyList = ui::kNoControl;
        if (page == Page::SingleMap) {
            m_singleMap.open();
            keyList = m_singleMap.list();
        } else if (page == Page::Load) {
            m_load.open(m_tree); // a fresh scan on every opening
            keyList = m_load.list();
        } else if (page == Page::Campaigns) {
            m_campaigns.open(m_tree); // later progress shows
            keyList = m_campaigns.list();
        } else if (page == Page::ServerList) {
            m_serverList.open(m_tree); // each entry polls afresh
            keyList = m_serverList.list();
        }
        m_tree.setKeyList(keyList);
        for (std::size_t i = 0; i < m_pages.size(); ++i) {
            (void)ui::showPage(m_tree, m_pages[i], i == static_cast<std::size_t>(page));
        }
    }

    std::optional<content::MapPreviewImage> Menu::takeMapPreview() {
        if (m_current == Page::SingleMap) {
            return m_singleMap.takePreview();
        }
        if (m_current == Page::Lobby) {
            return m_lobby.takePreview();
        }
        return std::nullopt;
    }

    void Menu::place(platform::FramebufferSize framebuffer) {
~~~

**src/menu/src/menu.cpp:135–157**

~~~cpp
    MenuRequest Menu::back() {
        const std::optional<Page> target = backTarget(m_current);
        if (!target) {
            return {};
        }
        const Page from = m_current;
        if (from == Page::ServerList) {
            m_serverList.remember(m_tree); // before show(): reopening the list refreshes its fields
        }
        show(*target);
        if (from == Page::Options) {
            return request(MenuRequest::Kind::SettingsClosed);
        }
        if (from == Page::Lobby) {
            m_serverList.showMessage(m_tree, m_lobby.disconnectText());
            if (m_lobby.external()) {
                // What was asked in the same frame goes nowhere: the room is dropped.
                static_cast<void>(m_lobby.takeRequests());
                return request(MenuRequest::Kind::LobbyLeft);
            }
        }
        return {};
    }
~~~

**src/menu/src/menu.cpp:159–215**

~~~cpp
    MenuRequest Menu::update(const platform::Input& input, platform::FramebufferSize framebuffer, int scale) {
        m_tree.setPointerScale(scale);
        place(framebuffer);
        const ui::UiUpdate update = m_tree.update(input);
        if (update.clickSound != ui::ClickSound::None) {
            m_clickSound = update.clickSound;
        }
        // Read before the page update: a page closes its own popup on the same Esc.
        if (input.wasPressed(platform::Key::Escape) && escapeLeaves(m_current, m_tree.modalActive())) {
            return back();
        }
        switch (m_current) {
        case Page::Main:
            return updateMain(update);
        case Page::SinglePlayer:
            return updateSinglePlayer(update);
        case Page::Load:
            return updateLoad(update);
        case Page::SingleMap:
            return updateSingleMap(update);
        case Page::Campaigns:
            return updateCampaigns(update);
        case Page::CampaignMap:
            return updateCampaignMap(update);
        case Page::Options:
            return updateOptions(update);
        case Page::ServerList:
            return updateServerList(update, input);
        case Page::Lobby:
            return updateLobby(input, update);
        case Page::Error:
            return updateError(update);
        case Page::Loading:
        case Page::Count:
            break;
        }
        return {};
    }

    MenuRequest Menu::updateMain(const ui::UiUpdate& update) {
        switch (m_main.update(update)) {
        case MainAction::SinglePlayer:
            show(Page::SinglePlayer);
            break;
        case MainAction::Multiplayer:
            show(Page::ServerList);
            break;
        case MainAction::Options:
            show(Page::Options);
            break;
        case MainAction::Quit:
            return request(MenuRequest::Kind::Quit);
        case MainAction::None:
            break;
        }
        return {};
    }
~~~

**src/menu/include/kr/menu/navigation.hpp:1–32**

~~~cpp
#pragma once

#include <cstdint>
#include <optional>

namespace kr::menu {

    // The pages of the main menu. Count is the number of pages, never a page.
    enum class Page : std::uint8_t {
        Main,
        SinglePlayer,
        SingleMap,
        Options,
        Loading,
        Error,
        Load,
        Campaigns,
        CampaignMap,
        ServerList,
        Lobby,
        Count
    };

    // The page Back (and Esc) returns to from `page`; none for the pages that cannot be left backwards (Main,
    // Loading). Following the targets from any page reaches Main. Pure.
    [[nodiscard]] std::optional<Page> backTarget(Page page) noexcept;

    // Whether Esc leaves `page` through backTarget(). False while a modal popup is open (Esc closes the
    // popup), on the lobby (as in Remake only its Back button leaves) and on pages without a target. Pure.
    [[nodiscard]] bool escapeLeaves(Page page, bool modalActive) noexcept;

}
~~~

**src/game/src/shell.cpp:663–671**

~~~cpp
        const platform::FramebufferSize size = m_window.framebufferSize();
        // before the cursor: a change rebuilds it
        const int scale = m_ui->frameScale(size);
        m_ui->showCursor(m_window, CursorKind::Default);
        const auto chatLinesBefore = m_chatLog.addedCount();
        const menu::MenuRequest request =
            m_menu->update(m_window.input(), {size.width * 100 / scale, size.height * 100 / scale}, scale);
        m_lobbySystemCue |= m_chatLog.addedCount() != chatLinesBefore;
        applyLive(); // the Options page changes it live
~~~

**src/game/src/shell.cpp:766–777**

~~~cpp
        playBriefing();
        glViewport(0, 0, size.width, size.height);
        glClearColor(0.0F, 0.0F, 0.0F, 1.0F);
        glClear(GL_COLOR_BUFFER_BIT);
        if (size.width > 0 && size.height > 0) {
            if (std::optional<content::MapPreviewImage> preview = m_menu->takeMapPreview()) {
                m_ui->setMenuPreview(std::move(*preview));
            }
            m_ui->drawMenu(*m_menu, {size.width, size.height});
        }
        m_window.swapBuffers();
        return Transition::none();
~~~

**src/content/include/kr/content/map_catalog.hpp:32–42**

~~~cpp
    struct MapEntry {
        std::string name;              // the folder name, as Remake lists it
        std::filesystem::path mapPath; // <mapsDir>/<name>/<name>.map
        int locCount = 0;       // first SET_MAX_PLAYER of the .dat (all locations, not only human ones)
        bool fightMode = false; // the .dat has SET_TACTIC
        int sizeX = 0;          // map vertices, from the .map header
        int sizeY = 0;
        MapTextInfo texts;
        MapLocations locations; // per location, from the .dat; colours of Kind::Palette stay unresolved
    };

~~~

**src/content/include/kr/content/match_request.hpp:33–55**

~~~cpp
    struct MatchRequest {
        std::filesystem::path mapPath; // a .map file with its mission; empty = a generated world
        // The generated world (no mapPath): its edges in tiles and its terrain seed.
        std::int32_t generatedWidth = kDefaultGeneratedEdge;
        std::int32_t generatedHeight = kDefaultGeneratedEdge;
        std::uint64_t generatedSeed = kDefaultGeneratedSeed;
        // The match seed behind every random stream of the simulation. Required: whoever starts the match
        // draws it or takes it from --seed; the menu leaves it 0 for the shell to fill.
        std::uint64_t seed = 0;
        // The hand the player asked for; none = the first hand a human controls.
        std::optional<std::uint8_t> hand;
        // The flag colour the player chose for that hand; none = the map's own colour.
        std::optional<data::Rgb8> color;
        // The map is a fight-mode one (its .dat has SET_TACTIC); the menu knows it from the catalogue.
        bool fightMode = false;
        // Dynamic fog of war (ADR-0029); false = classic, where an explored tile stays visible.
        bool dynamicFog = false;
        // A lobby start (multiplayer map): the rows in lobby order, at most one per location. Empty = a
        // mission, a single map or a campaign start, where the mission decides the computer hands.
        std::vector<MatchSlot> slots = {};
    };

}
~~~
