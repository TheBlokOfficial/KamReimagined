#pragma once

#include "../build_menu.hpp"
#include "build_tool.hpp"
#include "editor_context.hpp"
#include "editor_page.hpp"
#include "unit_tool.hpp"

#include <kr/data/localized_texts.hpp>
#include <kr/game/application.hpp>
#include <kr/ui/number_field.hpp>

#include <array>
#include <cstddef>
#include <vector>

namespace kr::game {

    // The Town tab. Houses is the match's build page with every house available; Units offers every unit
    // and, for a warrior or the fish, the numbers they are placed with. Each sub-tab has its own tool.
    class TownPage final : public EditorPage {
    public:
        static constexpr std::size_t kSubCount = 2; // sub-tabs, at most five to the row

        // `sim` and `texts` must outlive the page.
        TownPage(ui::UiTree& tree, const data::LocalizedTexts& texts, const content::SimData& sim);

        // Takes the sub-tab, the tool and its numbers that `show` sets.
        void preset(const EditorShow& show) noexcept;
        [[nodiscard]] int contentStep() const noexcept override { return kContentStep; }
        void handle(const ui::UiUpdate& update, const platform::Input& input,
                    EditorSession& session) override;
        void refresh(ui::UiTree& tree, const EditorSession& session) override;
        [[nodiscard]] MapTool* tool() noexcept override {
            return m_chosen == Sub::Houses ? static_cast<MapTool*>(&m_tool) : &m_unitTool;
        }
        bool escape() override;

    private:
        // The sub-tabs, left to right.
        enum class Sub : std::uint8_t { Houses, Units };

        // A click on a button of the build page.
        void take(const ui::BuildAction& action, platform::MouseButton button, const sim::World& world);
        void addUnitsBody(ui::UiTree& tree);
        void handleUnits(const ui::UiUpdate& update, const platform::Input& input);
        void refreshUnits(ui::UiTree& tree, const EditorSession& session);

        // NumberFields keep the tree they watch.
        ui::UiTree& m_tree;
        const data::LocalizedTexts& m_texts;
        std::vector<BuildHouse> m_houses;
        std::vector<UnitField> m_units;
        BuildTool m_tool;
        UnitTool m_unitTool;
        ui::BuildPanel m_build;
        ui::BuildPanelModel m_model; // reused every frame
        std::array<ui::ControlId, kSubCount> m_subButtons{};
        ui::ControlId m_unitsTitle = ui::kNoControl;
        ui::ControlId m_unitsBody = ui::kNoControl;
        std::vector<ui::ControlId> m_unitButtons; // as m_units
        ui::ControlId m_erase = ui::kNoControl;
        ui::ControlId m_countLabel = ui::kNoControl;
        ui::ControlId m_columnsLabel = ui::kNoControl;
        ui::ControlId m_fishLabel = ui::kNoControl;
        std::optional<ui::NumberField> m_count;
        std::optional<ui::NumberField> m_columns;
        std::optional<ui::NumberField> m_fish;
        Sub m_chosen = Sub::Houses;
    };

}
