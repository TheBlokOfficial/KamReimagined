#pragma once

#include <kr/content/map_catalog.hpp>
#include <kr/content/map_preview.hpp>
#include <kr/content/match_assembly.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/menu/main_page.hpp>
#include <kr/ui/widgets.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace kr::menu {

    enum class MapEditorAction : std::uint8_t { None, Create, Load, Back };

    // The page the editor is entered from, laid out as KaM Remake's: map filters and the size of a new map
    // on the left, the map list in the middle, the selected map's preview and description on the right. The
    // sizes, the list kind and each list's selection stay as the player left them for as long as the page
    // lives. The filters, the "-"/"+" buttons, typing a size, header sorting, favourites, Rename and Delete
    // are shown but do nothing.
    class MapEditorPage {
    public:
        // Adds the controls under `page`. The maps of both catalogues and the preview rules are copied.
        MapEditorPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                      const content::MapCatalog& maps, const content::MapCatalog& mpMaps,
                      const content::ImportData& importData, const content::MapPreviewRules& previewRules);

        // Applies one frame's events. Load is reported only while a map is selected, by its button or a
        // double-click or Enter on a row.
        [[nodiscard]] MapEditorAction update(ui::UiTree& tree, const ui::UiUpdate& update);

        // What `action` asks the editor to open: for Create a new map of the chosen size, for Load the
        // selected file. Needs Create or Load as update() reported it.
        [[nodiscard]] EditorSource source(MapEditorAction action) const;

        [[nodiscard]] ui::ControlId list() const noexcept { return m_list; }

        // Call when the page is shown: takePreview() hands the current preview out again, as other pages
        // use the same image in between.
        void open() noexcept { m_previewPending = !m_preview.rgba.empty(); }

        // The selected map's preview at one pixel per tile, once per selection or opening; empty otherwise.
        [[nodiscard]] std::optional<content::MapPreviewImage> takePreview();

    private:
        static constexpr std::size_t kKindCount = 2; // single-player, multiplayer

        void refill(ui::UiTree& tree);
        void showSelection(ui::UiTree& tree);
        void showPreview(ui::UiTree& tree, const content::MapEntry& entry);

        std::array<std::vector<content::MapEntry>, kKindCount> m_entries;
        // The list key, which is the map's index in its catalogue.
        std::array<int, kKindCount> m_selected{ui::kNoListKey, ui::kNoListKey};
        std::size_t m_shownKind = 0;
        std::array<int, 2> m_size{128, 128}; // width and height of a new map, in tiles

        std::array<data::Rgb8, content::kMaxPlayers> m_defaultColors;
        std::optional<data::Palette> m_palette;
        content::MapPreviewRules m_previewRules;
        content::MapPreviewImage m_preview; // of the selected map, empty without one
        bool m_previewPending = false;
        std::string m_authorLabel;
        std::string m_versionLabel;
        std::string m_coopText;
        std::string m_specialText;
        std::string m_playableText;

        ui::ControlId m_kind = ui::kNoControl;
        ui::ControlId m_mode = ui::kNoControl;
        ui::ControlId m_tag = ui::kNoControl;
        std::vector<ui::ControlId> m_filterChecks; // by player count and the six size classes
        std::array<ui::ControlId, 2> m_sizeRadios{ui::kNoControl, ui::kNoControl}; // width, height
        std::array<ui::ControlId, 2> m_sizeEdits{ui::kNoControl, ui::kNoControl};
        ui::ControlId m_create = ui::kNoControl;
        ui::ControlId m_back = ui::kNoControl;
        ui::ControlId m_list = ui::kNoControl;
        ui::ControlId m_load = ui::kNoControl;
        ui::ControlId m_info = ui::kNoControl; // the preview and description panel
        ui::ControlId m_previewView = ui::kNoControl;
        ui::ControlId m_type = ui::kNoControl;
        ui::ControlId m_description = ui::kNoControl;
        ui::ControlId m_readme = ui::kNoControl;
    };

}
