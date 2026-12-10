#pragma once

#include <kr/content/save_file.hpp>
#include <kr/core/logger.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/menu/save_catalog.hpp>
#include <kr/ui/popup.hpp>
#include <kr/ui/widgets.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace kr::menu {

    enum class LoadAction : std::uint8_t { None, Load, Back };

    // The Load page (Remake's layout): the saves of the saves folder in a column list, by file name until a
    // header is clicked, with Load, Delete (with a confirmation popup; the file goes to the recycle bin) and
    // Back. Saves the running game cannot load are listed in red with Load disabled. open() scans the folder
    // (headers only), so the list is as fresh as the page's last opening.
    class LoadPage {
    public:
        // `fingerprint` is the running game's content::rulesFingerprint(), empty in a silent run, where no
        // save is loadable. `lastSave` is the name selected when the page opens, if listed. `log` (which must
        // outlive the page) receives the warning when a save cannot be deleted.
        LoadPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                 std::filesystem::path savesDir, std::optional<std::uint64_t> fingerprint,
                 std::string lastSave, core::Logger& log);

        [[nodiscard]] ui::ControlId list() const noexcept { return m_list; }

        // Rescans the folder, refills the list and selects the last save again.
        void open(ui::UiTree& tree);

        [[nodiscard]] LoadAction update(ui::UiTree& tree, const ui::UiUpdate& update);

        // True while the Delete confirmation is open; the page then owns Esc.
        [[nodiscard]] bool popupOpen() const noexcept { return m_popupOpen; }

        // The file of the selected row; empty without a selection. Valid after open() and update().
        [[nodiscard]] std::filesystem::path selectedPath() const;

        // The name (file stem) of the save last asked for with Load, for the settings.
        [[nodiscard]] const std::string& lastSave() const noexcept { return m_lastSave; }

        // A save made or loaded elsewhere becomes the last one; the next open() selects it.
        void setLastSave(std::string name) { m_lastSave = std::move(name); }

    private:
        using Entry = SaveEntry;

        void scan(ui::UiTree& tree);
        void sortBy(ui::UiTree& tree, int column);
        void sortEntries();
        void refill(ui::UiTree& tree);
        void select(ui::UiTree& tree, int key);
        void deleteSelected(ui::UiTree& tree);

        core::Logger& m_log;
        std::filesystem::path m_savesDir;
        std::optional<std::uint64_t> m_fingerprint;
        std::string m_lastSave;
        std::string m_incompatibleText; // Map name cell of a save that cannot be loaded
        std::string m_unreadableText;
        std::vector<Entry> m_entries; // by the row key, in list order
        int m_sortColumn = 1;
        bool m_sortDescending = false;
        bool m_sortMarked = false; // a header was clicked since opening, so the arrow shows
        int m_selected = ui::kNoListKey;
        ui::ControlId m_list = ui::kNoControl;
        ui::ControlId m_load = ui::kNoControl;
        ui::ControlId m_delete = ui::kNoControl;
        ui::ControlId m_back = ui::kNoControl;
        ui::Popup m_popup;
        bool m_popupOpen = false;
    };

}
