#include <kr/data/own_texts.hpp>
#include <kr/menu/player_name.hpp>
#include <kr/menu/server_list_page.hpp>
#include <kr/menu/server_port.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <limits>
#include <string>
#include <utility>

namespace kr::menu {

    namespace {

        // Remake's layout on the 1024 x 768 menu panel: a left block 45..665 and a right column 675..995.
        constexpr int kLeftX = 45;
        constexpr int kLeftWidth = 620;
        constexpr int kRightX = 675;
        constexpr int kRightWidth = 320;
        constexpr int kAnnouncementY = 45;
        constexpr int kAnnouncementHeight = 189;
        constexpr int kAnnouncementRow = 16;
        constexpr int kNamePanelHeight = 120;
        constexpr int kCreateY = 170;
        constexpr int kFindY = 204;
        constexpr int kListY = 240;
        constexpr int kListHeight = 465;
        constexpr int kListRowHeight = 20;
        constexpr int kListHeaderHeight = 24;
        constexpr int kButtonsY = 720;
        constexpr int kButtonHeight = 30;
        constexpr int kBackWidth = 220;
        constexpr int kRefreshX = 275;
        constexpr int kRefreshWidth = 390;
        // The status line of the list, a box centred on the list's middle a little above it.
        constexpr int kListStatusX = 205;
        constexpr int kListStatusY = 460;
        constexpr int kListStatusWidth = 300;

        constexpr std::uint32_t kGreen = 0xFF00C000U;
        constexpr std::uint32_t kYellow = 0xFF07FFFFU;
        constexpr std::uint32_t kOrange = 0xFF0099FFU;
        constexpr std::uint32_t kRed = 0xFF0707FFU;

        // Texts of the game's libx.
        constexpr std::uint32_t kPlayerNameText = 500;
        constexpr std::uint32_t kStatusText = 501;
        constexpr std::uint32_t kCreateText = 502;
        constexpr std::uint32_t kFindText = 509;
        constexpr std::uint32_t kNameHeaderText = 518;
        constexpr std::uint32_t kStateHeaderText = 519;
        constexpr std::uint32_t kPlayersHeaderText = 520;
        constexpr std::uint32_t kPingHeaderText = 521;
        constexpr std::uint32_t kRefreshText = 522;
        constexpr std::uint32_t kJoinText = 525;
        constexpr std::uint32_t kRefreshingText = 528;
        constexpr std::uint32_t kConnectionFailedText = 351;
        constexpr std::uint32_t kConnectingText = 526;
        constexpr std::uint32_t kNameBlankText = 348;
        constexpr std::uint32_t kNameTooLongText = 349;
        constexpr std::uint32_t kNameIllegalText = 350;
        constexpr std::uint32_t kNameReservedText = 1255;
        constexpr std::uint32_t kOpenSlotText = 536;
        constexpr std::uint32_t kClassicAiPlayerText = 1219;
        constexpr std::uint32_t kAdvancedAiPlayerText = 1179;
        constexpr std::uint32_t kBackText = 232;
        constexpr std::uint32_t kNoServersText = 592;
        constexpr std::uint32_t kReadyText = 601;
        constexpr std::uint32_t kDetailsHeaderText = 523;
        constexpr std::uint32_t kPlayerListText = 524;
        constexpr std::uint32_t kGameInfoText = 594;
        constexpr std::uint32_t kMapText = 1102;
        constexpr std::uint32_t kClosedText = 575;
        constexpr std::uint32_t kAdvancedAiText = 1180;
        constexpr std::uint32_t kClassicAiText = 1181;
        // Very easy to Very hard, by Difficulty from VeryEasy.
        constexpr std::array<std::uint32_t, 7> kDifficultyTexts = {1359, 1358, 1174, 1175, 1176, 1360, 1361};

