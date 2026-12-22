#pragma once

#include "editor_context.hpp"
#include "editor_page.hpp"

namespace kr::game {

    // The Town tab: its title and the Houses and Units sub-tabs over an empty body.
    class TownPage final : public EditorPage {
    public:
        TownPage(ui::UiTree& tree, const EditorContext& context);

        [[nodiscard]] int contentStep() const noexcept override { return kContentStep; }
        void handle(const ui::UiUpdate& update, const platform::Input& input,
                    EditorSession& session) override;
        void refresh(ui::UiTree& tree, const EditorSession& session) override;

    private:
        ui::ControlId m_title = ui::kNoControl;
        ui::ControlId m_housesButton = ui::kNoControl;
        ui::ControlId m_unitsButton = ui::kNoControl;
        std::string m_housesTitle;
        std::string m_unitsTitle;
        bool m_units = false; // the Units sub-tab is chosen
    };

}
