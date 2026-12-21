#include <kr/menu/chat_panel.hpp>
#include <kr/menu/server_list_page.hpp>
#include <kr/ui/text_layout.hpp>

#include <algorithm>
#include <utility>

namespace kr::menu {

    namespace {

        constexpr int kPlayersTop = 61; // the players panel the memo sits under
        constexpr int kMemoGap = 5;
        constexpr int kButtonMinWidth = 80;
        constexpr int kButtonPadding = 10;
        constexpr int kEditGap = 4;
        constexpr int kFrameWidth = 2;
        constexpr std::uint32_t kTeamOutline = 0xFF66FF66U;
        constexpr std::uint32_t kWhisperOutline = 0xFF00B9FFU;

        // Texts of the game's libx.
        constexpr std::uint32_t kAllText = 578;
        constexpr std::uint32_t kTeamText = 579;
        constexpr std::uint32_t kWhisperText = 765;
        constexpr std::uint32_t kSpectatorsText = 794;
        constexpr std::uint32_t kNotConnectedText = 1025;

        ChatName nameOf(const LobbySlot& slot) {
            return {slot.name, slot.colorAbgr != 0 ? flagTextColor(slot.colorAbgr) : 0U};
        }

        bool isHuman(const LobbyPlayers& players, int row) {
            return row >= 0 && row < kLobbySlots &&
                   players.slots[static_cast<std::size_t>(row)].kind == LobbySlotKind::Human;
        }

        ChatName nameInRow(const LobbyPlayers& players, int row) {
            return row >= 0 && row < kLobbySlots ? nameOf(players.slots[static_cast<std::size_t>(row)])
                                                 : ChatName{};
        }

    }

    ChatLabels chatLabels(const data::LocalizedTexts& texts) {
        return {texts.text(kAllText), texts.text(kTeamText), texts.text(kSpectatorsText),
                texts.text(kWhisperText)};
    }

    std::string formatReceivedLine(const LobbyPlayers& players, int senderRow, ChatMode mode, int target,
                                   std::string_view text, const ChatLabels& labels) {
        return formatPost(mode, nameInRow(players, senderRow), nameInRow(players, target), text, labels);
    }

    ChatPanel::ChatPanel(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                         ChatLog& log)
        : ChatPanel(tree, page, texts, &log, Placement{}) {
    }

    ChatPanel::ChatPanel(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                         const Placement& placement)
        : ChatPanel(tree, page, texts, nullptr, placement) {
    }

    ChatPanel::ChatPanel(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                         ChatLog* log, const Placement& placement)
        : m_place(placement), m_log(log), m_labels(chatLabels(texts)),
          m_notConnectedText(texts.text(kNotConnectedText)) {
        m_memo = tree.addMemo({m_place.left, m_place.memoTop, m_place.width, m_place.memoHeight},
                              ui::FontId::Arial, page);
        m_button = tree.addFlatButton({m_place.left, m_place.postY, kButtonMinWidth, m_place.postHeight},
                                      render::kNoUiSprite, page);
        tree.control(m_button).font = ui::FontId::Grey;
        m_edit = tree.addEdit({m_place.left + kButtonMinWidth + kEditGap, m_place.postY,
                               m_place.width - kButtonMinWidth - kEditGap, m_place.postHeight},
                              page);
        ui::Control& edit = tree.control(m_edit);
        edit.font = ui::FontId::Arial;
        edit.markup = ui::MarkupMode::Show;
        tree.setEditLimits(m_edit, ui::UiTree::kEditDefaultMax, ui::AllowedChars::Chat);
        m_frame = tree.addFrame(edit.box, page);
        ui::Control& frame = tree.control(m_frame);
        frame.frameWidth = kFrameWidth;
        frame.visible = false;
        m_menu = tree.addPopUpMenu(page, ui::PopUpMode::ActOnMouseDownNMove);
    }

    void ChatPanel::bind(ChatLog& log) noexcept {
        m_log = &log;
    }

    void ChatPanel::resize(ui::UiTree& tree, int memoHeight, int postY) {
        ui::Control& memo = tree.control(m_memo);
        ui::ColumnListState& scroll = tree.columnList(m_memo);
        const bool atBottom = scroll.topRow == scroll.maxTopRow(memo.box.height);
        m_place.memoHeight = memoHeight;
        m_place.postY = postY;
        memo.box.height = memoHeight;
        if (atBottom) {
            tree.scrollMemoDown(m_memo);
        } else {
            scroll.scrollTo(scroll.topRow, memoHeight);
        }
        tree.control(m_button).box.y = postY;
        tree.control(m_edit).box.y = postY;
        tree.control(m_frame).box.y = postY;
    }

