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

    // The single map page: the map names in a scrolling column list, Start enabled only with a selection and
    // Back to the single player page.
    class SingleMapPage {
    public:
        SingleMapPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                      const content::MapCatalog& catalog);

        [[nodiscard]] ui::ControlId list() const noexcept { return m_list; }

        [[nodiscard]] SingleMapAction update(ui::UiTree& tree, const ui::UiUpdate& update);

        // The .map file of the selected row; empty without a selection.
        [[nodiscard]] std::filesystem::path selectedMapPath() const;

    private:
        ui::ControlId m_list = ui::kNoControl;
        ui::ControlId m_start = ui::kNoControl;
        ui::ControlId m_back = ui::kNoControl;
        std::vector<std::filesystem::path> m_paths; // by catalogue index, the row key
        int m_selected = ui::kNoListKey;
    };

}
