#pragma once

#include <kr/data/localized_texts.hpp>
#include <kr/menu/save_catalog.hpp>
#include <kr/platform/input.hpp>
#include <kr/ui/edit_box.hpp>
#include <kr/ui/widgets.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace kr::menu {

    // The Save page of the in-game sidebar (ingame-menu.md "Save page"): the saves by name, an edit field and
    // Save. Picking a row copies its name. Save is off while the name breaks isValidSaveName, and while it
    // exists and Overwrite is off. Enter saves like the button. It lives in a panel of the caller's tree.
    class SavePage {
    public:
        SavePage() = default;
        SavePage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts);

        // Scans the folder again and presets the name; the page calls it when it opens.
        void open(ui::UiTree& tree, const std::filesystem::path& savesDir,
                  std::optional<std::uint64_t> fingerprint, std::string presetName);

        // Feeds the typed characters and editing keys to the field; call while the page is shown.
        void updateText(ui::UiTree& tree, const platform::Input& input);

        // The name the player asked to save under since the last call; none when not asked.
        [[nodiscard]] std::optional<std::string> update(ui::UiTree& tree, const ui::UiUpdate& update);

    private:
        void showName(ui::UiTree& tree);

        ui::EditBox m_edit;
        std::filesystem::path m_savesDir;
        std::string m_shownName; // the name the Overwrite checkbox was last reset for
        std::optional<std::string> m_enterRequest;
        std::vector<SaveEntry> m_entries; // by the row key
        ui::ControlId m_list = ui::kNoControl;
        ui::ControlId m_field = ui::kNoControl;
        ui::ControlId m_exists = ui::kNoControl;
        ui::ControlId m_overwrite = ui::kNoControl;
        ui::ControlId m_save = ui::kNoControl;
    };

}
