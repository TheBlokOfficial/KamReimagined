#include <kr/menu/main_page.hpp>
#include <kr/menu/single_map_page.hpp>

namespace kr::menu {

    namespace {

        constexpr int kColumnX = 337;
        constexpr int kColumnWidth = 350;
        constexpr int kRowTop = 340;
        constexpr int kRowPitch = 32;
        constexpr int kRowHeight = 30;
        constexpr int kStartY = 650;
        constexpr int kBackY = 690;
        // Rows end above Start; more maps than fit are cut until M6 scrolls.
        constexpr std::size_t kMaxRows = (kStartY - kRowTop) / kRowPitch;

    }

    SingleMapPage::SingleMapPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                                 const content::MapCatalog& catalog) {
        addPageDecor(tree, page);
        for (const content::MapEntry& entry : catalog.maps()) {
            if (m_rows.size() == kMaxRows) {
                break;
            }
            const int y = kRowTop + static_cast<int>(m_rows.size()) * kRowPitch;
            m_rows.push_back(tree.addMenuButton({kColumnX, y, kColumnWidth, kRowHeight}, entry.name, page));
            m_paths.push_back(entry.mapPath);
        }
        // Start (TX 231) and Back (TX 232), as the Remake page names them.
        m_start = tree.addMenuButton({kColumnX, kStartY, kColumnWidth, kRowHeight}, texts.text(231), page);
        tree.control(m_start).enabled = false;
        m_back = tree.addMenuButton({kColumnX, kBackY, kColumnWidth, kRowHeight}, texts.text(232), page);
    }

    SingleMapAction SingleMapPage::update(ui::UiTree& tree, const ui::UiUpdate& update) {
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
            for (std::size_t i = 0; i < m_rows.size(); ++i) {
                if (click.control != m_rows[i]) {
                    continue;
                }
                if (m_selected != kNoSelection) {
                    tree.control(m_rows[m_selected]).down = false;
                }
                m_selected = i;
                tree.control(m_rows[i]).down = true;
                tree.control(m_start).enabled = true;
            }
        }
        return SingleMapAction::None;
    }

    std::filesystem::path SingleMapPage::selectedMapPath() const {
        return m_selected == kNoSelection ? std::filesystem::path{} : m_paths[m_selected];
    }

}
