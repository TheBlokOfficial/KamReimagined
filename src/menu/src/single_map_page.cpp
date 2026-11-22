#include <kr/menu/main_page.hpp>
#include <kr/menu/single_map_page.hpp>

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

    }

    SingleMapPage::SingleMapPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                                 const content::MapCatalog& catalog) {
        addPageDecor(tree, page);
        // The list fills the space above Start; the key of a row is the map's index in the catalogue.
        m_list = tree.addColumnList({kListX, kListTop, kListWidth, kStartY - 10 - kListTop}, page);
        ui::ColumnListState& list = tree.columnList(m_list);
        // Remake's offsets 0 / 50 / 100 / 380: mode icon (empty until the list has icons), location count,
        // title, size class.
        list.columns = {{0, "", render::kNoUiSprite, ui::TextAlign::Left},
                        {50, "", render::kNoUiSprite, ui::TextAlign::Center},
                        {100, texts.text(kTitleText), render::kNoUiSprite, ui::TextAlign::Left},
                        {380, texts.text(kSizeText), render::kNoUiSprite, ui::TextAlign::Center}};
        for (const content::MapEntry& entry : catalog.maps()) {
            list.addRow(static_cast<int>(m_paths.size()), {"", std::to_string(entry.locCount), entry.name,
                                                           content::mapSizeText(entry.sizeX, entry.sizeY)});
            m_paths.push_back(entry.mapPath);
        }
        // Start (TX 231) and Back (TX 232), as the Remake page names them.
        m_start = tree.addMenuButton({kColumnX, kStartY, kColumnWidth, kButtonHeight}, texts.text(231), page);
        tree.control(m_start).enabled = false;
        m_back = tree.addMenuButton({kColumnX, kBackY, kColumnWidth, kButtonHeight}, texts.text(232), page);
    }

    SingleMapAction SingleMapPage::update(ui::UiTree& tree, const ui::UiUpdate& update) {
        for (const ui::UiListSelect& select : update.selections) {
            if (select.control == m_list) {
                m_selected = select.key;
                tree.control(m_start).enabled = true;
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
                                            : m_paths[static_cast<std::size_t>(m_selected)];
    }

}
