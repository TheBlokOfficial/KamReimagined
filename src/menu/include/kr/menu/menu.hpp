#pragma once

#include <kr/content/map_catalog.hpp>
#include <kr/core/logger.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/data/maturity.hpp>
#include <kr/menu/campaign_map_page.hpp>
#include <kr/menu/campaigns_page.hpp>
#include <kr/menu/error_page.hpp>
#include <kr/menu/load_page.hpp>
#include <kr/menu/lobby_page.hpp>
#include <kr/menu/main_page.hpp>
#include <kr/menu/map_editor_page.hpp>
#include <kr/menu/navigation.hpp>
#include <kr/menu/options_page.hpp>
#include <kr/menu/server_list_page.hpp>
#include <kr/menu/single_map_page.hpp>
#include <kr/menu/single_player_page.hpp>
#include <kr/platform/input.hpp>
#include <kr/platform/window.hpp>
#include <kr/render/ui_draw_list.hpp>
#include <kr/ui/widgets.hpp>

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace kr::menu {

    // The campaign mission a started match belongs to (mission is 0-based).
    struct CampaignRef {
        std::string id;
        int mission = 0;
    };

    // The main menu (ADR-0024): one widget tree, a page panel centred in the window and one class per page.
    // It reports what the player asked for and reads no simulation state.
    class Menu {
    public:
        // `assets` as ui::UiTree takes them (the fonts must outlive the menu); `texts` give the captions.
        // `maps` are listed on the single map page, `mpMaps` in the lobby's map list, both on the map editor
        // page; `importData` gives the
        // location flag colours and `previewRules` the ids of the .dat scripts for the map preview; `memory`
        // is what the single map page reopens on; `settings` are the shell's, which the options page shows
        // and edits in place (they must outlive the menu); languages are its language rows. `campaigns` are
        // listed on the Campaigns page with the map images of `campaignImageFolders` (the UI atlas's order);
        // `unlockCampaigns` counts every mission as unlocked; `access` greys out the areas the maturity mode
        // keeps closed; `developerMode` is the mode in force, shown by the Options page and opening the map
        // editor; `chatLog`
        // is the shell's chat, shared with the match, and `log` must outlive the menu.
        Menu(ui::UiAssets assets, const data::LocalizedTexts& texts, const content::MapCatalog& maps,
             const content::MapCatalog& mpMaps, const content::ImportData& importData,
             const content::MapPreviewRules& previewRules, const data::MenuMemory& memory,
             data::Settings& settings, const LanguageList& languages, std::filesystem::path savesDir,
             std::optional<std::uint64_t> fingerprint, content::CampaignCatalog campaigns,
             std::vector<std::string> campaignImageFolders, bool unlockCampaigns,
             const data::AreaAccess& access, bool developerMode, ChatLog& chatLog, core::Logger& log);

        // The pages' memory as the player left it; the shell stores it, the menu never touches a file.
        [[nodiscard]] data::MenuMemory memory() const {
            data::MenuMemory memory = m_singleMap.memory();
            memory.lastSave = m_load.lastSave();
            memory.lastCampaign = m_campaigns.lastCampaign();
            m_serverList.storeFields(m_tree, memory);
            memory.lastPassword = m_lobby.lastPassword();
            m_mapEditor.store(memory);
            return memory;
        }

        // An in-match save or load: the main Load page selects it next time and memory() reports it.
        void setLastSave(std::string name) { m_load.setLastSave(std::move(name)); }

        // The language the player picked (or the one in use); the shell stores it.
        [[nodiscard]] const std::string& language() const noexcept { return m_options.language(); }

        // One frame: places the page for `framebuffer`, then reads the mouse from `input`. With the UI scale
        // `framebuffer` is the logical size (framebuffer * 100 / scale) and the pointer, in framebuffer
        // pixels, is mapped by the same percent `scale`.
        [[nodiscard]] MenuRequest update(const platform::Input& input, platform::FramebufferSize framebuffer,
                                         int scale = 100);

        // Whether the server list page is current, including while its dialogs are open.
        [[nodiscard]] bool serverListOpen() const noexcept { return m_current == Page::ServerList; }

        // Supplies the discovery results for the open server list.
        void setServerRooms(std::vector<ServerRoom> rooms) {
            m_serverList.setRooms(m_tree, std::move(rooms));
        }

        // The room selected in the open server list; null without a selection or when another page is shown.
        // Valid until the next setServerRooms or update.
        [[nodiscard]] const ServerRoom* selectedServerRoom() const noexcept {
            return serverListOpen() ? m_serverList.selectedRoom() : nullptr;
        }

        // Only the placement of update(): a menu rebuilt and drawn in the same frame needs it, or its pages
        // show for one frame at their unplaced origin.
        void place(platform::FramebufferSize framebuffer);

        // Returns the active page's preview (one pixel per tile) once for each change or opening.
        // The shell uploads it to the shared image. Empty if there is no preview to upload.
        [[nodiscard]] std::optional<content::MapPreviewImage> takeMapPreview();

        // The click sound of the buttons pressed in the last frames, once; the shell plays it.
        [[nodiscard]] ui::ClickSound takeClickSound() noexcept {
            return std::exchange(m_clickSound, ui::ClickSound::None);
        }

        void draw(render::UiDrawList& list, int windowHeight) const { m_tree.draw(list, windowHeight); }

        // The page the shell shows for one frame before it builds a match.
        void showLoading() { show(Page::Loading); }
        // The same with another title (TX 316 for a language switch).
        void showLoading(std::string title) {
            m_tree.control(m_loadingLabel).text = std::move(title);
            show(Page::Loading);
        }

        // A menu rebuilt for a language switch lands back on the Options page.
        void showOptions() { show(Page::Options); }

        // The page the map editor was opened from, so a menu rebuilt on its closing lands back there.
        [[nodiscard]] bool mapEditorOpen() const noexcept { return m_current == Page::MapEditor; }
        void showMapEditor() { show(Page::MapEditor); }
        // Why the map editor page's last rename or delete failed, empty otherwise; a menu rebuilt after
        // MapsChanged takes it over.
        [[nodiscard]] std::string mapEditorMessage() const { return m_mapEditor.message(m_tree); }
        void showMapEditorMessage(std::string text) { m_mapEditor.showMessage(m_tree, std::move(text)); }

        // The error page with text: a match could not be built.
        void showError(std::string text) {
            m_error.setMessage(m_tree, std::move(text));
            show(Page::Error);
        }

        // The campaign mission the last StartMission request came from, once; none for any other start.
        [[nodiscard]] std::optional<CampaignRef> takeStartedCampaign() noexcept {
            return std::exchange(m_startedCampaign, std::nullopt);
        }

        // A won campaign mission is stored and the next one opens; false when the file could not be written.
        [[nodiscard]] bool recordCampaignWin(const CampaignRef& mission);

        // The campaign map of `id` with its newest unlocked mission selected; the main page if it is unknown.
        void showCampaignMap(const std::string& id);
        void showMain() { show(Page::Main); }

        // The briefing clip the map page asked for since the last call, once; an empty path means stop. The
        // shell plays it, as the menu cannot reach the audio module.
        [[nodiscard]] std::optional<std::filesystem::path> takeBriefingAudio() noexcept {
            return m_campaignMap.takeAudioRequest();
        }

        // The multiplayer lobby as `role` in `room` with `players` in the Players panel; Back returns to the
        // server list. With `external` the room lives outside the menu (LobbyPage::open): update() returns
        // the player's lobby actions as LobbyRequests and the shell feeds the room's answers back through
        // setLobbyPlayers() and addLobbyChatLine().
        void showLobby(LobbyRole role, LobbyRoom room, LobbyPlayers players, bool external = false);
        void setLobbyPlayers(LobbyPlayers players) { m_lobby.setPlayers(m_tree, std::move(players)); }
        void addLobbyChatLine(int senderRow, ChatMode mode, int target, std::string_view text) {
            m_lobby.addChatLine(m_tree, senderRow, mode, target, text);
        }
        void addLobbySystemLine(std::string line) { m_lobby.addSystemLine(m_tree, std::move(line)); }
        // Adds a multiplayer map to the lobby's list, replacing the one of the same name.
        void addLobbyMap(const content::MapEntry& map) { m_lobby.addMap(m_tree, map); }
        [[nodiscard]] const LobbyPlayers& lobbyPlayers() const noexcept { return m_lobby.players(); }

        // From now on the server list's Host opens the lobby in external mode and update() reports it with
        // LobbyOpened, and its Back with LobbyLeft; without this call the lobby is its own loopback room.
        void useExternalLobby() noexcept { m_externalLobby = true; }

        // Answers a JoinRequested: the join failed with `reason` (shown after "Connection failed: "), or
        // the room asks for a password and the server list opens its Password window.
        void showJoinFailure(const std::string& reason) { m_serverList.showJoinFailure(m_tree, reason); }
        void showJoinPassword() { m_serverList.showPassword(m_tree); }

        // Answers a LobbyOpened the shell could not serve: back on the server list with the status
        // "Connection failed: <reason>".
        void showHostFailure(const std::string& reason) {
            show(Page::ServerList);
            m_serverList.showJoinFailure(m_tree, reason);
        }

        // The guest's lobby ended without the player leaving (kicked, banned, the host went away): back on
        // the server list with `text` as its status.
        void showLobbyEnded(const std::string& text) {
            show(Page::ServerList);
            m_serverList.showMessage(m_tree, text);
        }

        // After a match started from the external lobby: shows that lobby again, in the room it had and as
        // it was opened (host here or joined), with `players` (the reopened room's state).
        void returnToLobby(LobbyPlayers players) {
            const bool hostedHere = m_lobby.hostedHere();
            showLobby(m_lobby.role(), m_lobby.room(), std::move(players), true);
            m_lobby.setHostedHere(hostedHere);
        }

        // The menu outlives a match: when one ends the player lands on the single player page.
        void onMatchEnded() { show(Page::SinglePlayer); }

    private:
        void show(Page page);
        // Leaves the current page for its backTarget(), doing the page's exit work.
        [[nodiscard]] MenuRequest back();
        [[nodiscard]] static MenuRequest request(MenuRequest::Kind kind);

        [[nodiscard]] MenuRequest updateMain(const ui::UiUpdate& update);
        [[nodiscard]] MenuRequest updateSinglePlayer(const ui::UiUpdate& update);
        [[nodiscard]] MenuRequest updateLoad(const ui::UiUpdate& update);
        [[nodiscard]] MenuRequest updateSingleMap(const ui::UiUpdate& update);
        [[nodiscard]] MenuRequest updateCampaigns(const ui::UiUpdate& update);
        [[nodiscard]] MenuRequest updateCampaignMap(const ui::UiUpdate& update);
        [[nodiscard]] MenuRequest updateOptions(const ui::UiUpdate& update);
        [[nodiscard]] MenuRequest updateServerList(const ui::UiUpdate& update, const platform::Input& input);
        [[nodiscard]] MenuRequest updateLobby(const platform::Input& input, const ui::UiUpdate& update);
        [[nodiscard]] MenuRequest updateError(const ui::UiUpdate& update);
        [[nodiscard]] MenuRequest updateMapEditor(const platform::Input& input, const ui::UiUpdate& update);

        ui::UiTree m_tree;
        ui::ClickSound m_clickSound = ui::ClickSound::None;
        ui::ControlId m_background = ui::kNoControl;
        ui::ControlId m_loadingLabel = ui::kNoControl;
        std::array<ui::ControlId, static_cast<std::size_t>(Page::Count)> m_pages{};
        Page m_current = Page::Main;
        int m_hostFlagSprite = 0; // guiMain sprite of the language flag of the language in use, 0 none
        bool m_externalLobby = false;
        std::optional<CampaignRef> m_startedCampaign;
        MainPage m_main;
        SinglePlayerPage m_single;
        SingleMapPage m_singleMap;
        OptionsPage m_options;
        ErrorPage m_error;
        CampaignsPage m_campaigns; // before m_load: both read savesDir, which m_load moves
        CampaignMapPage m_campaignMap;
        LoadPage m_load;
        ServerListPage m_serverList;
        LobbyPage m_lobby;
        MapEditorPage m_mapEditor;
    };

}
