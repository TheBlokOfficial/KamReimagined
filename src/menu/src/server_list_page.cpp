#include <kr/data/own_texts.hpp>
#include <kr/menu/server_list_page.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <optional>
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
        constexpr int kNameMaxLength = 16;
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
        constexpr std::uint32_t kBackText = 232;
        constexpr std::uint32_t kNoServersText = 592;
        constexpr std::uint32_t kReadyText = 601;
        // "-", "Lobby", "Loading", "Game", by GameState.
        constexpr std::array<std::uint32_t, 4> kStateTexts = {595, 596, 597, 598};

        // guiMain sprites of the first two list columns.
        constexpr int kClientIcon = 74;
        constexpr int kDedicatedIcon = 75;
        constexpr int kLocalIcon = 79;
        constexpr int kLockIcon = 73;

        constexpr std::size_t kColumnCount = 6;
        constexpr int kStateColumn = 3; // the order before any header click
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
            case 5:
                return three(a.ping, b.ping);
            default:
                return 0;
            }
        }

        bool sameRoom(const ServerRoom& a, const ServerRoom& b) {
            return a.address == b.address && a.port == b.port && a.roomId == b.roomId;
        }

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
            const int c = compareKey(rooms[a], rooms[b], column);
            return down ? c < 0 : c > 0;
        });
        return order;
    }

    ServerListPage::ServerListPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts)
        : m_readyText(texts.text(kReadyText)), m_refreshingText(texts.text(kRefreshingText)),
          m_noServersText(texts.text(kNoServersText)) {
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
        const ui::ControlId edit = tree.addEdit({8, 30, 140, 20}, name);
        tree.setEditLimits(edit, kNameMaxLength, ui::AllowedChars::Ansi7);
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

        m_back =
            tree.addMenuButton({kLeftX, kButtonsY, kBackWidth, kButtonHeight}, texts.text(kBackText), page);
        m_refresh = tree.addMenuButton({kRefreshX, kButtonsY, kRefreshWidth, kButtonHeight},
                                       texts.text(kRefreshText), page);
        m_join =
            tree.addMenuButton({kRightX, kButtonsY, kRightWidth, kButtonHeight}, texts.text(kJoinText), page);
        setStatus(tree, m_readyText, kGreen, false);
        setRooms(tree, {});
    }

    void ServerListPage::open(ui::UiTree& tree) {
        setStatus(tree, m_readyText, kGreen, false);
        refresh(tree);
    }

    void ServerListPage::refresh(ui::UiTree& tree) {
        m_rooms.clear();
        m_selected = ui::kNoListKey;
        tree.columnList(m_list).topRow = 0;
        fillList(tree);
        ui::Control& status = tree.control(m_listStatus);
        status.text = m_refreshingText;
        status.visible = true;
        updateButtons(tree);
        setRooms(tree, {}); // no network: the poll ends at once with nothing
    }

    void ServerListPage::setRooms(ui::UiTree& tree, std::vector<ServerRoom> rooms) {
        const ServerRoom* previous = selectedRoom();
        const std::optional<ServerRoom> kept = previous != nullptr ? std::optional(*previous) : std::nullopt;
        m_rooms = std::move(rooms);
        m_selected = ui::kNoListKey;
        if (kept) {
            for (std::size_t i = 0; i < m_rooms.size(); ++i) {
                if (sameRoom(m_rooms[i], *kept)) {
                    m_selected = static_cast<int>(i);
                    break;
                }
            }
        }
        fillList(tree);
        ui::Control& status = tree.control(m_listStatus);
        status.text = m_noServersText;
        status.visible = m_rooms.empty();
        updateButtons(tree);
    }

    void ServerListPage::showMessage(ui::UiTree& tree, const std::string& text) {
        setStatus(tree, text, kYellow, false);
    }

    const ServerRoom* ServerListPage::selectedRoom() const noexcept {
        return m_selected >= 0 && static_cast<std::size_t>(m_selected) < m_rooms.size()
                   ? &m_rooms[static_cast<std::size_t>(m_selected)]
                   : nullptr;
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
            list.addRow(static_cast<int>(index),
                        {"", "", roomNameText(room), m_stateTexts[static_cast<std::size_t>(room.state)],
                         std::to_string(room.playerCount), std::to_string(room.ping)},
                        {tree.guiMain(typeIcon), room.locked ? tree.guiMain(kLockIcon) : render::kNoUiSprite},
                        {}, {0, 0, 0, 0, 0, pingColor(room.ping)});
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
        for (const ui::UiListSelect& select : update.selections) {
            if (select.control == m_list) {
                m_selected = select.key;
                updateButtons(tree);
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
                return ServerListAction::Join;
            }
        }
        if (input.wasPressed(platform::Key::F5)) {
            refresh(tree);
        }
        for (const ui::UiClick& click : update.clicks) {
            if (click.button != platform::MouseButton::Left) {
                continue;
            }
            if (click.control == m_refresh) {
                refresh(tree);
            } else if (click.control == m_back) {
                return ServerListAction::Back;
            } else if (click.control == m_create) {
                return ServerListAction::Create;
            } else if (click.control == m_find) {
                return ServerListAction::Find;
            } else if (click.control == m_join) {
                return ServerListAction::Join;
            }
        }
        return ServerListAction::None;
    }

}
