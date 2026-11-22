#include <kr/menu/main_page.hpp>
#include <kr/menu/single_map_page.hpp>

#include <algorithm>
#include <numeric>
#include <string>

namespace kr::menu {

    namespace {

        constexpr int kColumnX = 337;
        constexpr int kColumnWidth = 350;
        // Remake's list is half the page wide (472 of 1024), which its column offsets need.
        constexpr int kListX = 276;
        constexpr int kListWidth = 472;
        constexpr int kListTop = 340;
        constexpr int kButtonHeight = 30;
        constexpr int kStartY = 650;
        constexpr int kBackY = 690;
        constexpr int kTitleText = 287; // TX_MENU_MAP_TITLE, the header of the name column
        constexpr int kSizeText = 288;  // TX_MENU_MAP_SIZE
        constexpr int kBuildIcon = 42;  // rxGui: build-mode map, also the header glyph of that column
        constexpr int kFightIcon = 28;  // rxGui: fight-mode map
        constexpr int kCountGlyph = 31; // rxGui: header glyph of the location count

    }

    SingleMapPage::SingleMapPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                                 const content::MapCatalog& catalog) {
        addPageDecor(tree, page);
        // The list fills the space above Start; the key of a row is the map's index in the catalogue.
        m_list = tree.addColumnList({kListX, kListTop, kListWidth, kStartY - 10 - kListTop}, page);
        ui::ColumnListState& list = tree.columnList(m_list);
        // Remake's offsets 0 / 50 / 100 / 380: mode icon, location count,
        // title, size class.
        list.columns = {
            {0, "", tree.gui(kBuildIcon), ui::TextAlign::Left}, // Remake's header glyph is the build icon
            {50, "", tree.gui(kCountGlyph), ui::TextAlign::Center},
            {100, texts.text(kTitleText), render::kNoUiSprite, ui::TextAlign::Left},
            {380, texts.text(kSizeText), render::kNoUiSprite, ui::TextAlign::Center}};
        list.subTextColumn = 2; // the map's small description
        m_entries = catalog.maps();
        refill(tree); // the catalogue's A-Z order is Remake's default sort
        // Start (TX 231) and Back (TX 232), as the Remake page names them.
        m_start = tree.addMenuButton({kColumnX, kStartY, kColumnWidth, kButtonHeight}, texts.text(231), page);
        tree.control(m_start).enabled = false;
        m_back = tree.addMenuButton({kColumnX, kBackY, kColumnWidth, kButtonHeight}, texts.text(232), page);
    }

    void SingleMapPage::refill(ui::UiTree& tree) {
        // Ascending is the visible order Remake gives a first click: build before fight, few to many
        // locations, A-Z (the catalogue order), small to large.
        std::vector<int> order(m_entries.size());
        std::iota(order.begin(), order.end(), 0);
        const auto value = [this](int index) {
            const content::MapEntry& e = m_entries[static_cast<std::size_t>(index)];
            switch (m_sortColumn) {
            case 0:
                return static_cast<std::int64_t>(e.fightMode);
            case 1:
                return static_cast<std::int64_t>(e.locCount);
            case 3:
                return static_cast<std::int64_t>(e.sizeX) * e.sizeY;
            default:
                return static_cast<std::int64_t>(index);
            }
        };
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
            return m_sortDescending ? value(a) > value(b) : value(a) < value(b);
        });
        ui::ColumnListState& list = tree.columnList(m_list);
        list.clear();
        for (const int index : order) {
            const content::MapEntry& entry = m_entries[static_cast<std::size_t>(index)];
            const render::UiSpriteId icon = tree.gui(entry.fightMode ? kFightIcon : kBuildIcon);
            list.addRow(index,
                        {"", std::to_string(entry.locCount), entry.name,
                         content::mapSizeText(entry.sizeX, entry.sizeY)},
                        {icon}, content::mapSubText(entry.texts.smallDesc));
        }
        list.sortColumn = m_sortColumn;
        list.sortDescending = m_sortDescending;
        if (list.selectedRow() >= 0) {
            list.scrollIntoView(list.selectedRow(), tree.control(m_list).box.height);
        }
    }

    void SingleMapPage::sortBy(ui::UiTree& tree, int column) {
        m_sortDescending = column == m_sortColumn && !m_sortDescending;
        m_sortColumn = column;
        refill(tree);
    }

    SingleMapAction SingleMapPage::update(ui::UiTree& tree, const ui::UiUpdate& update) {
        for (const ui::UiListSelect& select : update.selections) {
            if (select.control == m_list) {
                m_selected = select.key;
                tree.control(m_start).enabled = true;
            }
        }
        for (const ui::UiHeaderClick& click : update.headerClicks) {
            if (click.control == m_list) {
                sortBy(tree, click.column);
            }
        }
        // A double-click or Enter on a row is Start, which a disabled Start ignores.
        for (const ui::UiListActivate& activate : update.activations) {
            if (activate.control == m_list && tree.control(m_start).enabled) {
                return SingleMapAction::Start;
            }
        }
        for (const ui::UiClick& click : update.clicks) {
            if (click.button != platform::MouseButton::Left) {
                continue;
            }
            if (click.control == m_start) {
                return SingleMapAction::Start;
            }
            if (click.control == m_back) {
                return SingleMapAction::Back;
            }
        }
        return SingleMapAction::None;
    }

    std::filesystem::path SingleMapPage::selectedMapPath() const {
        return m_selected == ui::kNoListKey ? std::filesystem::path{}
                                            : m_entries[static_cast<std::size_t>(m_selected)].mapPath;
    }

}
