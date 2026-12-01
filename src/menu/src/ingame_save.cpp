#include <kr/menu/ingame_save.hpp>
#include <kr/menu/save_name.hpp>

#include <system_error>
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
        constexpr int kTitleY = -14;
        constexpr int kLabelHeight = 16;
        constexpr int kExistsY = 260;
        constexpr int kOverwriteY = 280;
        constexpr std::uint32_t kTitleText = 112;
        constexpr std::uint32_t kExistsText = 341;
        constexpr std::uint32_t kOverwriteText = 342;
        constexpr std::uint32_t kSaveText = 343;
        constexpr std::size_t kMaxNameLength = 40;
        // Characters a file name cannot hold on Windows; refused so a name never leaves the saves folder.
        constexpr const char* kForbidden = "\\/:*?\"<>|";

    }

    SavePage::SavePage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts)
        : m_edit(kMaxNameLength, kForbidden) {
        static_cast<void>(tree.addLabel({0, kTitleY, kPageWidth, kLabelHeight}, texts.text(kTitleText),
                                        ui::FontId::Outline, page, ui::TextAlign::Center));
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
        m_exists = tree.addLabel({kFieldPadding, kExistsY, kPageWidth - 2 * kFieldPadding, kLabelHeight},
                                 texts.text(kExistsText), ui::FontId::Grey, page);
        m_overwrite =
            tree.addCheckbox({kFieldPadding, kOverwriteY, kPageWidth - 2 * kFieldPadding, kLabelHeight},
                             texts.text(kOverwriteText), page);
        m_save = tree.addGameButton({0, kSaveY, kPageWidth, kButtonHeight}, texts.text(kSaveText), page);
    }

    void SavePage::open(ui::UiTree& tree, const std::filesystem::path& savesDir,
                        std::optional<std::uint64_t> fingerprint, std::string presetName) {
        m_savesDir = savesDir;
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
        m_shownName.clear();
        showName(tree);
    }

    void SavePage::updateText(ui::UiTree& tree, const platform::Input& input) {
        if (input.wasPressed(platform::Key::Enter) && tree.control(m_save).enabled) {
            m_enterRequest = m_edit.text(); // Enter saves when the Save button would
        } else if (m_edit.update(input)) {
            showName(tree);
        } else if (input.wasTyped(platform::Key::Left) || input.wasTyped(platform::Key::Right) ||
                   input.wasPressed(platform::Key::Home) || input.wasPressed(platform::Key::End)) {
            showName(tree); // the caret moved
        }
    }

    std::optional<std::string> SavePage::update(ui::UiTree& tree, const ui::UiUpdate& update) {
        if (m_enterRequest) {
            return std::exchange(m_enterRequest, std::nullopt);
        }
        for (const ui::UiCheckChange& change : update.checkChanges) {
            if (change.control == m_overwrite) {
                showName(tree);
            }
        }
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
        // The check runs on the disk, so a save made by another run or under another letter case counts too.
        const std::string& name = m_edit.text();
        const bool valid = isValidSaveName(name);
        std::error_code error;
        const bool exists = valid && std::filesystem::exists(m_savesDir / (name + ".krsave"), error);
        if (name != m_shownName) {
            tree.control(m_overwrite).value = 0; // every new name asks for Overwrite again
            m_shownName = name;
        }
        tree.control(m_exists).visible = exists;
        tree.control(m_overwrite).visible = exists;
        tree.control(m_save).enabled = valid && (!exists || tree.control(m_overwrite).value != 0);
    }

}
