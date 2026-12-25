#include <kr/menu/lobby_chat.hpp>
#include <kr/menu/lobby_page.hpp>
#include <kr/menu/server_list_page.hpp>

#include <algorithm>
#include <utility>

namespace kr::menu {

    namespace {

        // Remake's layout on the 1024 x 768 menu panel.
        constexpr int kTitleX = 30;
        constexpr int kTitleY = 30;
        constexpr int kTitleWidth = 690;
        constexpr int kTitleHeight = 26;
        constexpr int kPlayersY = 61;
        constexpr int kSetupX = 725;
        constexpr int kSetupWidth = 270;
        constexpr int kSetupHeight = 723;
        constexpr int kButtonsY = 723;
        constexpr int kButtonWidth = 220;
        constexpr int kButtonHeight = 30;
        constexpr int kBackX = 30;
        constexpr int kSettingsX = 265;
        constexpr int kStartX = 500;

        // Texts of the game's libx.
        constexpr std::uint32_t kDisconnectText = 352;
        constexpr std::uint32_t kHostRightsText = 567;
        constexpr std::uint32_t kBackText = 544;
        constexpr std::uint32_t kReadyText = 545;
        constexpr std::uint32_t kStartText = 547;
        constexpr std::uint32_t kSettingsText = 554;
        constexpr std::uint32_t kSpectatorsRefusedText = 781;
        constexpr std::uint32_t kKickedText = 753;
        constexpr std::uint32_t kBannedText = 766;
        constexpr std::uint32_t kPromoteRefusedText = 809;

        // The simulated missing map of developer mode: 768 kB, received 3 kB per frame.
        constexpr std::uint32_t kSimMapBytes = 786432;
        constexpr std::uint32_t kSimStepBytes = 3072;

        // `line` with its "%s" replaced by `name`.
        std::string withName(std::string line, const std::string& name) {
            if (const std::size_t at = line.find("%s"); at != std::string::npos) {
                line.replace(at, 2, name);
            }
            return line;
        }

    }

    std::string lobbyTitle(const LobbyRoom& room) {
        return room.serverName + " #" + std::to_string(room.roomIndex + 1) + "  " + room.address + " : " +
               std::to_string(room.port);
    }

