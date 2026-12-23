#include <kr/menu/players_panel.hpp>
#include <kr/menu/server_list_page.hpp>
#include <kr/ui/text_layout.hpp>

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace kr::menu {

    namespace {

        // Remake's columns of the 690 px wide panel (x of the column, width).
        constexpr int kFlagX = 10;
        constexpr int kNameX = 35;
        constexpr int kNameWidth = 155;
        constexpr int kLocationX = 200;
        constexpr int kLocationWidth = 150;
        constexpr int kDownloadTextYOffset = -3; // the Grey captions sit 3 px higher in the 20 px bar
        constexpr std::uint32_t kBytesPerKb = 1024;
        constexpr int kTeamX = 360;
        constexpr int kTeamWidth = 75;
        constexpr int kColorX = 445;
        constexpr int kColorWidth = 80;
        constexpr int kReadyCenterX = 570;
        constexpr int kPingCenterX = 650;
        constexpr int kCenteredWidth = 80;
        constexpr int kRowHeight = 20;
        constexpr int kTitleY = 49;
        constexpr int kStarX = kLocationX - 25;
        constexpr int kSlotTextMinWidth = kNameWidth - 45;
        constexpr int kAllTextMinWidth = 35;
        constexpr int kColorRows = 13;
        constexpr int kLocationRows = 16; // a map has up to 16 locations plus Random and Spectate
        constexpr std::uint32_t kAllTextColor = 0xFF4AC7FFU;
        constexpr std::uint32_t kAllHoverColor = 0xFF006797U; // the "All" text under the pointer
        constexpr std::uint32_t kSlotHoverColor = 0xFF808080U;
        constexpr std::uint32_t kWhite = 0xFFFFFFFFU;

        // guiMain sprites.
        constexpr std::int32_t kLockSprite = 73;
        constexpr std::int32_t kStarSprite = 77;
        constexpr std::int32_t kClassicAiSprite = 62;
        constexpr std::int32_t kAdvancedAiSprite = 74;
        constexpr std::int32_t kColorSprite = 30;
        constexpr std::int32_t kRandomColorSprite = 31;
        constexpr std::int32_t kNotReadySprite = 32;
        constexpr std::int32_t kReadySprite = 33;
        constexpr std::int32_t kReadyWithoutMapSprite = 88;

        // Texts of the game's libx.
        constexpr std::uint32_t kHeaderPlayersText = 529;
        constexpr std::uint32_t kHeaderLocationText = 530;
        constexpr std::uint32_t kHeaderTeamText = 531;
        constexpr std::uint32_t kHeaderColorText = 532;
        constexpr std::uint32_t kHeaderReadyText = 533;
        constexpr std::uint32_t kHeaderPingText = 534;
        constexpr std::uint32_t kOpenText = 536;
        constexpr std::uint32_t kRandomText = 539;
        constexpr std::uint32_t kClosedText = 575;
        constexpr std::uint32_t kSpectateText = 772;
        constexpr std::uint32_t kAdvancedAiText = 1179;
        constexpr std::uint32_t kClassicAiText = 1219;
        constexpr std::uint32_t kOpenAllText = 1030;
        constexpr std::uint32_t kClosedAllText = 1031;
        constexpr std::uint32_t kAiAllText = 1032;
        constexpr std::uint32_t kHostDoesSetupText = 576;
        constexpr std::uint32_t kSelectText = 538;
        constexpr std::uint32_t kRandomizeText = 558;
        constexpr std::uint32_t kSpectatorsText = 778;
        constexpr std::uint32_t kKickText = 557;
        constexpr std::uint32_t kBanText = 556;
        constexpr std::uint32_t kPromoteText = 779;
        constexpr std::uint32_t kMuteText = 1094;
        constexpr std::uint32_t kUnmuteText = 1095;
        constexpr int kMenuPad = 10; // the menu is its widest text plus this

        constexpr int kCheckboxHeight = 20;
        constexpr int kCheckboxPad = 10;
        constexpr int kHalfWidth = 345; // half of the 690 px panel
        constexpr int kSpectatorsX = kHalfWidth + 50;

        int widest(const ui::UiTree& tree, const std::vector<std::string>& texts) {
            const ui::UiFont& font = tree.assets().fonts[static_cast<std::size_t>(ui::FontId::Grey)];
            int width = 0;
            if (font.font != nullptr) {
                for (const std::string& text : texts) {
                    width = std::max(width, ui::measureText(*font.font, font.atlasSet, text).width);
                }
            }
            return width;
        }

        ui::DropItem dropItem(std::string text, int tag = 0) {
            ui::DropItem item;
            item.text = std::move(text);
            item.tag = tag;
            return item;
        }

        ui::ListColumn column(int offset, bool triggersChange) {
            ui::ListColumn result;
            result.offset = offset;
            result.triggersChange = triggersChange;
            return result;
        }

        data::Rgb8 rgbOf(std::uint32_t abgr) {
            return {static_cast<std::uint8_t>(abgr & 0xFFU), static_cast<std::uint8_t>((abgr >> 8) & 0xFFU),
                    static_cast<std::uint8_t>((abgr >> 16) & 0xFFU)};
        }

        // The index of the slot-type row: Open, Closed, Classic AI, Advanced AI.
        int slotTypeRow(const LobbyPlayers& players, int row) {
            switch (players.slots[static_cast<std::size_t>(row)].kind) {
            case LobbySlotKind::Closed:
                return 1;
            case LobbySlotKind::ClassicAi:
                return 2;
            case LobbySlotKind::AdvancedAi:
                return 3;
            case LobbySlotKind::Open:
                if (row >= kLobbyPlayerSlots) {
                    return kLobbySlots - 1 - row < players.spectatorSlotsOpen ? 0 : 1;
                }
                return 0;
            case LobbySlotKind::Human:
                return 0;
            }
            return 0;
        }

    }

    PlayersPanel::PlayersPanel(ui::UiTree& tree, ui::ControlId panel, ui::ControlId bevel,
                               const data::LocalizedTexts& texts)
        : m_panel(panel), m_bevel(bevel), m_random(texts.text(kRandomText)),
          m_spectate(texts.text(kSpectateText)), m_select(texts.text(kSelectText)),
          m_menuTexts{texts.text(kKickText), texts.text(kBanText), texts.text(kPromoteText),
                      texts.text(kMuteText), texts.text(kUnmuteText)} {
        using ui::FontId;
        using ui::TextAlign;

        m_lock = tree.addImage({13, kTitleY, 12, 16}, tree.guiMain(kLockSprite), panel);
        tree.control(m_lock).visible = false;

        m_hostDoesSetup =
            tree.addCheckbox({kCheckboxPad, kCheckboxPad, kSpectatorsX - kCheckboxPad, kCheckboxHeight},
                             texts.text(kHostDoesSetupText), panel);
        m_spectators =
            tree.addCheckbox({kSpectatorsX, kCheckboxPad, kHalfWidth - 50 - kCheckboxPad, kCheckboxHeight},
                             texts.text(kSpectatorsText), panel);
        m_randomize = tree.addCheckbox({kCheckboxPad, kCheckboxPad + 18, 670, kCheckboxHeight},
                                       texts.text(kRandomizeText), panel);

        tree.addLabel({kNameX, kTitleY, kNameWidth, kRowHeight}, texts.text(kHeaderPlayersText),
                      FontId::Outline, panel);
        tree.addLabel({kLocationX, kTitleY, kLocationWidth, kRowHeight}, texts.text(kHeaderLocationText),
                      FontId::Outline, panel);
        tree.addLabel({kTeamX, kTitleY, kTeamWidth, kRowHeight}, texts.text(kHeaderTeamText), FontId::Outline,
                      panel);
        tree.addLabel({kColorX, kTitleY, kColorWidth, kRowHeight}, texts.text(kHeaderColorText),
                      FontId::Outline, panel);
        tree.addLabel({kReadyCenterX - kCenteredWidth / 2, kTitleY, kCenteredWidth, kRowHeight},
                      texts.text(kHeaderReadyText), FontId::Outline, panel, TextAlign::Center);
        tree.addLabel({kPingCenterX - kCenteredWidth / 2, kTitleY, kCenteredWidth, kRowHeight},
                      texts.text(kHeaderPingText), FontId::Outline, panel, TextAlign::Center);

        m_divide = tree.addBevel({10, divideY(0), 670, 3}, panel);
        m_star = tree.addImage({kStarX, 0, 20, 20}, tree.guiMain(kStarSprite), panel);
        tree.control(m_divide).visible = false;
        tree.control(m_star).visible = false;

        const std::vector<std::string> slotTexts = {texts.text(kOpenText), texts.text(kClosedText),
                                                    texts.text(kClassicAiText), texts.text(kAdvancedAiText)};
        const std::vector<std::string> allTexts = {texts.text(kOpenAllText), texts.text(kClosedAllText),
                                                   texts.text(kAiAllText)};
        const int slotTextWidth = std::max(kSlotTextMinWidth, widest(tree, slotTexts));
        const int allTextWidth = std::max(kAllTextMinWidth, widest(tree, allTexts));
        const std::array<std::string, 4> allOf = {allTexts[0], allTexts[1], allTexts[2], allTexts[2]};

        for (int i = 0; i < kLobbySlots; ++i) {
            Row& row = m_rows[static_cast<std::size_t>(i)];
            const int y = slotRowY(i, 0);

            row.flag = tree.addImage({kFlagX, y, 20, 20}, render::kNoUiSprite, panel);
            row.name = tree.addLabel({kNameX, y + 2, kNameWidth, kRowHeight}, "", FontId::Grey, panel);
            tree.control(row.name).visible = false;

            row.slot = tree.addDropColumns({kNameX, y, kNameWidth, kRowHeight}, panel);
            tree.control(row.slot).font = FontId::Grey;
            ui::DropColumnsState& slotBox = tree.dropColumns(row.slot);
            slotBox.listFont = FontId::Grey; // the Outline font of SetColumns is the header's only
            slotBox.autoClose = false;
            slotBox.dropWidth = slotTextWidth + 5 + allTextWidth + (allTextWidth > kAllTextMinWidth ? 7 : 0);
            slotBox.list.showHeader = false;
            slotBox.list.columns = {column(0, true), column(slotTextWidth + 5, false)};
            slotBox.list.columns[0].hoverColor = kSlotHoverColor;
            slotBox.list.columns[1].hoverColor = kAllHoverColor;
            slotBox.showWhenClosed = {true, false};
            // Only Open and Closed are offered: the AI types come with the skirmish opponent, and the list
            // keeps the width of the original, which counts the AI texts.
            constexpr int kSlotRows = 2;
            for (int k = 0; k < kSlotRows; ++k) {
                slotBox.list.addRow(
                    k, {slotTexts[static_cast<std::size_t>(k)], allOf[static_cast<std::size_t>(k)]}, {}, {},
                    {0, kAllTextColor});
            }
            slotBox.list.setSelectedKey(0);

            row.location = tree.addDropdown({kLocationX, y, kLocationWidth, kRowHeight}, panel);
            tree.control(row.location).font = FontId::Grey;
            tree.setDropdownMaxRows(row.location, kLocationRows);

            row.download = tree.addPercentBar({kLocationX, y, kLocationWidth, kRowHeight}, panel);
            ui::Control& download = tree.control(row.download);
            download.font = FontId::Grey;
            download.textYOffset = kDownloadTextYOffset;
            download.visible = false;

            row.team = tree.addDropdown({kTeamX, y, kTeamWidth, kRowHeight}, panel);
            tree.control(row.team).font = FontId::Grey;
            std::vector<ui::DropItem> teams = {dropItem("-")};
            for (int team = 1; team <= kLobbyTeams; ++team) {
                teams.push_back(dropItem(std::to_string(team)));
            }
            tree.setDropdownItems(row.team, std::move(teams));
            tree.setDropdownSelected(row.team, 0);

            row.color = tree.addDropColumns({kColorX, y, kColorWidth, kRowHeight}, panel);
            tree.control(row.color).font = FontId::Grey;
            ui::DropColumnsState& colorBox = tree.dropColumns(row.color);
            colorBox.listFont = FontId::Outline;
            colorBox.list.showHeader = false;
            colorBox.list.columns = {column(0, true)};
            colorBox.dropCount = kColorRows;

            row.ready = tree.addImage({kReadyCenterX - 8, y, 16, 16}, tree.guiMain(kNotReadySprite), panel);
            row.ping = tree.addLabel({kPingCenterX - kCenteredWidth / 2, y, kCenteredWidth, kRowHeight}, "",
                                     FontId::Metal, panel, TextAlign::Center);
        }
        m_menu = tree.addPopUpMenu(panel);
    }

    void PlayersPanel::show(ui::UiTree& tree, const LobbyPlayers& players, bool host) {
        const int spectators = spectatorCount(players);
        const int height = panelHeight(players.spectatorsAllowed);
        tree.control(m_panel).box.height = height;
        tree.control(m_bevel).box.height = height;
        tree.control(m_lock).visible = players.passwordSet;
        const std::array<std::pair<ui::ControlId, bool>, 3> checks = {
            {{m_hostDoesSetup, players.hostDoesSetup},
             {m_spectators, players.spectatorsAllowed},
             {m_randomize, players.randomizeTeamLocations}}};
        for (const auto& [id, checked] : checks) {
            ui::Control& check = tree.control(id);
            check.value = checked ? 1 : 0;
            check.enabled = host && id != m_spectators && players.saveName.empty();
        }
        ui::Control& divide = tree.control(m_divide);
        divide.visible = players.spectatorsAllowed;
        divide.box.y = divideY(spectators);

        for (int i = 0; i < kLobbySlots; ++i) {
            showRow(tree, players, host, i, spectators);
        }
        if (tree.popUpMenuOpen(m_menu) && menuRow() < 0) {
            tree.closePopUpMenu(); // its target left
        }

        const int hostRow = players.hostRow;
        ui::Control& star = tree.control(m_star);
        star.visible = hostRow >= 0 && hostRow < kLobbySlots &&
                       (hostRow < kLobbyPlayerSlots || players.spectatorsAllowed);
        if (star.visible) {
            star.box.y = slotRowY(hostRow, spectators) + 2;
        }
    }

    int PlayersPanel::menuRow() const {
        for (int i = 0; i < kLobbySlots; ++i) {
            const Row& row = m_rows[static_cast<std::size_t>(i)];
            if (row.playerId != 0 && row.playerId == m_menuPlayer && !row.actions.empty()) {
                return i;
            }
        }
        return -1;
    }

    PlayersEvent PlayersPanel::update(ui::UiTree& tree, const ui::UiUpdate& update) {
        for (const ui::UiMenuChoice& choice : update.menuChoices) {
            if (choice.control != m_menu || choice.index < 0 ||
                choice.index >= static_cast<int>(m_menuActions.size())) {
                continue;
            }
            const int row = menuRow(); // a target that left since the menu opened: nothing happens
            if (row < 0) {
                continue;
            }
            switch (m_menuActions[static_cast<std::size_t>(choice.index)]) {
            case PlayerMenuAction::Kick:
                return {PlayersEventKind::Kick, row, 0};
            case PlayerMenuAction::Ban:
                return {PlayersEventKind::Ban, row, 0};
            case PlayerMenuAction::Promote:
                return {PlayersEventKind::Promote, row, 0};
            case PlayerMenuAction::ToggleMute:
                return {PlayersEventKind::Mute, row, 0};
            }
        }
        for (const ui::UiClick& click : update.clicks) {
            for (const Row& row : m_rows) {
                if (click.control == row.flag && click.button == platform::MouseButton::Left &&
                    row.playerId != 0) {
                    openMenu(tree, row);
                }
            }
        }
        for (const ui::UiCheckChange& change : update.checkChanges) {
            const int value = change.checked ? 1 : 0;
            if (change.control == m_hostDoesSetup) {
                return {PlayersEventKind::HostDoesSetup, 0, value};
            }
            if (change.control == m_spectators) {
                return {PlayersEventKind::Spectators, 0, value};
            }
            if (change.control == m_randomize) {
                return {PlayersEventKind::Randomize, 0, value};
            }
        }
        // The "All" column never selects: its press arrives as a cell click, and the slot box closes
        // behind it like Remake's.
        for (const ui::UiDropCellClick& click : update.dropCellClicks) {
            for (int i = 0; i < kLobbySlots; ++i) {
                if (m_rows[static_cast<std::size_t>(i)].slot == click.control) {
                    tree.closeDropColumns(click.control);
                    return {PlayersEventKind::AllSlots, i, click.row};
                }
            }
        }
        for (const ui::UiDropChange& change : update.dropChanges) {
            for (int i = 0; i < kLobbySlots; ++i) {
                const Row& row = m_rows[static_cast<std::size_t>(i)];
                if (change.control == row.slot) {
                    tree.closeDropColumns(row.slot);
                    return {PlayersEventKind::SlotType, i, change.index};
                }
                if (change.control == row.team) {
                    return {PlayersEventKind::Team, i, change.index};
                }
                if (change.control == row.color) {
                    return {PlayersEventKind::Color, i, change.index};
                }
                if (change.control == row.location) {
                    // Each item's tag is its real location number (0 Random, -1 Spectate).
                    const std::vector<ui::DropItem>& items = tree.dropdownItems(row.location);
                    const bool valid = change.index >= 0 && change.index < static_cast<int>(items.size());
                    return {PlayersEventKind::Location, i,
                            valid ? items[static_cast<std::size_t>(change.index)].tag : 0};
                }
            }
        }
        return {};
    }

    void PlayersPanel::openMenu(ui::UiTree& tree, const Row& row) {
        std::vector<std::string> items;
        for (const PlayerMenuAction action : row.actions) {
            switch (action) {
            case PlayerMenuAction::Kick:
                items.push_back(m_menuTexts[0]);
                break;
            case PlayerMenuAction::Ban:
                items.push_back(m_menuTexts[1]);
                break;
            case PlayerMenuAction::Promote:
                items.push_back(m_menuTexts[2]);
                break;
            case PlayerMenuAction::ToggleMute:
                items.push_back(m_menuTexts[row.muted ? 4 : 3]);
                break;
            }
        }
        m_menuPlayer = row.playerId;
        m_menuActions = row.actions;
        const int width = widest(tree, items) + kMenuPad;
        tree.setPopUpMenuItems(m_menu, std::move(items), width);
        const ui::Box flag = tree.absoluteBox(row.flag);
        tree.openPopUpMenu(m_menu, flag.x, flag.y + flag.height);
    }

    void PlayersPanel::showRow(ui::UiTree& tree, const LobbyPlayers& players, bool host, int row,
                               int spectators) {
        const LobbySlot& slot = players.slots[static_cast<std::size_t>(row)];
        Row& ids = m_rows[static_cast<std::size_t>(row)];
        ids.actions = playerMenuActions(players, host, row);
        ids.playerId = ids.actions.empty() ? 0 : slot.playerId;
        ids.muted = slot.muted;
        const bool human = slot.kind == LobbySlotKind::Human;
        const bool ai = slot.kind == LobbySlotKind::ClassicAi || slot.kind == LobbySlotKind::AdvancedAi;
        const bool unused = slot.kind == LobbySlotKind::Open;
        const bool shown = row < kLobbyPlayerSlots || players.spectatorsAllowed;
        const int y = slotRowY(row, spectators);
        const auto place = [&](ui::ControlId id, int offset, bool visible) -> ui::Control& {
            ui::Control& control = tree.control(id);
            control.box.y = y + offset;
            control.visible = shown && visible;
            return control;
        };

        render::UiSpriteId flag = render::kNoUiSprite;
        if (human && slot.flagSprite != 0) {
            flag = tree.guiMain(slot.flagSprite);
        } else if (ai) {
            flag = tree.guiMain(slot.kind == LobbySlotKind::ClassicAi ? kClassicAiSprite : kAdvancedAiSprite);
        }
        ui::Control& flagControl = place(ids.flag, 0, true);
        flagControl.sprite = flag;
        flagControl.interactive = ids.playerId != 0;
        flagControl.imageEnabled = !slot.muted;

        ui::Control& name = place(ids.name, 2, human || (!host && !unused));
        name.text = slot.name;
        name.textColor = slot.colorAbgr != 0 ? flagTextColor(slot.colorAbgr) : kWhite;

        ui::Control& slotBox = place(ids.slot, 0, !human && (unused || host));
        slotBox.enabled = slotDropEnabled(players, host, row);
        tree.dropColumns(ids.slot).list.setSelectedKey(slotTypeRow(players, row));

        // Remake shows the bar only after the first chunk and in the location box's place.
        const bool downloading = human && slot.downloadDone > 0 && slot.downloadDone < slot.downloadTotal;
        ui::Control& download = place(ids.download, 0, downloading);
        download.percent = downloading ? static_cast<float>(static_cast<double>(slot.downloadDone) /
                                                            static_cast<double>(slot.downloadTotal))
                                       : 0.0F;
        download.leftText = std::to_string(slot.downloadDone / kBytesPerKb) + "kb ";
        download.text = "/";
        download.rightText = " " + std::to_string(slot.downloadTotal / kBytesPerKb) + "kb";

        place(ids.location, 0, !downloading).enabled = locationDropEnabled(players, host, row);
        std::vector<ui::DropItem> locations;
        if (!players.saveName.empty()) {
            locations.push_back(dropItem(m_select));
            if (human) {
                for (std::size_t i = 0; i < players.locationNames.size(); ++i) {
                    const int hand = players.locationNumbers[i];
                    ui::DropItem item = dropItem(players.locationNames[i], hand);
                    item.selectable = hand == slot.location ||
                                      std::ranges::none_of(players.slots, [hand](const LobbySlot& other) {
                                          return other.kind == LobbySlotKind::Human && other.location == hand;
                                      });
                    locations.push_back(std::move(item));
                }
            }
        } else if (unused && row >= kLobbyPlayerSlots) {
            locations.push_back(dropItem(m_spectate, -1));
        } else {
            locations.push_back(dropItem(m_random));
            if (!unused) {
                for (std::size_t i = 0; i < players.locationNames.size(); ++i) {
                    locations.push_back(dropItem(players.locationNames[i], players.locationNumbers[i]));
                }
                if (human && players.spectatorsAllowed) {
                    locations.push_back(dropItem(m_spectate, -1));
                }
            }
        }
        const auto choice = std::ranges::find(locations, slot.location, &ui::DropItem::tag);
        const int selected = choice == locations.end() ? 0 : static_cast<int>(choice - locations.begin());
        tree.setDropdownItems(ids.location, std::move(locations));
        tree.setDropdownSelected(ids.location, selected);

        place(ids.team, 0, row < kLobbyPlayerSlots && !slot.spectator).enabled =
            teamDropEnabled(players, host, row);
        tree.setDropdownSelected(ids.team, unused ? 0 : std::clamp(slot.team, 0, kLobbyTeams));

        place(ids.color, 0, true).enabled = colorDropEnabled(players, host, row);
        ui::ColumnListState& colors = tree.dropColumns(ids.color).list;
        const int colorIndex = unused ? 0 : mpColorIndex(slot.colorAbgr);
        colors.clear();
        colors.addRow(0, {""}, {tree.guiMain(kRandomColorSprite)}, {}, {kWhite});
        for (std::size_t k = 0; k < kMpColorCount; ++k) {
            const int index = static_cast<int>(k) + 1;
            const bool taken =
                std::ranges::find(players.takenColors, kMpColors[k]) != players.takenColors.end();
            const bool free =
                unused || index == colorIndex || (!taken && !colorUsedByOther(players, row, kMpColors[k]));
            colors.addRow(index, {""}, {tree.guiMain(kColorSprite)}, {}, {kMpColors[k]}, {free},
                          {rgbOf(kMpColors[k])});
        }
        colors.setSelectedKey(colorIndex);

        render::UiSpriteId ready = render::kNoUiSprite;
        if (!unused && slot.kind != LobbySlotKind::Closed) {
            int sprite = kNotReadySprite;
            if (slot.ready) {
                sprite = slot.hasMap      ? kReadySprite
                         : slot.spectator ? kReadyWithoutMapSprite
                                          : kNotReadySprite;
            }
            ready = tree.guiMain(sprite);
        }
        place(ids.ready, 0, true).sprite = ready;

        ui::Control& ping = place(ids.ping, 0, true);
        const bool pinged = human && slot.pingMs >= 0;
        ping.text = pinged ? std::to_string(slot.pingMs) : std::string{};
        ping.textColor = pinged ? pingColor(slot.pingMs) : kWhite;
    }

}