        // The details panel: a column of text starting 8 px in, and the player slots from y 170.
        constexpr int kDetailsX = 8;
        constexpr int kDetailsWidth = 304;
        constexpr int kSlotY = 170;
        constexpr int kSlotHeight = 20;
        constexpr std::uint32_t kInfoGrey = 0xFFA0A0A0U;
        // Remake's guiMain sprites of the panel's icons.
        constexpr int kHostIcon = 77;
        constexpr int kSpectatorIcon = 86;
        constexpr int kWonIcon = 8;
        constexpr int kLostIcon = 87;
        constexpr int kClassicAiIcon = 62;
        constexpr int kAdvancedAiIcon = 74;
        constexpr int kHostX = 241;
        constexpr int kHostXWithResult = 266; // moved right of the won or lost icon
        // "-", "Lobby", "Loading", "Game", by GameState.
        constexpr std::array<std::uint32_t, 4> kStateTexts = {595, 596, 597, 598};

        // guiMain sprites of the first two list columns.
        constexpr int kClientIcon = 74;
        constexpr int kDedicatedIcon = 75;
        constexpr int kLocalIcon = 79;
        constexpr int kLockIcon = 73;

        constexpr std::size_t kColumnCount = 6;
        constexpr int kStateColumn = 3; // the order before any header click
        constexpr int kPingColumn = 5;
        constexpr std::array<int, kColumnCount> kColumnOffsets = {0, 20, 40, 350, 480, 565};

        std::string lowerAscii(std::string text) {
            std::ranges::transform(text, text.begin(), [](char c) {
                return static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            });
            return text;
        }

        // Negative when `a` shows first in the first-click direction of `column`, positive when later.
        int compareKey(const ServerRoom& a, const ServerRoom& b, int column) {
            const auto three = [](auto x, auto y) { return x < y ? -1 : (y < x ? 1 : 0); };
            // Lobby, Loading, Game, then None.
            const auto stateKey = [](GameState s) {
                return s == GameState::None ? 3 : static_cast<int>(s) - 1;
            };
            switch (column) {
            case 0:
                return three(static_cast<int>(a.type), static_cast<int>(b.type));
            case 1:
                return three(a.locked ? 0 : 1, b.locked ? 0 : 1);
            case 2:
                return three(lowerAscii(a.name), lowerAscii(b.name));
            case 3:
                return three(stateKey(a.state), stateKey(b.state));
            case 4:
                return three(b.playerCount, a.playerCount); // most first
            case kPingColumn:
                return three(a.ping, b.ping);
            default:
                return 0;
            }
        }

        bool sameRoom(const ServerRoom& a, const ServerRoom& b) {
            if (a.address != b.address) {
                return false;
            }
            if (a.beaconInstanceId || b.beaconInstanceId) {
                return a.beaconInstanceId == b.beaconInstanceId;
            }
            return a.port == b.port && a.roomId == b.roomId;
        }

    }

    std::uint32_t flagTextColor(std::uint32_t colorAbgr) {
        const double r = static_cast<double>(colorAbgr & 0xFFU) / 255.0;
        const double g = static_cast<double>((colorAbgr >> 8) & 0xFFU) / 255.0;
        const double b = static_cast<double>((colorAbgr >> 16) & 0xFFU) / 255.0;
        const double high = std::max({r, g, b});
        const double low = std::min({r, g, b});
        const double delta = high - low;
        double hue = 0.0; // in sixths of the colour wheel
        if (delta > 0.0) {
            if (high == r) {
                hue = (g - b) / delta;
            } else if (high == g) {
                hue = 2.0 + (b - r) / delta;
            } else {
                hue = 4.0 + (r - g) / delta;
            }
            if (hue < 0.0) {
                hue += 6.0;
            }
        }
        const double saturation = std::min(high > 0.0 ? delta / high : 0.0, 0.93);
        const double brightness = std::min(std::max(high + 0.1, 0.2), 1.0);
        const auto channel = [&](double offset) {
            double k = std::fmod(offset + hue, 6.0);
            k = std::min({k, 4.0 - k, 1.0});
            const double value = brightness * (1.0 - saturation * std::max(k, 0.0));
            return static_cast<std::uint32_t>(std::lround(value * 255.0));
        };
        return (colorAbgr & 0xFF000000U) | channel(5.0) | (channel(3.0) << 8) | (channel(1.0) << 16);
    }

    namespace {

