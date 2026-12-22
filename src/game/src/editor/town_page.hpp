#pragma once

#include "editor_context.hpp"
#include "editor_page.hpp"

#include <kr/data/localized_texts.hpp>

namespace kr::game {

    // The Town tab: the Houses and Units sub-tabs over an empty body, with a title over Units only.
    class TownPage final : public EditorPage {
    public:
        TownPage(ui::UiTree& tree, const data::LocalizedTexts& texts);

        [[nodiscard]] int contentStep() const noexcept override { return kContentStep; }
        void handle(const ui::UiUpdate& update, const platform::Input& input,
                    EditorSession& session) override;
        void refresh(ui::UiTree& tree, const EditorSession& session) override;

    private:
        ui::ControlId m_title = ui::kNoControl;
        ui::ControlId m_housesButton = ui::kNoControl;
        ui::ControlId m_unitsButton = ui::kNoControl;
        bool m_units = false; // the Units sub-tab is chosen
    };

}