    LobbyPage::LobbyPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                         const data::MenuMemory& memory, const content::MapCatalog& mpMaps,
                         const content::ImportData& importData, const content::MapPreviewRules& previewRules,
                         ChatLog& chatLog, bool developerMode)
        : m_page(page), m_chatLog(chatLog), m_startText(texts.text(kStartText)),
          m_readyText(texts.text(kReadyText)), m_disconnectText(texts.text(kDisconnectText)),
          m_spectatorsRefusedText(texts.text(kSpectatorsRefusedText)), m_kickedText(texts.text(kKickedText)),
          m_bannedText(texts.text(kBannedText)), m_promoteRefusedText(texts.text(kPromoteRefusedText)),
          m_hostRightsText(texts.text(kHostRightsText)), m_lastPassword(memory.lastPassword),
          m_developerMode(developerMode) {
        const ui::ControlId bar = tree.addPanel({kTitleX, kTitleY, kTitleWidth, kTitleHeight}, page);
        tree.addBevel({0, 0, kTitleWidth, kTitleHeight}, bar);
        m_title = tree.addLabel({10, 7, kTitleWidth - 20, 20}, "", ui::FontId::Metal, bar);

        // The Players panel's height follows its model (spectators); the Setup panel stays empty here.
        m_players = tree.addPanel({kTitleX, kPlayersY, kTitleWidth, panelHeight(false)}, page);
        m_playersBevel = tree.addBevel({0, 0, kTitleWidth, panelHeight(false)}, m_players);
        m_playersView.emplace(tree, m_players, m_playersBevel, texts);
        m_setup = tree.addPanel({kSetupX, kTitleY, kSetupWidth, kSetupHeight}, page);
        tree.addBevel({0, 0, kSetupWidth, kSetupHeight}, m_setup);
        m_setupPanel.emplace(tree, m_setup, texts, mpMaps, importData, previewRules);

        m_back =
            tree.addMenuButton({kBackX, kButtonsY, kButtonWidth, kButtonHeight}, texts.text(kBackText), page);
        m_settings = tree.addMenuButton({kSettingsX, kButtonsY, kButtonWidth, kButtonHeight},
                                        texts.text(kSettingsText), page);
        m_start = tree.addMenuButton({kStartX, kButtonsY, kButtonWidth, kButtonHeight}, m_startText, page);
        m_chat.emplace(tree, page, texts, chatLog);
        m_settingsPopup.emplace(tree, page, texts);
    }

    void LobbyPage::addChatLine(ui::UiTree& tree, int senderRow, ChatMode mode, int target,
                                std::string_view text) {
        if (senderRow >= 0 && senderRow < kLobbySlots &&
            m_playersModel.slots[static_cast<std::size_t>(senderRow)].muted) {
            return; // a muted player's lines are dropped in every mode
        }
        m_chat->addReceived(tree, m_playersModel, senderRow, mode, target, text);
    }

    void LobbyPage::addSystemLine(ui::UiTree& tree, std::string line) {
        if (m_chat) {
            m_chat->addSystemLine(tree, std::move(line));
        }
    }

    void LobbyPage::applyMutes() {
        for (LobbySlot& slot : m_playersModel.slots) {
            slot.muted = slot.kind == LobbySlotKind::Human && m_chatLog.isMuted(slot.playerId);
        }
    }

    bool LobbyPage::handlePlayerMenu(ui::UiTree& tree, const PlayersEvent& event) {
        if (event.row < 0 || event.row >= kLobbySlots) {
            return false;
        }
        const LobbySlot& slot = m_playersModel.slots[static_cast<std::size_t>(event.row)];
        const ChatName chatName{slot.name, slot.colorAbgr != 0 ? flagTextColor(slot.colorAbgr) : 0U};
        const std::string name = coloredName(chatName);
        switch (event.kind) {
        case PlayersEventKind::Mute:
            m_chatLog.toggleMute(slot.playerId);
            applyMutes();
            m_playersView->show(tree, m_playersModel, m_role == LobbyRole::Host);
            return true;
        case PlayersEventKind::Kick:
        case PlayersEventKind::Ban:
            if (m_external) {
                m_chat->addSystemLine(
                    tree, withName(event.kind == PlayersEventKind::Kick ? m_kickedText : m_bannedText, name));
            }
            return false;
        case PlayersEventKind::Promote:
            // A server's room goes to the room; one in the host's own client refuses, as Remake refuses to
            // hand the host over.
            if (m_external && !m_hostedHere) {
                return false;
            }
            if (m_external) {
                m_chat->addSystemLine(tree, m_promoteRefusedText);
            }
            return true;
        default:
            return false;
        }
    }

    void LobbyPage::open(ui::UiTree& tree, LobbyRole role, LobbyRoom room, LobbyPlayers players,
                         bool external) {
        m_external = external;
        m_hostedHere = role == LobbyRole::Host;
        m_requests.clear();
        m_chat->setExternal(external);
        m_room = std::move(room);
        m_simActive = false;
        m_playersModel = std::move(players);
        if (!m_external) {
            m_playersModel.passwordSet = !m_room.password.empty();
        }
        applyMutes();
        tree.control(m_title).text = lobbyTitle(m_room);
        const LobbyRole opened = m_external ? roleOf(m_playersModel) : role;
        applyRole(tree, opened);
        if (opened == LobbyRole::Host && role != LobbyRole::Host) {
            m_chat->addSystemLine(tree, m_hostRightsText);
        }
        showRoomSetup(tree);
        m_chat->showLatest(tree);
        refreshStart(tree);
        refreshDownload(tree);
        m_setupPanel->showOccupants(m_playersModel);
    }

    LobbyRole LobbyPage::roleOf(const LobbyPlayers& players) noexcept {
        return players.hostRow >= 0 && players.hostRow == players.myRow ? LobbyRole::Host : LobbyRole::Guest;
    }

    void LobbyPage::applyRole(ui::UiTree& tree, LobbyRole role) {
        m_role = role;
        const bool host = role == LobbyRole::Host;
        ui::Control& start = tree.control(m_start);
        start.text = host ? m_startText : m_readyText;
        start.enabled = !host;
        tree.control(m_settings).visible = host;
        m_setupPanel->setHost(tree, host);
        m_playersView->show(tree, m_playersModel, host);
    }

    void LobbyPage::showRoomSetup(ui::UiTree& tree) {
        if (m_external) {
            m_setupPanel->showRoom(tree, m_playersModel);
        }
    }

    void LobbyPage::refreshDownload(ui::UiTree& tree) {
        std::uint32_t done = 0;
        std::uint32_t total = 0;
        MapDownloadView view = m_playersModel.mapDownload;
        if (m_simActive) {
            done = m_simDone;
            total = kSimMapBytes;
            view = m_simRequested ? MapDownloadView::Bar : MapDownloadView::Button;
        } else {
            const LobbySlot& mine =
                m_playersModel
                    .slots[static_cast<std::size_t>(std::clamp(m_playersModel.myRow, 0, kLobbySlots - 1))];
            if (mine.kind == LobbySlotKind::Human) {
                done = mine.downloadDone;
                total = mine.downloadTotal;
            }
        }
        const content::MapEntry* map = m_setupPanel->selectedMap();
        m_setupPanel->showDownload(tree,
                                   !m_playersModel.mapName.empty() ? m_playersModel.mapName
                                   : map != nullptr                ? map->name
                                                                   : std::string{},
                                   done, total, view);
    }

    PlayersEvent LobbyPage::markerEvent(ui::UiTree& tree, const ui::UiUpdate& update) {
        const std::optional<int> location = m_setupPanel->clickedLocation(tree, update);
        const int row = m_playersModel.myRow;
        // The marker asks what the row's location drop-down would for the same choice.
        if (!location || !locationDropEnabled(m_playersModel, m_role == LobbyRole::Host, row) ||
            m_playersModel.slots[static_cast<std::size_t>(row)].location == *location) {
            return {};
        }
        return {PlayersEventKind::Location, row, *location};
    }

    void LobbyPage::refreshStart(ui::UiTree& tree) {
        if (m_role == LobbyRole::Host) {
            tree.control(m_start).enabled = canStartMatch(m_playersModel, m_setupPanel->selectedMap());
        }
    }

    void LobbyPage::setPlayers(ui::UiTree& tree, LobbyPlayers players) {
        m_playersModel = std::move(players);
        if (!m_external) {
            m_playersModel.passwordSet = !m_room.password.empty();
        }
        applyMutes();
        const LobbyRole derived = m_external ? roleOf(m_playersModel) : m_role;
        if (derived != m_role) {
            applyRole(tree, derived);
            if (derived == LobbyRole::Host) {
                m_chat->addSystemLine(tree, m_hostRightsText);
            }
        } else {
            m_playersView->show(tree, m_playersModel, m_role == LobbyRole::Host);
        }
        showRoomSetup(tree);
        refreshStart(tree);
        refreshDownload(tree);
        m_setupPanel->showOccupants(m_playersModel);
    }

    LobbyAction LobbyPage::update(ui::UiTree& tree, const platform::Input& input,
                                  const ui::UiUpdate& update) {
        if (m_settingsPopup->isOpen()) {
            if (m_settingsPopup->update(tree, update) == RoomSettingsEvent::Saved) {
                m_room.description = m_settingsPopup->description(tree);
                m_room.password = m_settingsPopup->password(tree);
                if (m_external) {
                    m_requests.push_back({.kind = LobbyRequest::Kind::SetPassword,
                                          .players = {},
                                          .text = m_room.password,
                                          .value = 0,
                                          .chatMode = ChatMode::All});
                } else {
                    m_playersModel.passwordSet = !m_room.password.empty();
                    m_playersView->show(tree, m_playersModel, m_role == LobbyRole::Host);
                }
                if (m_settingsPopup->remember(tree)) {
                    m_lastPassword = m_room.password;
                }
            }
            return LobbyAction::None;
        }
        const bool host = m_role == LobbyRole::Host;
        if (m_developerMode) {
            if (input.wasPressed(platform::Key::F9)) {
                m_simActive = !m_simActive;
                m_simRequested = false;
                m_simDone = 0;
            } else if (m_simActive && m_simRequested) {
                m_simDone += kSimStepBytes;
                m_simActive = m_simDone < kSimMapBytes;
            }
        }
        SetupChange setupChange = m_setupPanel->update(tree, update);
        const SetupEvent setupEvent = setupChange.event;
        if (setupEvent == SetupEvent::MapChanged) {
            m_simActive = false; // a map change ends any transfer
        } else if (setupEvent == SetupEvent::DownloadRequested) {
            m_simRequested = m_simActive;
            // The bar takes the button's place at the click; the room's next word on it overrides this.
            m_playersModel.mapDownload = MapDownloadView::Bar;
            if (m_external && !m_simActive) {
                m_requests.push_back({.kind = LobbyRequest::Kind::DownloadMap,
                                      .players = {},
                                      .text = {},
                                      .value = 0,
                                      .chatMode = ChatMode::All});
            }
        }
        refreshDownload(tree);
        if (m_external) {
            if (setupEvent == SetupEvent::MapChanged) {
                const content::MapEntry* map = m_setupPanel->selectedMap();
                m_requests.push_back({.kind = LobbyRequest::Kind::SetMap,
                                      .players = {},
                                      .text = map != nullptr ? map->name : std::string{},
                                      .value = 0,
                                      .chatMode = ChatMode::All});
            } else if (setupEvent == SetupEvent::SaveRequested) {
                m_requests.push_back({.kind = LobbyRequest::Kind::SetSave,
                                      .players = {},
                                      .text = std::move(setupChange.saveName),
                                      .value = 0,
                                      .chatMode = ChatMode::All});
            } else if (setupEvent == SetupEvent::OptionsChanged) {
                m_requests.push_back({.kind = LobbyRequest::Kind::SetOptions,
                                      .players = {},
                                      .text = {},
                                      .value = m_setupPanel->setup().speedAfterPt,
                                      .chatMode = ChatMode::All,
                                      .dynamicFog = m_setupPanel->setup().dynamicFog});
            }
            PlayersEvent event = m_playersView->update(tree, update);
            if (event.kind == PlayersEventKind::None) {
                event = markerEvent(tree, update);
            }
            if (event.kind != PlayersEventKind::None && !handlePlayerMenu(tree, event)) {
                // The control that moved goes back to the model until the room's state answers.
                m_requests.push_back({.kind = LobbyRequest::Kind::Players,
                                      .players = event,
                                      .text = {},
                                      .value = 0,
                                      .chatMode = ChatMode::All});
                m_playersView->show(tree, m_playersModel, host);
            }
            refreshStart(tree);
            m_setupPanel->showOccupants(m_playersModel);
            if (std::optional<ChatPanel::Post> post =
                    m_chat->update(tree, input, update, m_playersModel, tree.nowMs())) {
                m_requests.push_back({.kind = LobbyRequest::Kind::Chat,
                                      .players = {},
                                      .text = std::move(post->text),
                                      .value = post->target,
                                      .chatMode = post->mode});
            }
            for (const ui::UiClick& click : update.clicks) {
                if (click.button != platform::MouseButton::Left) {
                    continue;
                }
                if (click.control == m_back) {
                    return LobbyAction::Back;
                }
                if (click.control == m_settings) {
                    m_settingsPopup->open(tree, m_room.description, m_room.password, m_lastPassword);
                    return LobbyAction::None;
                }
                if (click.control == m_start && tree.control(m_start).enabled) {
                    if (host) {
                        m_requests.push_back({.kind = LobbyRequest::Kind::Start,
                                              .players = {},
                                              .text = {},
                                              .value = 0,
                                              .chatMode = ChatMode::All});
                    } else {
                        const int row = std::clamp(m_playersModel.myRow, 0, kLobbySlots - 1);
                        m_requests.push_back(
                            {.kind = LobbyRequest::Kind::SetReady,
                             .players = {},
                             .text = {},
                             .value = m_playersModel.slots[static_cast<std::size_t>(row)].ready ? 0 : 1,
                             .chatMode = ChatMode::All});
                    }
                }
            }
            return LobbyAction::None;
        }
        if (setupEvent == SetupEvent::OptionsChanged) {
            // A changed option takes back the guests' ready state; the host stays ready.
            for (int row = 0; row < kLobbySlots; ++row) {
                LobbySlot& slot = m_playersModel.slots[static_cast<std::size_t>(row)];
                if (slot.kind == LobbySlotKind::Human && !slot.spectator && row != m_playersModel.hostRow) {
                    slot.ready = false;
                }
            }
            m_playersView->show(tree, m_playersModel, host);
        }
        if (setupEvent == SetupEvent::MapChanged) {
            // A new map clears the locations the players had picked (they were numbers of the old map).
            m_setupPanel->applyMapFog(tree);
            const content::MapEntry* map = m_setupPanel->selectedMap();
            m_playersModel.locationNames = m_setupPanel->setup().locationNames;
            m_playersModel.locationNumbers = m_setupPanel->setup().locationNumbers;
            m_playersModel.mapSelected = map != nullptr && !map->texts.blockTeamSelection;
            for (LobbySlot& slot : m_playersModel.slots) {
                slot.location = slot.location > 0 ? 0 : slot.location;
                slot.hasMap = map != nullptr;
            }
            m_playersView->show(tree, m_playersModel, host);
        }
        PlayersEvent event = m_playersView->update(tree, update);
        if (event.kind == PlayersEventKind::None) {
            event = markerEvent(tree, update);
        }
        if (event.kind != PlayersEventKind::None && !handlePlayerMenu(tree, event)) {
            // Shown again even when refused, so the control that moved goes back to the model.
            if (event.kind == PlayersEventKind::Spectators && event.value == 0 &&
                spectatorCount(m_playersModel) > 0) {
                m_chat->addSystemLine(tree, m_spectatorsRefusedText);
            }
            static_cast<void>(applyPlayersEvent(m_playersModel, host, event));
            m_playersView->show(tree, m_playersModel, host);
        }
        refreshStart(tree);
        m_setupPanel->showOccupants(m_playersModel);
        static_cast<void>(m_chat->update(tree, input, update, m_playersModel, tree.nowMs()));
        for (const ui::UiClick& click : update.clicks) {
            if (click.button != platform::MouseButton::Left) {
                continue;
            }
            if (click.control == m_back) {
                return LobbyAction::Back;
            }
            if (click.control == m_settings) {
                m_settingsPopup->open(tree, m_room.description, m_room.password, m_lastPassword);
                return LobbyAction::None;
            }
        }
        return LobbyAction::None;
    }

}
