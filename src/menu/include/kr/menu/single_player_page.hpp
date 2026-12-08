#pragma once

#include <kr/data/localized_texts.hpp>
#include <kr/data/maturity.hpp>
#include <kr/ui/widgets.hpp>

#include <cstdint>

namespace kr::menu {

    enum class SinglePlayerAction : std::uint8_t { None, Campaigns, PlaySingleMap, LoadSave, Back };

    // The single player page (menu-shell.md): the main page's logo and decorations with six buttons. The
    // tutorials are shown disabled until their milestone.
    class SinglePlayerPage {
    public:
        // `access` greys out the areas the maturity mode keeps closed.
        SinglePlayerPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                         const data::AreaAccess& access);

        [[nodiscard]] SinglePlayerAction update(const ui::UiUpdate& update) const;

    private:
        ui::ControlId m_campaigns = ui::kNoControl;
        ui::ControlId m_play = ui::kNoControl;
        ui::ControlId m_load = ui::kNoControl;
        ui::ControlId m_back = ui::kNoControl;
    };

}
