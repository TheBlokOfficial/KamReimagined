#pragma once

#include <kr/content/map_catalog.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/menu/main_page.hpp>
#include <kr/ui/widgets.hpp>

#include <array>
#include <cstdint>
#include <vector>

namespace kr::menu {

    enum class MapEditorAction : std::uint8_t { None, Create, Load, Back };

    // The page the editor is entered from: a new map of a chosen size, or a map picked from the
    // single-player or multiplayer list. The sizes, the list kind and each list's selection stay as the
    // player left them for as long as the page lives.
    class MapEditorPage {
    public:
        // Adds the controls under `page`. The maps of both catalogues are copied.
        MapEditorPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                      const content::MapCatalog& maps, const content::MapCatalog& mpMaps);

        // Applies one frame's events. Load is reported only while a map is selected, by its button or a
        // double-click or Enter on a row.
        [[nodiscard]] MapEditorAction update(ui::UiTree& tree, const ui::UiUpdate& update);

        // What `action` asks the editor to open: for Create a new map of the chosen size, for Load the
        // selected file. Needs Create or Load as update() reported it.
        [[nodiscard]] EditorSource source(const ui::UiTree& tree, MapEditorAction action) const;

        [[nodiscard]] ui::ControlId list() const noexcept { return m_list; }

    private:
        static constexpr std::size_t kKindCount = 2; // single-player, multiplayer

        void refill(ui::UiTree& tree);

        std::array<std::vector<content::MapEntry>, kKindCount> m_entries;
        // The list key, which is the map's index in its catalogue.
        std::array<int, kKindCount> m_selected{ui::kNoListKey, ui::kNoListKey};
        std::size_t m_shownKind = 0;
        ui::ControlId m_width = ui::kNoControl;
        ui::ControlId m_height = ui::kNoControl;
        ui::ControlId m_create = ui::kNoControl;
        ui::ControlId m_kind = ui::kNoControl;
        ui::ControlId m_list = ui::kNoControl;
        ui::ControlId m_load = ui::kNoControl;
        ui::ControlId m_back = ui::kNoControl;
    };

}