        // Delphi's FormatFloat('#.#'): one decimal, no trailing zero, no leading zero below one.
        std::string speedText(float speed) {
            const long tenths = std::lround(static_cast<double>(speed) * 10.0);
            std::string text = tenths >= 10 ? std::to_string(tenths / 10) : std::string();
            if (tenths % 10 != 0) {
                text += "." + std::to_string(tenths % 10);
            }
            return text.empty() ? "0" : text;
        }

        constexpr std::array<std::uint32_t, 8> kDifficultyColors = {0xFFD0D0D0U, 0xFF00F000U, 0xFF00C000U,
                                                                    0xFF00FFBBU, 0xFF07FFFFU, 0xFF0099FFU,
                                                                    0xFF0060FFU, 0xFF0707FFU};

    }

    std::string peaceText(int minutes, float speedPeace, float speedAfter) {
        return std::to_string(minutes) + "pt x" + speedText(speedPeace) + " x" + speedText(speedAfter);
    }

    std::string gameTimeText(int seconds) {
        if (seconds < 0) {
            return {};
        }
        const auto two = [](int value) { return (value < 10 ? "0" : "") + std::to_string(value); };
        return two(seconds / 3600) + ":" + two(seconds / 60 % 60) + ":" + two(seconds % 60);
    }

    std::string mapNameText(const std::string& name, Difficulty difficulty,
                            const std::string& difficultyText) {
        if (difficulty == Difficulty::None) {
            return name;
        }
        // The text tag takes the colour as BBGGRR.
        char tag[8];
        std::snprintf(tag, sizeof tag, "%06X",
                      kDifficultyColors[static_cast<std::size_t>(difficulty)] & 0xFFFFFFU);
        return name + " [$" + tag + "]( " + difficultyText + " )[]";
    }

    std::vector<std::size_t> playerListOrder(const std::vector<RoomPlayer>& players) {
        std::vector<std::size_t> order(players.size());
        for (std::size_t i = 0; i < order.size(); ++i) {
            order[i] = i;
        }
        std::ranges::stable_sort(order, [&](std::size_t a, std::size_t b) {
            if (players[a].spectator != players[b].spectator) {
                return !players[a].spectator;
            }
            return players[a].team < players[b].team;
        });
        return order;
    }

    std::string roomNameText(const ServerRoom& room) {
        return room.roomCount > 1 ? room.name + " #" + std::to_string(room.roomId + 1) : room.name;
    }

    std::uint32_t pingColor(int ping) noexcept {
        if (ping < 300) {
            return kGreen;
        }
        if (ping < 600) {
            return kYellow;
        }
        return ping < 1000 ? kOrange : kRed;
    }

    std::vector<std::size_t> sortedRoomOrder(const std::vector<ServerRoom>& rooms, int column, bool down) {
        std::vector<std::size_t> order(rooms.size());
        for (std::size_t i = 0; i < order.size(); ++i) {
            order[i] = i;
        }
        std::ranges::stable_sort(order, [&](std::size_t a, std::size_t b) {
            const bool aLocal = rooms[a].type == ServerType::Local;
            const bool bLocal = rooms[b].type == ServerType::Local;
            if (aLocal != bLocal) {
                return aLocal;
            }
            if (column == kPingColumn && rooms[a].ping.has_value() != rooms[b].ping.has_value()) {
                return rooms[a].ping.has_value();
            }
            const int c = compareKey(rooms[a], rooms[b], column);
            return down ? c < 0 : c > 0;
        });
        return order;
    }

