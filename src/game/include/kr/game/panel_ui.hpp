#pragma once

#include <kr/data/localized_texts.hpp>
#include <kr/game/panel_layout.hpp>
#include <kr/platform/input.hpp>
#include <kr/render/ui_draw_list.hpp>
#include <kr/ui/widgets.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

namespace kr::game {

    // The box of tab `index` in a window `windowHeight` pixels tall (ADR-0010 point 4).
    [[nodiscard]] constexpr ui::Box tabBox(std::int32_t index, std::int32_t windowHeight) noexcept {
        return {kTabPadX + kTabStepX * index, panelControlsTop(windowHeight) + kTabOffsetY, kTabWidth,
                kTabHeight};
    }

    struct PanelUpdate {
        // The world must not see the mouse: the pointer is over a control or in the panel column (x < 224),
        // or a press that began on a control is going on.
        bool captured = false;
        bool tabClicked = false; // a tab was clicked with either button
    };

    // The side panel as a widget tree: the background layers and the four tabs (ADR-0010 points 4 and 6).
    // Window-free and GL-free; GameUi draws it.
    class PanelUi {
    public:
        // `assets` as ui::UiTree takes them; the tab hints come from `texts`.
        PanelUi(ui::UiAssets assets, const data::LocalizedTexts& texts);

        // Moves the layers and the tabs for a window `windowHeight` pixels tall; cheap when it is unchanged.
        void relayout(std::int32_t windowHeight);

        [[nodiscard]] PanelUpdate update(const platform::Input& input);

        // Tree order, hint bar last.
        void draw(render::UiDrawList& list, std::int32_t windowHeight) const {
            m_tree.draw(list, windowHeight);
        }

        [[nodiscard]] const ui::UiTree& tree() const noexcept { return m_tree; }
        [[nodiscard]] ui::ControlId tab(std::int32_t index) const noexcept {
            return m_tabs[static_cast<std::size_t>(index)];
        }
        [[nodiscard]] ui::ControlId swords() const noexcept { return m_swords; }
        [[nodiscard]] ui::ControlId bottom() const noexcept { return m_bottom; }

    private:
        ui::UiTree m_tree;
        ui::ControlId m_swords = ui::kNoControl;
        ui::ControlId m_bottom = ui::kNoControl;
        std::array<ui::ControlId, kTabCount> m_tabs{};
        std::int32_t m_height = -1;
    };

}