    void ChatPanel::setTextActions(ui::UiTree& tree, bool enabled) {
        tree.setMemoSelectable(m_memo, enabled);
        m_recallHistory = enabled;
    }

    void ChatPanel::showLatest(ui::UiTree& tree) {
        // The log may have been cleared or filled elsewhere since the memo last showed it.
        tree.setMemoText(m_memo, m_log->text());
        tree.setEditText(m_edit, m_log->unsent);
        tree.scrollMemoDown(m_memo);
    }

    void ChatPanel::refreshMemo(ui::UiTree& tree) {
        tree.setMemoText(m_memo, m_log->text());
        tree.scrollMemoDown(m_memo);
    }

    void ChatPanel::addSystemLine(ui::UiTree& tree, std::string line) {
        appendLine(tree, std::move(line));
    }

    void ChatPanel::appendLine(ui::UiTree& tree, std::string line) {
        if (m_log->addLine(line)) {
            tree.setMemoText(m_memo, m_log->text());
            tree.scrollMemoDown(m_memo);
        } else {
            tree.appendMemoLine(m_memo, line);
        }
    }

    void ChatPanel::layout(ui::UiTree& tree, const LobbyPlayers& players) {
        const LobbySlot& me =
            players.slots[static_cast<std::size_t>(std::clamp(players.myRow, 0, kLobbySlots - 1))];
        const bool lost = (m_log->mode == ChatMode::Team && me.team == 0) ||
                          (m_log->mode == ChatMode::Spectators && !me.spectator) ||
                          (m_log->mode == ChatMode::Whisper && (!isHuman(players, m_log->whisperTarget) ||
                                                                m_log->whisperTarget == players.myRow));
        if (lost) {
            m_log->mode = ChatMode::All;
            m_log->whisperTarget = -1;
        }

        std::string caption;
        std::uint32_t outline = 0;
        switch (m_log->mode) {
        case ChatMode::All:
            caption = m_labels.all;
            break;
        case ChatMode::Team:
            caption = std::string(kChatTeamTag) + m_labels.team;
            outline = kTeamOutline;
            break;
        case ChatMode::Spectators:
            caption = std::string(kChatTeamTag) + m_labels.spectators;
            outline = kTeamOutline;
            break;
        case ChatMode::Whisper:
            m_log->whisperName = nameOf(players.slots[static_cast<std::size_t>(m_log->whisperTarget)]);
            caption = coloredName(m_log->whisperName);
            outline = kWhisperOutline;
            break;
        }
        if (caption != m_caption) {
            m_caption = caption;
            const ui::UiFont& font = tree.assets().fonts[static_cast<std::size_t>(ui::FontId::Grey)];
            const int textWidth =
                font.font != nullptr ? ui::measureText(*font.font, font.atlasSet, caption).width : 0;
            const int buttonWidth = std::max(kButtonMinWidth, textWidth + kButtonPadding);
            ui::Control& button = tree.control(m_button);
            button.text = std::move(caption);
            button.box.width = buttonWidth;
            ui::Control& edit = tree.control(m_edit);
            edit.box.x = m_place.left + buttonWidth + kEditGap;
            edit.box.width = m_place.width - buttonWidth - kEditGap;
            ui::Control& frame = tree.control(m_frame);
            frame.box = edit.box;
            frame.visible = outline != 0;
            frame.frameColor = outline;
        }

        if (m_place.memoHeight > 0) {
            return; // a fixed memo
        }
        const int memoTop = kPlayersTop + panelHeight(players.spectatorsAllowed) + kMemoGap;
        ui::Control& memo = tree.control(m_memo);
        if (memo.box.y != memoTop) {
            memo.box.y = memoTop;
            memo.box.height = m_place.postY - 2 - memoTop;
            tree.setMemoText(m_memo, m_log->text());
            tree.scrollMemoDown(m_memo);
        }
    }

