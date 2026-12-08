#include <kr/menu/ingame_load.hpp>
#include <kr/platform/input.hpp>

#include <utility>

namespace kr::menu {

    namespace {

        // Rows of the side page, from its top (ingame-menu.md "Load page").
        constexpr int kPageWidth = 180;
        constexpr int kListTop = 2;
        constexpr int kListHeight = 260;
        constexpr int kRowHeight = 20;
        constexpr int kInfoY = 265;
        constexpr int kInfoHeight = 32;
        constexpr int kLoadY = 300;
        constexpr int kButtonHeight = 30;
        constexpr std::uint32_t kLoadText = 320;

    }

    LoadSidebar::LoadSidebar(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts) {
        m_list = tree.addColumnList({0, kListTop, kPageWidth, kListHeight}, page);
        ui::ColumnListState& list = tree.columnList(m_list);
        list.rowHeight = kRowHeight;
        list.showHeader = false;
        list.showLines = false;
        list.columns = {{0, "", render::kNoUiSprite, ui::TextAlign::Left}};
        m_info = tree.addLabel({0, kInfoY, kPageWidth, kInfoHeight}, {}, ui::FontId::Grey, page);
        tree.control(m_info).wrap = true;
        m_load = tree.addGameButton({0, kLoadY, kPageWidth, kButtonHeight}, texts.text(kLoadText), page);
    }

    void LoadSidebar::open(ui::UiTree& tree, const std::filesystem::path& savesDir,
                           std::optional<std::uint64_t> fingerprint) {
        m_entries = SaveCatalog::scan(savesDir, fingerprint);
        ui::ColumnListState& list = tree.columnList(m_list);
        list.clear();
        list.topRow = 0;
        for (std::size_t i = 0; i < m_entries.size(); ++i) {
            const SaveEntry& entry = m_entries[i];
            list.addRow(static_cast<int>(i),
                        {entry.status == content::SaveStatus::Ok ? entry.name
                                                                 : SaveCatalog::markInvalid(entry.name)});
        }
        select(tree, ui::kNoListKey);
        tree.setKeyList(m_list); // the arrow keys move the selection and the row draws in the focused style
    }

    void LoadSidebar::select(ui::UiTree& tree, int key) {
        m_selected = key;
        tree.columnList(m_list).setSelectedKey(key);
        std::string info;
        bool loadable = false;
        if (key != ui::kNoListKey) {
            const SaveEntry& entry = m_entries[static_cast<std::size_t>(key)];
            loadable = entry.status == content::SaveStatus::Ok;
            if (entry.header) {
                info = entry.header->mapName + " " + SaveCatalog::gameTime(entry.header->gameTicks);
            }
        }
        tree.control(m_info).text = std::move(info);
        tree.control(m_load).enabled = loadable;
    }

    std::filesystem::path LoadSidebar::update(ui::UiTree& tree, const ui::UiUpdate& update) {
        for (const ui::UiListSelect& selection : update.selections) {
            if (selection.control == m_list) {
                select(tree, selection.key);
            }
        }
        if (m_selected == ui::kNoListKey || !tree.control(m_load).enabled) {
            return {};
        }
        const std::filesystem::path& selected = m_entries[static_cast<std::size_t>(m_selected)].path;
        for (const ui::UiListActivate& activate : update.activations) {
            if (activate.control == m_list) {
                return selected;
            }
        }
        for (const ui::UiClick& click : update.clicks) {
            if (click.button == platform::MouseButton::Left && click.control == m_load) {
                return selected;
            }
        }
        return {};
    }

}