    ServerListPage::ServerListPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                                   const data::MenuMemory& memory)
        : m_classicAiText(texts.text(kClassicAiText)), m_advancedAiText(texts.text(kAdvancedAiText)),
          m_closedText(texts.text(kClosedText)), m_readyText(texts.text(kReadyText)),
          m_refreshingText(texts.text(kRefreshingText)), m_noServersText(texts.text(kNoServersText)),
          m_connectionFailedText(texts.text(kConnectionFailedText, texts.text(data::kTextNoNetwork))),
          m_connectingText(texts.text(kConnectingText)),
          m_reservedNames{texts.text(kClosedText), texts.text(kOpenSlotText),
                          texts.text(kClassicAiPlayerText), texts.text(kAdvancedAiPlayerText)},
          m_nameBlankText(texts.text(kNameBlankText)), m_nameReservedText(texts.text(kNameReservedText)),
          m_nameTooLongText(texts.text(kNameTooLongText)), m_nameIllegalText(texts.text(kNameIllegalText)),
          m_remembered(memory), m_windows(tree, page, texts) {
        m_windows.setFields(tree, memory);
        m_difficultyTexts.emplace_back();
        for (const std::uint32_t id : kDifficultyTexts) {
            m_difficultyTexts.push_back(texts.text(id));
        }
        for (const std::uint32_t id : kStateTexts) {
            m_stateTexts.push_back(texts.text(id));
        }
        // Announcements: there is no master server to read them from.
        const ui::ControlId announcement =
            tree.addMemo({kLeftX, kAnnouncementY, kLeftWidth, kAnnouncementHeight}, ui::FontId::Grey, page,
                         kAnnouncementRow);
        tree.setMemoText(announcement, texts.text(data::kTextMasterServerOffline));

        // The player's name and the connection status.
        const ui::ControlId name =
            tree.addPanel({kRightX, kAnnouncementY, kRightWidth, kNamePanelHeight}, page);
        tree.addBevel({0, 0, kRightWidth, kNamePanelHeight}, name);
        tree.addLabel({8, 10, 304, 20}, texts.text(kPlayerNameText), ui::FontId::Outline, name);
        m_playerName = tree.addEdit({8, 30, 140, 20}, name);
        tree.setEditLimits(m_playerName, kPlayerNameMaxLength, ui::AllowedChars::Ansi7);
        tree.setEditText(m_playerName, memory.playerName);
        tree.addLabel({8, 60, 304, 20}, texts.text(kStatusText), ui::FontId::Outline, name);
        m_status = tree.addLabel({8, 80, 304, 36}, "", ui::FontId::Grey, name);
        tree.control(m_status).wrap = true;

        m_create = tree.addMenuButton({kRightX, kCreateY, kRightWidth, kButtonHeight},
                                      texts.text(kCreateText), page);
        m_find =
            tree.addMenuButton({kRightX, kFindY, kRightWidth, kButtonHeight}, texts.text(kFindText), page);

        m_list = tree.addColumnList({kLeftX, kListY, kLeftWidth, kListHeight}, page);
        tree.control(m_list).font = ui::FontId::Metal;
        ui::ColumnListState& list = tree.columnList(m_list);
        list.rowHeight = kListRowHeight;
        list.headerHeight = kListHeaderHeight;
        list.showLines = false;
        list.hintWhenShort = true;
        const std::array<std::string, kColumnCount> headers = {"",
                                                               "",
                                                               texts.text(kNameHeaderText),
                                                               texts.text(kStateHeaderText),
                                                               texts.text(kPlayersHeaderText),
                                                               texts.text(kPingHeaderText)};
        for (std::size_t i = 0; i < kColumnCount; ++i) {
            // The two icon columns carry no text; centring keeps the icon in the middle.
            list.columns.push_back({kColumnOffsets[i], headers[i], render::kNoUiSprite,
                                    i < 2 ? ui::TextAlign::Center : ui::TextAlign::Left});
        }
        m_listStatus = tree.addLabel({kListStatusX, kListStatusY, kListStatusWidth, 20}, "", ui::FontId::Grey,
                                     page, ui::TextAlign::Center);

        buildDetails(tree, texts, page);

        m_back =
            tree.addMenuButton({kLeftX, kButtonsY, kBackWidth, kButtonHeight}, texts.text(kBackText), page);
        m_refresh = tree.addMenuButton({kRefreshX, kButtonsY, kRefreshWidth, kButtonHeight},
                                       texts.text(kRefreshText), page);
        m_join =
            tree.addMenuButton({kRightX, kButtonsY, kRightWidth, kButtonHeight}, texts.text(kJoinText), page);
        setStatus(tree, m_readyText, kGreen, false);
        setRooms(tree, {});
    }

    void ServerListPage::buildDetails(ui::UiTree& tree, const data::LocalizedTexts& texts,
                                      ui::ControlId page) {
        tree.addBevel({kRightX, kListY, kRightWidth, kListHeight}, page);
        const ui::ControlId panel = tree.addPanel({kRightX, kListY, kRightWidth, kListHeight}, page);
        const auto label = [&](ui::Box box, std::string text, ui::FontId font, ui::TextAlign align,
                               std::uint32_t color = ui::kWhite) {
            const ui::ControlId id = tree.addLabel(box, std::move(text), font, panel, align);
            tree.control(id).textColor = color;
            return id;
        };
        Details& d = m_details;
        d.header = label({kDetailsX, 6, kDetailsWidth, 20}, texts.text(kDetailsHeaderText),
                         ui::FontId::Outline, ui::TextAlign::Center);
        d.gameInfo = label({kDetailsX, 30, kDetailsWidth, 20}, texts.text(kGameInfoText), ui::FontId::Outline,
                           ui::TextAlign::Left);
        d.description = label({kDetailsX, 50, kDetailsWidth, 40}, "", ui::FontId::Metal, ui::TextAlign::Left);
        tree.control(d.description).wrap = true;
        tree.control(d.description).maxLines = 2;
        d.peace =
            label({kDetailsX, 90, kDetailsWidth, 20}, "", ui::FontId::Metal, ui::TextAlign::Left, kInfoGrey);
        d.gameTime =
            label({kDetailsX, 90, kDetailsWidth, 20}, "", ui::FontId::Metal, ui::TextAlign::Right, kInfoGrey);
        d.mapHeader = label({kDetailsX, 110, kDetailsWidth, 20}, texts.text(kMapText) + ":",
                            ui::FontId::Outline, ui::TextAlign::Left);
        d.mapName = label({kDetailsX, 130, kDetailsWidth, 20}, "", ui::FontId::Metal, ui::TextAlign::Left);
        d.playerHeader = label({kDetailsX, 150, kDetailsWidth, 20}, texts.text(kPlayerListText),
                               ui::FontId::Outline, ui::TextAlign::Left);
        d.teamHeader = label({206, 150, 150, 20}, "Team", ui::FontId::Outline, ui::TextAlign::Left);
        d.host = tree.addImage({kHostX, kSlotY - 1, 14, 15}, tree.guiMain(kHostIcon), panel);
        for (std::size_t i = 0; i < kSlotCount; ++i) {
            const int y = kSlotY + kSlotHeight * static_cast<int>(i);
            DetailSlot& slot = d.slots[i];
            slot.name = label({30, y, 170, 20}, "", ui::FontId::Metal, ui::TextAlign::Left);
            slot.team = label({216, y, 20, 20}, "", ui::FontId::Metal, ui::TextAlign::Left);
            slot.icon = tree.addImage({kDetailsX, y, 16, 11}, render::kNoUiSprite, panel);
            slot.spectator = tree.addImage({210, y + 1, 16, 11}, render::kNoUiSprite, panel);
            slot.result = tree.addImage({kHostX, y - 1, 16, 16}, render::kNoUiSprite, panel);
        }
        showDetails(tree);
    }

    void ServerListPage::showDetails(ui::UiTree& tree) {
        const ServerRoom* room = selectedRoom();
        const bool shown = room != nullptr && (room->detailsKnown || !room->info.players.empty());
        const GameInfo empty;
        const GameInfo& info = shown ? room->info : empty;
        const auto setText = [&](ui::ControlId id, std::string text) {
            ui::Control& c = tree.control(id);
            c.text = std::move(text);
            c.strike = false;
        };
        Details& d = m_details;
        for (const ui::ControlId id : {d.header, d.gameInfo, d.mapHeader, d.playerHeader, d.teamHeader}) {
            tree.control(id).visible = shown;
        }
        setText(d.description, info.description);
        setText(d.peace, shown ? peaceText(info.peacetimeMinutes, info.speedPeace, info.speedAfter) : "");
        setText(d.gameTime, gameTimeText(info.gameTimeSeconds));
        setText(d.mapName, mapNameText(info.mapName, info.difficulty,
                                       m_difficultyTexts[static_cast<std::size_t>(info.difficulty)]));
        tree.control(d.host).visible = false;
        const std::vector<std::size_t> order = playerListOrder(info.players);
        for (std::size_t i = 0; i < kSlotCount; ++i) {
            const DetailSlot& slot = d.slots[i];
            const RoomPlayer* player = i < order.size() ? &info.players[order[i]] : nullptr;
            std::string name;
            std::string team;
            int icon = 0;
            if (player != nullptr) {
                switch (player->kind) {
                case PlayerKind::Human:
                    name = player->name;
                    icon = player->flagSprite;
                    break;
                case PlayerKind::ClassicAi:
                    name = m_classicAiText;
                    icon = kClassicAiIcon;
                    break;
                case PlayerKind::AdvancedAi:
                    name = m_advancedAiText;
                    icon = kAdvancedAiIcon;
                    break;
                case PlayerKind::Closed:
                    name = m_closedText;
                    break;
                }
                if (player->kind != PlayerKind::Closed && !player->spectator) {
                    team = player->team == 0 ? "-" : std::to_string(player->team);
                }
            }
            setText(slot.name, std::move(name));
            setText(slot.team, std::move(team));
            ui::Control& nameLabel = tree.control(slot.name);
            nameLabel.textColor = player != nullptr ? flagTextColor(player->colorAbgr) : ui::kWhite;
            nameLabel.strike = player != nullptr && !player->connected;
            ui::Control& iconImage = tree.control(slot.icon);
            iconImage.sprite = icon != 0 ? tree.guiMain(icon) : render::kNoUiSprite;
            iconImage.enabled = player == nullptr || player->connected; // a dimmed flag
            const bool human = player != nullptr && player->kind == PlayerKind::Human;
            tree.control(slot.spectator).sprite =
                human && player->spectator ? tree.guiMain(kSpectatorIcon) : render::kNoUiSprite;
            const PlayerResult result = player != nullptr ? player->result : PlayerResult::None;
            tree.control(slot.result).sprite = result == PlayerResult::Won    ? tree.guiMain(kWonIcon)
                                               : result == PlayerResult::Lost ? tree.guiMain(kLostIcon)
                                                                              : render::kNoUiSprite;
            if (human && player->host) {
                ui::Control& host = tree.control(d.host);
                host.visible = true;
                host.box.x = result == PlayerResult::None ? kHostX : kHostXWithResult;
                host.box.y = kSlotY + kSlotHeight * static_cast<int>(i) - 1;
            }
        }
    }

    void ServerListPage::open(ui::UiTree& tree) {
        // The fields start from the remembered values, so what was typed and not kept is gone.
        tree.setEditText(m_playerName, m_remembered.playerName);
        m_windows.setFields(tree, m_remembered);
        // A join through the Find window leaves it open, so it must be closed on re-entering the page.
        m_windows.close(tree);
        setStatus(tree, m_readyText, kGreen, false);
        refresh(tree);
    }

    void ServerListPage::storeFields(const ui::UiTree& tree, data::MenuMemory& memory) const {
        memory.playerName = tree.editText(m_playerName);
        memory.serverName = m_windows.serverName(tree);
        memory.serverPort = m_windows.serverPort(tree);
        memory.findAddress = m_windows.findAddress(tree);
        memory.findPort = m_windows.findPort(tree);
        memory.findRoom = m_windows.findRoom(tree);
    }

    void ServerListPage::remember(const ui::UiTree& tree) {
        storeFields(tree, m_remembered);
    }

    void ServerListPage::refresh(ui::UiTree& tree) {
        tree.columnList(m_list).topRow = 0;
        ui::Control& status = tree.control(m_listStatus);
        status.text = m_refreshingText;
        status.visible = true;
        setRooms(tree, {});
    }

    void ServerListPage::setRooms(ui::UiTree& tree, std::vector<ServerRoom> rooms) {
        std::vector<int> keys;
        keys.reserve(rooms.size());
        // The widget also uses the key for double-clicks. Reusing an index after a row disappears
        // could turn a click on its replacement into a join.
        for (const ServerRoom& room : rooms) {
            const auto previous = std::ranges::find_if(
                m_rooms, [&](const ServerRoom& candidate) { return sameRoom(candidate, room); });
            if (previous != m_rooms.end()) {
                keys.push_back(m_roomKeys[static_cast<std::size_t>(previous - m_rooms.begin())]);
                continue;
            }
            int key;
            do {
                key = m_nextRoomKey;
                m_nextRoomKey = key == std::numeric_limits<int>::max() ? 0 : key + 1;
            } while (std::ranges::find(m_roomKeys, key) != m_roomKeys.end());
            keys.push_back(key);
        }
        m_rooms = std::move(rooms);
        m_roomKeys = std::move(keys);
        if (selectedRoom() == nullptr) {
            m_selected = ui::kNoListKey;
        }
        fillList(tree);
        ui::Control& status = tree.control(m_listStatus);
        status.text = m_noServersText;
        status.visible = m_rooms.empty();
        updateButtons(tree);
        showDetails(tree);
    }

    void ServerListPage::showMessage(ui::UiTree& tree, const std::string& text) {
        setStatus(tree, text, kYellow, false);
    }

    const ServerRoom* ServerListPage::selectedRoom() const noexcept {
        const auto key = std::ranges::find(m_roomKeys, m_selected);
        return key == m_roomKeys.end() ? nullptr
                                       : &m_rooms[static_cast<std::size_t>(key - m_roomKeys.begin())];
    }

    void ServerListPage::setStatus(ui::UiTree& tree, const std::string& text, std::uint32_t color,
                                   bool busy) {
        ui::Control& status = tree.control(m_status);
        status.text = text;
        status.textColor = color;
        m_busy = busy;
        updateButtons(tree);
    }

    void ServerListPage::updateButtons(ui::UiTree& tree) {
        tree.control(m_create).enabled = !m_busy;
        tree.control(m_find).enabled = !m_busy;
        tree.control(m_join).enabled = !m_busy && selectedRoom() != nullptr;
        m_windows.setBusy(tree, m_busy);
    }

    ServerListAction ServerListPage::updateWindows(ui::UiTree& tree, const ui::UiUpdate& update) {
        const WindowEvent event = m_windows.update(tree, update);
        switch (event) {
        case WindowEvent::HostLocal:
        case WindowEvent::HostInternet: {
            // An empty or invalid port field falls back to the default, and the field shows what is used.
            const std::string port = portFieldText(m_windows.serverPort(tree));
            m_windows.setServerPort(tree, port);
            remember(tree);
            if (!nameAccepted(tree)) {
                m_windows.close(tree);
                return ServerListAction::None;
            }
            m_hostRequest = {m_windows.serverName(tree), parsePort(port).value_or(kDefaultServerPort),
                             event == WindowEvent::HostInternet};
            m_windows.close(tree);
            return ServerListAction::Host;
        }
        case WindowEvent::Connect: {
            m_windows.setFindPort(tree, portFieldText(m_windows.findPort(tree)));
            JoinTarget target{.address = m_windows.findAddress(tree),
                              .port = parsePort(m_windows.findPort(tree)).value_or(kDefaultServerPort),
                              .roomId = roomFromText(m_windows.findRoom(tree))};
            if (attemptJoin(tree, std::move(target))) {
                return ServerListAction::Join;
            }
            break;
        }
        case WindowEvent::PasswordCancel:
            setStatus(tree, m_readyText, kGreen, false);
            return ServerListAction::PasswordCancel;
        case WindowEvent::PasswordOk:
            // The window is closed but its field keeps the text until the next open.
            m_joinPassword = m_windows.password(tree);
            return ServerListAction::PasswordJoin;
        case WindowEvent::Closed:
        case WindowEvent::None:
            break;
        }
        return ServerListAction::None;
    }

    bool ServerListPage::nameAccepted(ui::UiTree& tree) {
        const std::string& name = tree.editText(m_playerName);
        std::string message;
        switch (validatePlayerName(name, m_reservedNames)) {
        case NameError::None:
            return true;
        case NameError::Blank:
            message = m_nameBlankText;
            break;
        case NameError::Reserved:
            message = m_nameReservedText;
            if (const std::size_t at = message.find("%s"); at != std::string::npos) {
                message.replace(at, 2, name);
            }
            break;
        case NameError::TooLong:
            message = m_nameTooLongText;
            if (const std::size_t at = message.find("%d"); at != std::string::npos) {
                message.replace(at, 2, std::to_string(kPlayerNameMaxLength));
            }
            break;
        case NameError::Illegal:
            message = m_nameIllegalText;
            break;
        }
        setStatus(tree, message, kYellow, false);
        return false;
    }

    bool ServerListPage::attemptJoin(ui::UiTree& tree, JoinTarget target) {
        remember(tree);
        if (!nameAccepted(tree)) {
            return false;
        }
        m_joinTarget = std::move(target);
        setStatus(tree, m_connectingText, kGreen, true);
        return true;
    }

    void ServerListPage::showJoinFailure(ui::UiTree& tree, const std::string& reason) {
        m_windows.close(tree);
        std::string text = m_connectionFailedText;
        if (const std::size_t at = text.find("%s"); at != std::string::npos) {
            text.replace(at, 2, reason);
        }
        setStatus(tree, text, kYellow, false);
    }

    ServerListAction ServerListPage::joinSelected(ui::UiTree& tree) {
        const ServerRoom* room = selectedRoom();
        if (room == nullptr) {
            return ServerListAction::None;
        }
        return attemptJoin(tree, {.address = room->address, .port = room->port, .roomId = room->roomId})
                   ? ServerListAction::Join
                   : ServerListAction::None;
    }

    void ServerListPage::fillList(ui::UiTree& tree) {
        ui::ColumnListState& list = tree.columnList(m_list);
        list.clear();
        const bool sorted = m_sortColumn >= 0;
        for (const std::size_t index :
             sortedRoomOrder(m_rooms, sorted ? m_sortColumn : kStateColumn, !sorted || m_sortDown)) {
            const ServerRoom& room = m_rooms[index];
            const int typeIcon = room.type == ServerType::Local       ? kLocalIcon
                                 : room.type == ServerType::Dedicated ? kDedicatedIcon
                                                                      : kClientIcon;
            list.addRow(m_roomKeys[index],
                        {"", "", roomNameText(room), m_stateTexts[static_cast<std::size_t>(room.state)],
                         std::to_string(room.playerCount),
                         room.ping ? std::to_string(*room.ping) : std::string{}},
                        {tree.guiMain(typeIcon), room.locked ? tree.guiMain(kLockIcon) : render::kNoUiSprite},
                        {}, {0, 0, 0, 0, 0, room.ping ? pingColor(*room.ping) : 0U});
        }
        list.sortColumn = m_sortColumn;
        list.sortDescending = m_sortDown;
        list.setSelectedKey(m_selected);
        const int height = tree.control(m_list).box.height;
        if (list.selectedRow() >= 0) {
            list.scrollIntoView(list.selectedRow(), height);
        } else {
            list.scrollTo(list.topRow, height);
        }
    }

    ServerListAction ServerListPage::update(ui::UiTree& tree, const ui::UiUpdate& update,
                                            const platform::Input& input) {
        if (m_windows.isOpen()) {
            return updateWindows(tree, update);
        }
        for (const ui::UiListSelect& select : update.selections) {
            if (select.control == m_list) {
                m_selected = select.key;
                updateButtons(tree);
                showDetails(tree);
            }
        }
        for (const ui::UiHeaderClick& click : update.headerClicks) {
            if (click.control != m_list) {
                continue;
            }
            // The same column reverses, a new one starts in the first-click direction.
            m_sortDown = click.column == m_sortColumn ? !m_sortDown : true;
            m_sortColumn = click.column;
            fillList(tree);
        }
        for (const ui::UiListActivate& activate : update.activations) {
            if (activate.control == m_list && tree.control(m_join).enabled) {
                return joinSelected(tree);
            }
        }
        if (input.wasPressed(platform::Key::F5)) {
            refresh(tree);
            return ServerListAction::Refresh;
        }
        for (const ui::UiClick& click : update.clicks) {
            if (click.button != platform::MouseButton::Left) {
                continue;
            }
            if (click.control == m_refresh) {
                refresh(tree);
                return ServerListAction::Refresh;
            } else if (click.control == m_back) {
                remember(tree);
                return ServerListAction::Back;
            } else if (click.control == m_create) {
                m_windows.open(tree, ServerWindow::Create);
            } else if (click.control == m_find) {
                m_windows.open(tree, ServerWindow::Find);
            } else if (click.control == m_join) {
                return joinSelected(tree);
            }
        }
        return ServerListAction::None;
    }

}
