#pragma once

#include <kr/content/map_catalog.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/ui/widgets.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <vector>

namespace kr::menu {

    enum class SingleMapAction : std::uint8_t { None, Start, Back };

    // The single map page: the map names as a plain list of buttons (M6 replaces it with a column list), the
    // selected one drawn pressed, Start enabled only with a selection and Back to the single player page.
    class SingleMapPage {
    public:
        SingleMapPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                      const content::MapCatalog& catalog);

        [[nodiscard]] SingleMapAction update(ui::UiTree& tree, const ui::UiUpdate& update);

        // The .map file of the selected row; empty without a selection.
        [[nodiscard]] std::filesystem::path selectedMapPath() const;

    private:
        static constexpr std::size_t kNoSelection = static_cast<std::size_t>(-1);

        ui::ControlId m_start = ui::kNoControl;
        ui::ControlId m_back = ui::kNoControl;
        std::vector<ui::ControlId> m_rows;
        std::vector<std::filesystem::path> m_paths; // parallel to m_rows
        std::size_t m_selected = kNoSelection;
    };

}
