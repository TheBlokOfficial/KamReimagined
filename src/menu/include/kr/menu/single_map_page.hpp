#pragma once

#include <kr/content/map_catalog.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/ui/widgets.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace kr::menu {

    enum class SingleMapAction : std::uint8_t { None, Start, Back };

    // The single map page: a map-type radio filter and the map names in a scrolling column list on the right,
    // the selected map's title and description on the left, Start enabled only with a selection and Back to
    // the single player page.
    class SingleMapPage {
    public:
        SingleMapPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                      const content::MapCatalog& catalog);

        [[nodiscard]] ui::ControlId list() const noexcept { return m_list; }

        [[nodiscard]] SingleMapAction update(ui::UiTree& tree, const ui::UiUpdate& update);

        // The .map file of the selected row; empty without a selection.
        [[nodiscard]] std::filesystem::path selectedMapPath() const;

    private:
        // Clicking a column sorts by it ascending, the same column again reverses; the selection stays by
        // key.
        void sortBy(ui::UiTree& tree, int column);
        void refill(ui::UiTree& tree);
        void showSelection(ui::UiTree& tree);

        std::vector<content::MapEntry> m_entries; // by catalogue index, the row key
        std::string m_authorLabel;                // T1148 and T1427, for the description
        std::string m_versionLabel;
        ui::ControlId m_radio = ui::kNoControl;
        ui::ControlId m_title = ui::kNoControl;
        ui::ControlId m_description = ui::kNoControl;
        int m_sortColumn = 2; // Remake opens sorted by title, A-Z
        bool m_sortDescending = false;
        ui::ControlId m_list = ui::kNoControl;
        ui::ControlId m_start = ui::kNoControl;
        ui::ControlId m_back = ui::kNoControl;
        int m_selected = ui::kNoListKey;
    };

}
