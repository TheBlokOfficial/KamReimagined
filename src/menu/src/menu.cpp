#include <kr/menu/menu.hpp>
#include <kr/ui/panel_kit.hpp>

#include <algorithm>
#include <utility>

namespace kr::menu {

    Menu::Menu(ui::UiAssets assets, const data::LocalizedTexts& texts, const content::MapCatalog& maps,
               const content::MapCatalog& mpMaps, const content::ImportData& importData,
               const content::MapPreviewRules& previewRules, const data::MenuMemory& memory,
               data::Settings& settings, const LanguageList& languages, std::filesystem::path savesDir,
               std::optional<std::uint64_t> fingerprint, content::CampaignCatalog campaigns,
               std::vector<std::string> campaignImageFolders, bool unlockCampaigns,
               const data::AreaAccess& access, bool developerMode, ChatLog& chatLog, core::Logger& log)
        : m_tree(std::move(assets)), m_background(m_tree.addImage({}, m_tree.guiMain(17))),
          m_pages{addFramedPage(m_tree), addFramedPage(m_tree), addFramedPage(m_tree), addFramedPage(m_tree),
                  addFramedPage(m_tree), addFramedPage(m_tree), addFramedPage(m_tree), addFramedPage(m_tree),
                  addFramedPage(m_tree), addFramedPage(m_tree), addFramedPage(m_tree), addFramedPage(m_tree)},
          m_main(m_tree, m_pages[0], texts, access, developerMode),
          m_single(m_tree, m_pages[1], texts, access),
          m_singleMap(m_tree, m_pages[static_cast<std::size_t>(Page::SingleMap)], texts, maps, importData,
                      previewRules, memory),
          m_options(m_tree, m_pages[static_cast<std::size_t>(Page::Options)], texts, settings, languages,
                    developerMode),
          m_error(m_tree, m_pages[static_cast<std::size_t>(Page::Error)], texts),
          m_campaigns(m_tree, m_pages[static_cast<std::size_t>(Page::Campaigns)], texts, std::move(campaigns),
                      campaignImageFolders, savesDir, unlockCampaigns, memory),
          m_campaignMap(m_tree, m_pages[static_cast<std::size_t>(Page::CampaignMap)], texts,
                        std::move(campaignImageFolders), savesDir, unlockCampaigns),
          m_load(m_tree, m_pages[static_cast<std::size_t>(Page::Load)], texts, std::move(savesDir),
                 fingerprint, memory.lastSave, log),
          m_serverList(m_tree, m_pages[static_cast<std::size_t>(Page::ServerList)], texts, memory),
          m_lobby(m_tree, m_pages[static_cast<std::size_t>(Page::Lobby)], texts, memory, mpMaps, importData,
                  previewRules, chatLog, developerMode),
          m_mapEditor(m_tree, m_pages[static_cast<std::size_t>(Page::MapEditor)], texts, maps, mpMaps,
                      importData, previewRules, memory, log) {
        for (const data::LocaleInfo& locale : languages.locales) {
            if (locale.code == languages.current) {
                m_hostFlagSprite = locale.flagSpriteId;
            }
        }
        ui::Control& background = m_tree.control(m_background);
        background.tileX = true;
        background.tileY = true;
        // Only the title (TX 314), at the window centre of a window the page fits in.
        m_loadingLabel = m_tree.addLabel(
            {512 - 300, kPageHeight / 2 - 20 - 10, 600, 20}, texts.text(314), ui::FontId::Outline,
            m_pages[static_cast<std::size_t>(Page::Loading)], ui::TextAlign::Center);
        show(Page::Main);
    }

    bool Menu::recordCampaignWin(const CampaignRef& mission) {
        const content::CampaignEntry* entry = m_campaigns.find(mission.id);
        return entry != nullptr && m_campaignMap.recordWin(*entry, mission.mission);
    }

    void Menu::showCampaignMap(const std::string& id) {
        const content::CampaignEntry* entry = m_campaigns.find(id);
        if (entry == nullptr) {
            show(Page::Main);
            return;
        }
        m_campaignMap.open(m_tree, *entry);
        show(Page::CampaignMap);
    }

