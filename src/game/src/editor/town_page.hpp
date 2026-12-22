#pragma once

#include "../build_menu.hpp"
#include "build_tool.hpp"
#include "editor_context.hpp"
#include "editor_page.hpp"

#include <kr/data/localized_texts.hpp>
#include <kr/game/application.hpp>

#include <array>
#include <cstddef>
#include <vector>

namespace kr::game {

    // The Town tab. Houses is the match's build page with every house available, and its tool places them;
    // Units has only its title over an empty body.
    class TownPage final : public EditorPage {
    public:
        static constexpr std::size_t kSubCount = 2; // sub-tabs, at most five to the row

        // `houses` are those of the build grid; `texts` must outlive the page.
        TownPage(ui::UiTree& tree, const data::LocalizedTexts& texts, std::vector<BuildHouse> houses);

        // Takes the sub-tab and the tool that `show` sets.
        void preset(const EditorShow& show) noexcept;
        [[nodiscard]] int contentStep() const noexcept override { return kContentStep; }
        void handle(const ui::UiUpdate& update, const platform::Input& input,
                    EditorSession& session) override;
        void refresh(ui::UiTree& tree, const EditorSession& session) override;
        [[nodiscard]] MapTool* tool() noexcept override {
            return m_chosen == Sub::Houses ? &m_tool : nullptr;
        }
        bool escape() override;

    private:
        // The sub-tabs, left to right.
        enum class Sub : std::uint8_t { Houses, Units };

        // A click on a button of the build page.
        void take(const ui::BuildAction& action, platform::MouseButton button, const sim::World& world);

        const data::LocalizedTexts& m_texts;
        std::vector<BuildHouse> m_houses;
        BuildTool m_tool;
        ui::BuildPanel m_build;
        ui::BuildPanelModel m_model; // reused every frame
        ui::ControlId m_title = ui::kNoControl;
        std::array<ui::ControlId, kSubCount> m_subButtons{};
        Sub m_chosen = Sub::Houses;
    };

}
