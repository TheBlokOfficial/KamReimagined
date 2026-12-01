#include <kr/menu/ingame_save.hpp>

#include <utility>

namespace kr::menu {

    namespace {

        // Rows of the side page, from its top (ingame-menu.md "Save page").
        constexpr int kPageWidth = 180;
        constexpr int kListTop = 4;
        constexpr int kListHeight = 220;
        constexpr int kRowHeight = 20;
        constexpr int kFieldY = 235;
        constexpr int kFieldHeight = 20;
        constexpr int kFieldPadding = 4;
        constexpr int kSaveY = 300;
        constexpr int kButtonHeight = 30;
        constexpr std::uint32_t kSaveText = 112;
        constexpr std::size_t kMaxNameLength = 40;
        // Characters a file name cannot hold on Windows; refused so a name never leaves the saves folder.
        constexpr const char* kForbidden = "\\/:*?\"<>|";

    }

    SavePage::SavePage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts)
        : m_edit(kMaxNameLength, kForbidden) {
        m_list = tree.addColumnList({0, kListTop, kPageWidth, kListHeight}, page);
        ui::ColumnListState& list = tree.columnList(m_list);
        list.rowHeight = kRowHeight;
        list.showHeader = false;
        list.showLines = false;
        list.columns = {{0, "", render::kNoUiSprite, ui::TextAlign::Left}};
        static_cast<void>(tree.addBevel({0, kFieldY, kPageWidth, kFieldHeight}, page));
        m_field =
            tree.addLabel({kFieldPadding, kFieldY + 2, kPageWidth - 2 * kFieldPadding, kFieldHeight - 2}, {},
                          ui::FontId::Grey, page);
        m_save = tree.addGameButton({0, kSaveY, kPageWidth, kButtonHeight}, texts.text(kSaveText), page);
    }

    void SavePage::open(ui::UiTree& tree, const std::filesystem::path& savesDir,
                        std::optional<std::uint64_t> fingerprint, std::string presetName) {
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
        list.setSelectedKey(ui::kNoListKey);
        m_edit.setText(std::move(presetName));
        showName(tree);
    }

    void SavePage::updateText(ui::UiTree& tree, const platform::Input& input) {
        if (m_edit.update(input)) {
            showName(tree);
        } else if (input.wasTyped(platform::Key::Left) || input.wasTyped(platform::Key::Right) ||
                   input.wasPressed(platform::Key::Home) || input.wasPressed(platform::Key::End)) {
            showName(tree); // the caret moved
        }
    }

    std::optional<std::string> SavePage::update(ui::UiTree& tree, const ui::UiUpdate& update) {
        for (const ui::UiListSelect& selection : update.selections) {
            if (selection.control == m_list && selection.key != ui::kNoListKey) {
                m_edit.setText(m_entries[static_cast<std::size_t>(selection.key)].name);
                showName(tree);
            }
        }
        for (const ui::UiClick& click : update.clicks) {
            if (click.button == platform::MouseButton::Left && click.control == m_save &&
                tree.control(m_save).enabled) {
                return m_edit.text();
            }
        }
        return std::nullopt;
    }

    void SavePage::showName(ui::UiTree& tree) {
        tree.control(m_field).text = m_edit.display();
        tree.control(m_save).enabled = !m_edit.text().empty();
    }

}
