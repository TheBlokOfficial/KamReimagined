#pragma once

#include <kr/content/map_catalog.hpp>
#include <kr/content/map_preview.hpp>
#include <kr/content/match_assembly.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/data/settings.hpp>
#include <kr/ui/widgets.hpp>

#include <array>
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
    // the single player page. A map is selected whenever the list shows one: the one remembered for the map
    // type, else the first. Only a map the player picks or starts is remembered.
    class SingleMapPage {
    public:
        // `previewRules` are what the map preview needs to read a .dat (copied).
        SingleMapPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                      const content::MapCatalog& catalog, const content::ImportData& importData,
                      const content::MapPreviewRules& previewRules, const data::MenuMemory& memory);

        // The radio and the map remembered per radio, for the shell to store.
        [[nodiscard]] const data::MenuMemory& memory() const noexcept { return m_memory; }

        [[nodiscard]] ui::ControlId list() const noexcept { return m_list; }

        [[nodiscard]] SingleMapAction update(ui::UiTree& tree, const ui::UiUpdate& update);

        // The .map file of the selected row; empty without a selection.
        [[nodiscard]] std::filesystem::path selectedMapPath() const;
        [[nodiscard]] bool selectedFightMode() const;

        // The location (hand) chosen in the Start location dropdown; empty without a valid choice.
        [[nodiscard]] std::optional<std::uint8_t> selectedHand() const;

        // The flag colour picked in the Color dropdown; empty while the map's own colour (row 0) is chosen or
        // the dropdown is disabled.
        [[nodiscard]] std::optional<data::Rgb8> selectedColor() const { return m_chosenColor; }

        // The "Dynamic fog" checkbox (ADR-0029); reset to the map type's default when a map is selected.
        [[nodiscard]] bool selectedDynamicFog() const noexcept { return m_fogDynamic; }

        // Call when the page is shown: scrolls the selected map into view and requests its preview again, as
        // the shared image may have been replaced.
        void open(ui::UiTree& tree);

        // Copies the preview once per update or opening, at one pixel per tile, with its location markers.
        // Returns empty when the view is hidden or the image has already been sent for this update.
        [[nodiscard]] std::optional<content::MapPreviewImage> takePreview();

    private:
        // Renders the preview of the selected map for the chosen location and colour, or hides it. The
        // parsed .map is kept per path, so a location or colour change re-reads only the small .dat.
        void showPreview(ui::UiTree& tree);
        // Makes dropdown row `index` the chosen location and refreshes what depends on it.
        void chooseLocation(ui::UiTree& tree, int index);
        // Fills the Color dropdown for the chosen location and keeps its row.
        void showColors(ui::UiTree& tree);
        // Fills the Start location dropdown for the selected map (or empties it) and sets Start.
        void showLocations(ui::UiTree& tree);
        void updateStart(ui::UiTree& tree);
        // The flags of the other locations in the Allies and Enemies rows, for the chosen location.
        void showAlliances(ui::UiTree& tree);
        // A location's flag colour: its .dat colour, else the default of its index. A palette index is
        // resolved through pal0.bbm when the game loaded it.
        [[nodiscard]] data::Rgb8 locationColor(const content::LocationColor& color, std::size_t loc) const;
        // Clicking a column sorts by it ascending, the same column again reverses; the selection stays by
        // key.
        void sortBy(ui::UiTree& tree, int column);
        void refill(ui::UiTree& tree);
        // Fills the list for the chosen radio, selects the map remembered for it, else the first, and shows
        // it.
        void restoreSelection(ui::UiTree& tree);
        void scrollToSelection(ui::UiTree& tree);
        // Makes the selected map the remembered one of the chosen radio. Needs a selection.
        void rememberSelected();
        void showSelection(ui::UiTree& tree);

        std::array<data::Rgb8, content::kMaxPlayers> m_defaultColors;
        std::optional<data::Palette> m_palette;
        data::MenuMemory m_memory;
        content::MapPreviewRules m_previewRules;
        ui::ControlId m_previewView = ui::kNoControl;
        std::filesystem::path m_previewMapPath; // the map held in m_previewSource
        std::optional<content::MapPreviewSource> m_previewSource;
        content::MapPreviewImage m_preview;
        bool m_previewPending = false;
        std::array<std::vector<ui::ControlId>, 2> m_flags; // allies, enemies
        std::vector<content::MapEntry> m_entries;          // by catalogue index, the row key
        std::string m_authorLabel;                         // T1148 and T1427, for the description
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
        ui::ControlId m_color = ui::kNoControl;
        std::vector<data::Rgb8> m_mpColors; // the palette of the Color dropdown
        int m_lastColor = 0;                // its row, kept across maps
        std::optional<data::Rgb8> m_chosenColor;
        ui::ControlId m_dynamicFog = ui::kNoControl;
        bool m_fogDynamic = true;
        int m_fogMap = ui::kNoListKey; // the map the checkbox was last reset for
        ui::ControlId m_start = ui::kNoControl;
        ui::ControlId m_back = ui::kNoControl;
        int m_selected = ui::kNoListKey;
    };

}