    void ChatPanel::openMenu(ui::UiTree& tree, const LobbyPlayers& players) {
        const LobbySlot& me =
            players.slots[static_cast<std::size_t>(std::clamp(players.myRow, 0, kLobbySlots - 1))];
        std::vector<std::string> items{m_labels.all};
        m_menuTags = {kMenuAll};
        if (me.team != 0) {
            items.push_back(std::string(kChatTeamTag) + m_labels.team);
            m_menuTags.push_back(kMenuTeam);
        }
        if (me.spectator) {
            items.push_back(std::string(kChatTeamTag) + m_labels.spectators);
            m_menuTags.push_back(kMenuSpectators);
        }
        for (int row = 0; row < kLobbySlots; ++row) {
            if (row != players.myRow && isHuman(players, row)) {
                items.push_back(coloredName(nameOf(players.slots[static_cast<std::size_t>(row)])));
                m_menuTags.push_back(row);
            }
        }
        const int height = static_cast<int>(items.size()) * ui::UiTree::kPopUpRowHeight;
        tree.setPopUpMenuItems(m_menu, std::move(items), m_place.menuWidth);
        const ui::Box button = tree.absoluteBox(m_button);
        tree.openPopUpMenu(m_menu, button.x, button.y - height);
    }

    void ChatPanel::addReceived(ui::UiTree& tree, const LobbyPlayers& players, int senderRow, ChatMode mode,
                                int target, std::string_view text) {
        appendLine(tree, formatReceivedLine(players, senderRow, mode, target, text, m_labels));
    }

    std::optional<ChatPanel::Post> ChatPanel::post(ui::UiTree& tree, const LobbyPlayers& players,
                                                   std::int64_t nowMs) {
        const std::string text = tree.editText(m_edit);
        if (!m_log->canPost(text, nowMs)) {
            return std::nullopt;
        }
        static_cast<void>(m_log->post(text, nowMs));
        if (m_external) {
            tree.setEditText(m_edit, "");
            return Post{m_log->mode, m_log->mode == ChatMode::Whisper ? m_log->whisperTarget : -1, text};
        }
        const LobbySlot& me =
            players.slots[static_cast<std::size_t>(std::clamp(players.myRow, 0, kLobbySlots - 1))];
        const ChatName recipient = m_log->mode == ChatMode::Whisper
                                       ? nameOf(players.slots[static_cast<std::size_t>(m_log->whisperTarget)])
                                       : ChatName{};
        appendLine(tree, formatPost(m_log->mode, nameOf(me), recipient, text, m_labels));
        tree.scrollMemoDown(m_memo);
        tree.setEditText(m_edit, "");
        return std::nullopt;
    }

    std::optional<ChatPanel::Post> ChatPanel::update(ui::UiTree& tree, const platform::Input& input,
                                                     const ui::UiUpdate& update, const LobbyPlayers& players,
                                                     std::int64_t nowMs) {
        std::optional<Post> posted;
        for (const ui::UiMenuChoice& choice : update.menuChoices) {
            if (choice.control != m_menu || choice.index < 0 ||
                choice.index >= static_cast<int>(m_menuTags.size())) {
                continue;
            }
            const int tag = m_menuTags[static_cast<std::size_t>(choice.index)];
            m_log->mode = tag == kMenuAll          ? ChatMode::All
                          : tag == kMenuTeam       ? ChatMode::Team
                          : tag == kMenuSpectators ? ChatMode::Spectators
                                                   : ChatMode::Whisper;
            m_log->whisperTarget = tag >= 0 ? tag : -1;
        }
        const bool enter = tree.focusedEdit() == m_edit && input.wasPressed(platform::Key::Enter);
        bool discarded = false;
        if (enter && m_log->mode == ChatMode::Whisper && !isHuman(players, m_log->whisperTarget)) {
            // Sending the text to everyone instead would publish a private message.
            std::string line = m_notConnectedText;
            if (const std::size_t at = line.find("%s"); at != std::string::npos) {
                line.replace(at, 2, coloredName(m_log->whisperName));
            }
            appendLine(tree, std::move(line));
            m_log->mode = ChatMode::All;
            m_log->whisperTarget = -1;
            tree.setEditText(m_edit, "");
            discarded = true;
        }
        layout(tree, players);

        for (const ui::UiClick& click : update.clicks) {
            if (click.control == m_button && click.button == platform::MouseButton::Left) {
                openMenu(tree, players);
            }
        }
        if (tree.focusedEdit() == m_edit) {
            if (enter) {
                if (!discarded) {
                    posted = post(tree, players, nowMs);
                }
            } else if (m_recallHistory && input.wasPressed(platform::Key::Up)) {
                if (std::optional<std::string> older = m_log->historyOlder()) {
                    tree.setEditText(m_edit, std::move(*older));
                }
            } else if (m_recallHistory && input.wasPressed(platform::Key::Down)) {
                if (std::optional<std::string> newer = m_log->historyNewer()) {
                    tree.setEditText(m_edit, std::move(*newer));
                }
            }
        }
        m_log->unsent = tree.editText(m_edit);
        return posted;
    }

}
