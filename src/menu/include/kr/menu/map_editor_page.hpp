#pragma once

#include <kr/content/map_catalog.hpp>
#include <kr/content/map_files.hpp>
#include <kr/content/map_preview.hpp>
#include <kr/content/match_assembly.hpp>
#include <kr/core/logger.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/data/settings.hpp>
#include <kr/menu/main_page.hpp>
#include <kr/menu/map_editor_list.hpp>
#include <kr/platform/input.hpp>
#include <kr/ui/popup.hpp>
#include <kr/ui/widgets.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace kr::menu {

    // Store: a choice changed that must reach the settings file at once. MapsChanged: a map was renamed or
    // deleted, or an attempt may have changed the folders, so the lists must be read again.
    enum class MapEditorAction : std::uint8_t { None, Create, Load, Back, Store, MapsChanged };

    // The page the editor is entered from, laid out as KaM Remake's: map filters and the size of a new map
    // on the left, the map list in the middle, the selected map's preview and description on the right. A map
    // is selected whenever the list shows one: the remembered one, else the first; a selected map stays
    // while listed and gives way to the first when a filter hides it. The list kind, the map the player last
    // picked or loaded in each list, the size and the favourites are remembered through MenuMemory; the
    // filters and the sorting last as long as the page. Rename (also F2) and Delete (also the Delete key)
    // act on a selected map of the project's own format, each through a popup in which Enter confirms and Esc
    // cancels; a deleted map's files go to the recycle bin. "View readme" is shown disabled, as is the list
    // of downloaded maps.
    class MapEditorPage {
    public:
        // Adds the controls under `page`. The maps of both catalogues and the preview rules are copied;
        // `memory` gives what the page opens on. `log` (which must outlive the page) receives the warning
        // when a map cannot be renamed or deleted.
        MapEditorPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                      const content::MapCatalog& maps, const content::MapCatalog& mpMaps,
                      const content::ImportData& importData, const content::MapPreviewRules& previewRules,
                      const data::MenuMemory& memory, core::Logger& log);

        // The reason the last rename or delete failed, shown until the selection changes; empty otherwise. A
        // page built anew after MapsChanged takes it over with showMessage().
        [[nodiscard]] const std::string& message(const ui::UiTree& tree) const;
        void showMessage(ui::UiTree& tree, std::string text);

        // True while the rename or delete popup is open; the page then owns Esc.
        [[nodiscard]] bool popupOpen() const noexcept { return m_popupOpen != PopupKind::None; }

        // Applies one frame's events; `input` gives the Up and Down keys of the size fields. Load is reported
        // only while a map is selected, by its button or a double-click or Enter on a row. It also takes the
        // keyboard from the list while a size field has it.
        [[nodiscard]] MapEditorAction update(ui::UiTree& tree, const platform::Input& input,
                                             const ui::UiUpdate& update);

        // What `action` asks the editor to open: for Create a new map of the chosen size, for Load the
        // selected file. Needs Create or Load as update() reported it.
        [[nodiscard]] EditorSource source(MapEditorAction action) const;

        // Writes the page's part of `memory`.
        void store(data::MenuMemory& memory) const;

        [[nodiscard]] ui::ControlId list() const noexcept { return m_list; }

        // Call when the page is shown: scrolls the selected map into view, and takePreview() hands the
        // current preview out again, as other pages use the same image in between.
        void open(ui::UiTree& tree);

        // The selected map's preview at one pixel per tile, once per selection or opening; empty otherwise.
        [[nodiscard]] std::optional<content::MapPreviewImage> takePreview();

    private:
        static constexpr std::size_t kKindCount = 2; // single-player, multiplayer

        [[nodiscard]] MapEditorFilter readFilter(const ui::UiTree& tree) const;
        // The favourite flags of the shown kind's maps, by catalogue index.
        [[nodiscard]] std::vector<bool> favouriteFlags() const;
        void sortShownKind();
        // Fills the list with the shown kind's maps that pass the filter and selects one of them, if any.
        // With `keepScroll` the view stays where it was instead of going to the selection.
        void refill(ui::UiTree& tree, bool keepScroll = false);
        // Makes the map on show the remembered one of its list. Needs a map on show.
        void rememberShown();
        void showSelection(ui::UiTree& tree);
        void showPreview(ui::UiTree& tree, const content::MapEntry& entry);
        void updateSizes(ui::UiTree& tree, const platform::Input& input, const ui::UiUpdate& update);
        void addPopups(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts);
        // The map on show. Needs one.
        [[nodiscard]] const content::MapEntry& shownEntry() const;
        void openRename(ui::UiTree& tree);
        void openDelete(ui::UiTree& tree);
        void closePopup(ui::UiTree& tree);
        [[nodiscard]] MapEditorAction updatePopup(ui::UiTree& tree, const ui::UiUpdate& update);
        // Whether the typed name can be confirmed; says under the field why it cannot.
        bool checkNewName(ui::UiTree& tree);
        [[nodiscard]] MapEditorAction renameShown(ui::UiTree& tree);
        [[nodiscard]] MapEditorAction deleteShown(ui::UiTree& tree);
        void showFailure(ui::UiTree& tree, std::uint32_t text, const content::MapFileResult& result);

        enum class PopupKind : std::uint8_t { None, Rename, Delete };

        const data::LocalizedTexts& m_texts;
        core::Logger& m_log;
        std::array<std::filesystem::path, kKindCount> m_dirs; // the maps folders of the two lists
        content::MapDisk m_disk;
        PopupKind m_popupOpen = PopupKind::None;
        ui::Popup m_deletePopup;
        ui::ControlId m_renamePopup = ui::kNoControl;
        ui::ControlId m_renameEdit = ui::kNoControl;
        ui::ControlId m_renameNote = ui::kNoControl;
        ui::ControlId m_renameConfirm = ui::kNoControl;
        ui::ControlId m_renameCancel = ui::kNoControl;
        ui::ControlId m_renameButton = ui::kNoControl;
        ui::ControlId m_deleteButton = ui::kNoControl;
        ui::ControlId m_message = ui::kNoControl;

        std::array<std::vector<content::MapEntry>, kKindCount> m_entries;
        // Catalogue indices in the list's order, the filtered-out maps included.
        std::array<std::vector<int>, kKindCount> m_order;
        // The map the player last picked or loaded in each list, by name. A selection made for them does not
        // replace it, so a map a filter hides or that is not installed is found again.
        std::array<std::string, data::kEditorMapKindCount> m_selected;
        std::vector<std::string> m_favourites; // "<maps folder>/<map name>"
        MapEditorFilter m_filter;              // as the list was last filled
        int m_sortColumn = -1;
        bool m_sortReversed = false;
        std::array<int, 2> m_size{128, 128}; // width and height of a new map, in tiles
        bool m_listKeysOff = false;

        // What the info panel shows: the list kind and the map's catalogue index, or kNoListKey.
        std::pair<int, int> m_shown{0, ui::kNoListKey};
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
        ui::ControlId m_byPlayers = ui::kNoControl;
        ui::ControlId m_players = ui::kNoControl; // the slider, value + 1 players
        std::array<ui::ControlId, 6> m_sizeChecks{};
        ui::ControlId m_reset = ui::kNoControl;
        std::array<ui::ControlId, 2> m_sizeRadios{ui::kNoControl, ui::kNoControl}; // width, height
        std::array<ui::ControlId, 2> m_sizeEdits{ui::kNoControl, ui::kNoControl};
        std::array<ui::ControlId, 2> m_minus{ui::kNoControl, ui::kNoControl};
        std::array<ui::ControlId, 2> m_plus{ui::kNoControl, ui::kNoControl};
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
