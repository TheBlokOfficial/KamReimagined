#pragma once

#include <kr/content/save_file.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/ui/widgets.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace kr::menu {

    enum class LoadAction : std::uint8_t { None, Load, Back };

    // The Load page (Remake's layout): the saves of the saves folder in a column list, newest first, with
    // Load and Back. Saves the running game cannot load are listed in red with Load disabled. open() scans
    // the folder (headers only), so the list is as fresh as the page's last opening.
    class LoadPage {
    public:
        // `fingerprint` is the running game's content::rulesFingerprint(), empty in a silent run, where no
        // save is loadable. `lastSave` is the name selected when the page opens, if listed.
        LoadPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                 std::filesystem::path savesDir, std::optional<std::uint64_t> fingerprint,
                 std::string lastSave);

        [[nodiscard]] ui::ControlId list() const noexcept { return m_list; }

        // Rescans the folder, refills the list and selects the last save again.
        void open(ui::UiTree& tree);

        [[nodiscard]] LoadAction update(ui::UiTree& tree, const ui::UiUpdate& update);

        // The file of the selected row; empty without a selection. Valid after open() and update().
        [[nodiscard]] std::filesystem::path selectedPath() const;

        // The name (file stem) of the save last asked for with Load, for the settings.
        [[nodiscard]] const std::string& lastSave() const noexcept { return m_lastSave; }

    private:
        struct Entry {
            std::filesystem::path path;
            std::string name;
            content::SaveStatus status = content::SaveStatus::Unreadable;
            std::optional<content::SaveHeader> header;
        };

        void refill(ui::UiTree& tree);
        void select(ui::UiTree& tree, int key);

        std::filesystem::path m_savesDir;
        std::optional<std::uint64_t> m_fingerprint;
        std::string m_lastSave;
        std::vector<Entry> m_entries; // by the row key, in list order
        int m_selected = ui::kNoListKey;
        ui::ControlId m_list = ui::kNoControl;
        ui::ControlId m_load = ui::kNoControl;
        ui::ControlId m_back = ui::kNoControl;
    };

}
