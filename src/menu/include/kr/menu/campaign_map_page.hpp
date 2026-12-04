#pragma once

#include <kr/data/localized_texts.hpp>
#include <kr/ui/widgets.hpp>

#include <cstdint>
#include <string>

namespace kr::menu {

    enum class CampaignMapAction : std::uint8_t { None, Back };

    // The campaign map page. A placeholder for now: the campaign's title and Back to the Campaigns list.
    class CampaignMapPage {
    public:
        CampaignMapPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts);

        void open(ui::UiTree& tree, std::string title);

        [[nodiscard]] CampaignMapAction update(const ui::UiUpdate& update) const;

    private:
        ui::ControlId m_title = ui::kNoControl;
        ui::ControlId m_back = ui::kNoControl;
    };

}
