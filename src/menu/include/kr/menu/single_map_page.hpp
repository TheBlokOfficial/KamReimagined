#pragma once

#include <kr/content/map_catalog.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/ui/widgets.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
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

        // The location (hand) chosen in the Start location dropdown; empty without a valid choice.
        [[nodiscard]] std::optional<std::uint8_t> selectedHand() const;

    private:
        // Fills the Start location dropdown for the selected map (or empties it) and sets Start.
        void showLocations(ui::UiTree& tree);
        void updateStart(ui::UiTree& tree);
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
        ui::ControlId m_location = ui::kNoControl;
        std::string m_locationFormat;      // T561 "Location %d"
        std::vector<std::uint8_t> m_hands; // the location behind each dropdown row
        int m_chosen = -1;                 // the selected dropdown row
        ui::ControlId m_start = ui::kNoControl;
        ui::ControlId m_back = ui::kNoControl;
        int m_selected = ui::kNoListKey;
    };

}