    void Menu::showLobby(LobbyRole role, LobbyRoom room, LobbyPlayers players, bool external) {
        m_lobby.open(m_tree, role, std::move(room), std::move(players), external);
        show(Page::Lobby);
    }

    void Menu::show(Page page) {
        if (m_current == Page::CampaignMap && page != Page::CampaignMap) {
            m_campaignMap.stopAudio(); // leaving the map ends the briefing
        }
        m_current = page;
        ui::ControlId keyList = ui::kNoControl;
        if (page == Page::SingleMap) {
            m_singleMap.open(m_tree);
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
        } else if (page == Page::MapEditor) {
            m_mapEditor.open(m_tree);
            keyList = m_mapEditor.list();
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
        if (m_current == Page::MapEditor) {
            return m_mapEditor.takePreview();
        }
        return std::nullopt;
    }

    void Menu::place(platform::FramebufferSize framebuffer) {
        ui::placeCentredTiling(m_tree, m_background, framebuffer.width, framebuffer.height);
        // Never scaled: the page keeps its size and is centred, clipped to the window's height.
        const int height = std::min(framebuffer.height, kPageHeight);
        for (const ui::ControlId page : m_pages) {
            m_tree.control(page).box.height = height;
            ui::placePage(m_tree, page, (framebuffer.width - kPageWidth) / 2,
                          (framebuffer.height - height) / 2);
        }
    }

    MenuRequest Menu::request(MenuRequest::Kind kind) {
        MenuRequest result;
        result.kind = kind;
        return result;
    }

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
        case Page::MapEditor:
            return updateMapEditor(input, update);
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
        case MainAction::MapEditor:
            show(Page::MapEditor);
            break;
        case MainAction::Quit:
            return request(MenuRequest::Kind::Quit);
        case MainAction::None:
            break;
        }
        return {};
    }

    MenuRequest Menu::updateSinglePlayer(const ui::UiUpdate& update) {
        switch (m_single.update(update)) {
        case SinglePlayerAction::Campaigns:
            show(Page::Campaigns);
            break;
        case SinglePlayerAction::PlaySingleMap:
            show(Page::SingleMap);
            break;
        case SinglePlayerAction::LoadSave:
            show(Page::Load);
            break;
        case SinglePlayerAction::Back:
            return back();
        case SinglePlayerAction::None:
            break;
        }
        return {};
    }

    MenuRequest Menu::updateLoad(const ui::UiUpdate& update) {
        switch (m_load.update(m_tree, update)) {
        case LoadAction::Load: {
            MenuRequest result = request(MenuRequest::Kind::LoadSave);
            result.savePath = m_load.selectedPath();
            return result;
        }
        case LoadAction::Back:
            return back();
        case LoadAction::None:
            break;
        }
        return {};
    }

    MenuRequest Menu::updateSingleMap(const ui::UiUpdate& update) {
        switch (m_singleMap.update(m_tree, update)) {
        case SingleMapAction::Start: {
            MenuRequest result = request(MenuRequest::Kind::StartMission);
            result.match.mapPath = m_singleMap.selectedMapPath();
            result.match.fightMode = m_singleMap.selectedFightMode();
            result.match.hand = m_singleMap.selectedHand();
            result.match.color = m_singleMap.selectedColor();
            result.match.dynamicFog = m_singleMap.selectedDynamicFog(); // ADR-0029
            return result;
        }
        case SingleMapAction::Back:
            return back();
        case SingleMapAction::None:
            break;
        }
        return {};
    }

    MenuRequest Menu::updateCampaigns(const ui::UiUpdate& update) {
        switch (m_campaigns.update(m_tree, update)) {
        case CampaignsAction::Start:
            m_campaignMap.open(m_tree, *m_campaigns.selected());
            show(Page::CampaignMap);
            break;
        case CampaignsAction::Back:
            return back();
        case CampaignsAction::None:
            break;
        }
        return {};
    }

    MenuRequest Menu::updateCampaignMap(const ui::UiUpdate& update) {
        switch (m_campaignMap.update(m_tree, update)) {
        case CampaignMapAction::Start: {
            // The hand is the mission file's own first human one (hand left empty).
            MenuRequest result = request(MenuRequest::Kind::StartMission);
            result.match.mapPath = m_campaignMap.selectedMapPath();
            m_startedCampaign = CampaignRef{m_campaignMap.campaign()->id, m_campaignMap.selectedMission()};
            return result;
        }
        case CampaignMapAction::Back:
            return back();
        case CampaignMapAction::None:
            break;
        }
        return {};
    }

    MenuRequest Menu::updateOptions(const ui::UiUpdate& update) {
        switch (m_options.update(m_tree, update)) {
        case OptionsAction::Back:
            return back();
        case OptionsAction::Language:
        case OptionsAction::FullFonts: { // the same reload, on the language in use
            MenuRequest result = request(MenuRequest::Kind::LanguageChosen);
            result.language = m_options.language();
            return result;
        }
        case OptionsAction::DeveloperMode:
            return request(MenuRequest::Kind::DeveloperModeChanged);
        case OptionsAction::None:
            break;
        }
        return {};
    }

    MenuRequest Menu::updateServerList(const ui::UiUpdate& update, const platform::Input& input) {
        switch (m_serverList.update(m_tree, update, input)) {
        case ServerListAction::Back:
            return back();
        case ServerListAction::Host: {
            const HostRequest& host = m_serverList.hostRequest();
            showLobby(LobbyRole::Host,
                      {.serverName = host.name,
                       .roomIndex = 0,
                       .address = "127.0.0.1",
                       .port = host.port,
                       .description = {},
                       .password = {}},
                      offlineLobby(m_serverList.playerName(m_tree), m_hostFlagSprite), m_externalLobby);
            if (m_externalLobby) {
                MenuRequest opened = request(MenuRequest::Kind::LobbyOpened);
                opened.port = host.port;
                opened.serverName = host.name;
                return opened;
            }
            break;
        }
        case ServerListAction::Join: {
            const JoinTarget& target = m_serverList.joinTarget();
            MenuRequest join = request(MenuRequest::Kind::JoinRequested);
            join.address = target.address;
            join.port = target.port;
            join.roomId = target.roomId;
            join.playerName = m_serverList.playerName(m_tree);
            join.flagSprite = m_hostFlagSprite;
            return join;
        }
        case ServerListAction::PasswordJoin: {
            MenuRequest join = request(MenuRequest::Kind::JoinPassword);
            join.password = m_serverList.joinPassword();
            return join;
        }
        case ServerListAction::PasswordCancel:
            return request(MenuRequest::Kind::JoinCancelled);
        case ServerListAction::Refresh:
            return request(MenuRequest::Kind::RefreshServers);
        case ServerListAction::None:
            break;
        }
        return {};
    }

    MenuRequest Menu::updateLobby(const platform::Input& input, const ui::UiUpdate& update) {
        if (m_lobby.update(m_tree, input, update) == LobbyAction::Back) {
            if (const MenuRequest left = back(); left.kind != MenuRequest::Kind::None) {
                return left;
            }
        }
        if (std::vector<LobbyRequest> requests = m_lobby.takeRequests(); !requests.empty()) {
            MenuRequest result = request(MenuRequest::Kind::LobbyRequests);
            result.lobby = std::move(requests);
            return result;
        }
        return {};
    }

    MenuRequest Menu::updateMapEditor(const platform::Input& input, const ui::UiUpdate& update) {
        const MapEditorAction action = m_mapEditor.update(m_tree, input, update);
        switch (action) {
        case MapEditorAction::Store:
            return request(MenuRequest::Kind::SettingsClosed);
        case MapEditorAction::MapsChanged:
            return request(MenuRequest::Kind::MapsChanged);
        case MapEditorAction::Create:
        case MapEditorAction::Load: {
            MenuRequest result = request(MenuRequest::Kind::OpenEditor);
            result.editor = m_mapEditor.source(action);
            return result;
        }
        case MapEditorAction::Back:
            return back();
        case MapEditorAction::None:
            break;
        }
        return {};
    }

    MenuRequest Menu::updateError(const ui::UiUpdate& update) {
        if (m_error.update(update) == ErrorAction::Back) {
            return back();
        }
        return {};
    }

}
