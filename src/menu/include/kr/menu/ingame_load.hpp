#pragma once

#include <kr/data/localized_texts.hpp>
#include <kr/menu/save_catalog.hpp>
#include <kr/ui/widgets.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>

namespace kr::menu {

    // The Load page of the in-game sidebar (ingame-menu.md "Load page"): the saves by name in a 180 wide
    // list, a line with the map and game time of the selected one, and Load; a double click loads too. Saves
    // the running game cannot load are red with Load disabled. It lives in a panel of the caller's tree.
    class LoadSidebar {
    public:
        LoadSidebar() = default;
        LoadSidebar(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts);

        // Scans the folder again and clears the selection; the page calls it when it opens.
        void open(ui::UiTree& tree, const std::filesystem::path& savesDir,
                  std::optional<std::uint64_t> fingerprint);

        // The file the player asked to load since the last call; empty when none.
        [[nodiscard]] std::filesystem::path update(ui::UiTree& tree, const ui::UiUpdate& update);

    private:
        void select(ui::UiTree& tree, int key);

        std::vector<SaveEntry> m_entries; // by the row key
        int m_selected = ui::kNoListKey;
        ui::ControlId m_list = ui::kNoControl;
        ui::ControlId m_info = ui::kNoControl;
        ui::ControlId m_load = ui::kNoControl;
    };

}
