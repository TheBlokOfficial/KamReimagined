#include <kr/menu/menu.hpp>
#include <kr/ui/panel_kit.hpp>

#include <algorithm>
#include <utility>

namespace kr::menu {

    namespace {

        // The frame is drawn on every page, a little larger than the page itself (menu-shell.md). It is the
        // page's first child, so the page's own controls draw over it.
        ui::ControlId addFramedPage(ui::UiTree& tree) {
            const ui::ControlId page = ui::addPage(tree, {0, 0, kPageWidth, kPageHeight});
            const ui::ControlId frame = ui::addIcon(tree, {-18, -18, 1071, 822}, page);
            tree.control(frame).sprite = tree.guiMain(18);
            return page;
        }

    }

    Menu::Menu(ui::UiAssets assets, const data::LocalizedTexts& texts, const content::MapCatalog& maps,
               const content::MapCatalog& mpMaps, const content::ImportData& importData,
               const content::MapPreviewRules& previewRules, const data::MenuMemory& memory,
               data::Settings& settings, const LanguageList& languages, std::filesystem::path savesDir,
               std::optional<std::uint64_t> fingerprint, content::CampaignCatalog campaigns,
               std::vector<std::string> campaignImageFolders, bool unlockCampaigns,
               const data::AreaAccess& access, bool developerMode, core::Logger& log)
        : m_tree(std::move(assets)), m_background(m_tree.addImage({}, m_tree.guiMain(17))),
          m_pages{addFramedPage(m_tree), addFramedPage(m_tree), addFramedPage(m_tree), addFramedPage(m_tree),
                  addFramedPage(m_tree), addFramedPage(m_tree), addFramedPage(m_tree), addFramedPage(m_tree),
                  addFramedPage(m_tree), addFramedPage(m_tree), addFramedPage(m_tree)},
          m_main(m_tree, m_pages[0], texts, access), m_single(m_tree, m_pages[1], texts, access),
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
                  previewRules) {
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

    MenuRequest Menu::update(const platform::Input& input, platform::FramebufferSize framebuffer, int scale) {
        m_tree.setPointerScale(scale);
        place(framebuffer);
        const ui::UiUpdate update = m_tree.update(input);
        if (update.clickSound != ui::ClickSound::None) {
            m_clickSound = update.clickSound;
        }
        switch (m_current) {
        case Page::Main:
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
                return {.kind = MenuRequest::Kind::Quit, .match = {}, .language = {}, .savePath = {}};
            case MainAction::None:
                break;
            }
            break;
        case Page::SinglePlayer:
            if (input.wasPressed(platform::Key::Escape)) {
                show(Page::Main);
                break;
            }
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
                show(Page::Main);
                break;
            case SinglePlayerAction::None:
                break;
            }
            break;
        case Page::Load:
            if (input.wasPressed(platform::Key::Escape) && !m_load.popupOpen()) {
                show(Page::SinglePlayer);
                break;
            }
            switch (m_load.update(m_tree, update)) {
            case LoadAction::Load:
                return {.kind = MenuRequest::Kind::LoadSave,
                        .match = {},
                        .language = {},
                        .savePath = m_load.selectedPath()};
            case LoadAction::Back:
                show(Page::SinglePlayer);
                break;
            case LoadAction::None:
                break;
            }
            break;
        case Page::SingleMap:
            if (input.wasPressed(platform::Key::Escape)) {
                show(Page::SinglePlayer);
                break;
            }
            switch (m_singleMap.update(m_tree, update)) {
            case SingleMapAction::Start: {
                MenuRequest request{
                    .kind = MenuRequest::Kind::StartMission, .match = {}, .language = {}, .savePath = {}};
                request.match.mapPath = m_singleMap.selectedMapPath();
                request.match.fightMode = m_singleMap.selectedFightMode();
                request.match.hand = m_singleMap.selectedHand();
                request.match.color = m_singleMap.selectedColor();
                request.match.dynamicFog = m_singleMap.selectedDynamicFog(); // ADR-0029
                return request;
            }
            case SingleMapAction::Back:
                show(Page::SinglePlayer);
                break;
            case SingleMapAction::None:
                break;
            }
            break;
        case Page::Campaigns:
            if (input.wasPressed(platform::Key::Escape)) {
                show(Page::SinglePlayer);
                break;
            }
            switch (m_campaigns.update(m_tree, update)) {
            case CampaignsAction::Start:
                m_campaignMap.open(m_tree, *m_campaigns.selected());
                show(Page::CampaignMap);
                break;
            case CampaignsAction::Back:
                show(Page::SinglePlayer);
                break;
            case CampaignsAction::None:
                break;
            }
            break;
        case Page::CampaignMap:
            if (input.wasPressed(platform::Key::Escape)) {
                show(Page::Campaigns);
                break;
            }
            switch (m_campaignMap.update(m_tree, update)) {
            case CampaignMapAction::Start: {
                // The hand is the mission file's own first human one (hand left empty).
                MenuRequest request{
                    .kind = MenuRequest::Kind::StartMission, .match = {}, .language = {}, .savePath = {}};
                request.match.mapPath = m_campaignMap.selectedMapPath();
                m_startedCampaign =
                    CampaignRef{m_campaignMap.campaign()->id, m_campaignMap.selectedMission()};
                return request;
            }
            case CampaignMapAction::Back:
                show(Page::Campaigns);
                break;
            case CampaignMapAction::None:
                break;
            }
            break;
        case Page::Options:
            if (input.wasPressed(platform::Key::Escape)) {
                show(Page::Main);
                return {
                    .kind = MenuRequest::Kind::SettingsClosed, .match = {}, .language = {}, .savePath = {}};
            }
            switch (m_options.update(m_tree, update)) {
            case OptionsAction::Back:
                show(Page::Main);
                return {
                    .kind = MenuRequest::Kind::SettingsClosed, .match = {}, .language = {}, .savePath = {}};
            case OptionsAction::Language:
            case OptionsAction::FullFonts: // the same reload, on the language in use
                return {.kind = MenuRequest::Kind::LanguageChosen,
                        .match = {},
                        .language = m_options.language(),
                        .savePath = {}};
            case OptionsAction::DeveloperMode:
                return {.kind = MenuRequest::Kind::DeveloperModeChanged,
                        .match = {},
                        .language = {},
                        .savePath = {}};
            case OptionsAction::None:
                break;
            }
            break;
        case Page::ServerList:
            if (input.wasPressed(platform::Key::Escape) && !m_serverList.popupOpen()) {
                m_serverList.remember(m_tree);
                show(Page::Main);
                break;
            }
            switch (m_serverList.update(m_tree, update, input)) {
            case ServerListAction::Back:
                show(Page::Main);
                break;
            case ServerListAction::Host: {
                // No network yet: the lobby opens as a host of a room on this machine, the shell's when
                // external, else the page's own.
                const HostRequest& request = m_serverList.hostRequest();
                showLobby(LobbyRole::Host,
                          {.serverName = request.name,
                           .roomIndex = 0,
                           .address = "127.0.0.1",
                           .port = request.port,
                           .description = {},
                           .password = {}},
                          offlineLobby(m_serverList.playerName(m_tree), m_hostFlagSprite), m_externalLobby);
                if (m_externalLobby) {
                    return {.kind = MenuRequest::Kind::LobbyOpened,
                            .match = {},
                            .language = {},
                            .savePath = {},
                            .lobby = {}};
                }
                break;
            }
            case ServerListAction::None:
                break;
            }
            break;
        case Page::Lobby:
            // No Esc: as in Remake only Back leaves the lobby.
            if (m_lobby.update(m_tree, input, update) == LobbyAction::Back) {
                show(Page::ServerList);
                m_serverList.showMessage(m_tree, m_lobby.disconnectText());
                if (m_lobby.external()) {
                    // What was asked in the same frame goes nowhere: the room is dropped.
                    static_cast<void>(m_lobby.takeRequests());
                    return {.kind = MenuRequest::Kind::LobbyLeft,
                            .match = {},
                            .language = {},
                            .savePath = {},
                            .lobby = {}};
                }
            }
            if (std::vector<LobbyRequest> requests = m_lobby.takeRequests(); !requests.empty()) {
                return {.kind = MenuRequest::Kind::LobbyRequests,
                        .match = {},
                        .language = {},
                        .savePath = {},
                        .lobby = std::move(requests)};
            }
            break;
        case Page::Error:
            if (input.wasPressed(platform::Key::Escape) || m_error.update(update) == ErrorAction::Back) {
                show(Page::Main);
            }
            break;
        case Page::Loading:
        case Page::Count:
            break;
        }
        return {};
    }

}
