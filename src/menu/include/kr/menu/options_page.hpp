#pragma once

#include <kr/data/localized_texts.hpp>
#include <kr/data/settings.hpp>
#include <kr/ui/widgets.hpp>

#include <cstdint>

namespace kr::menu {

    enum class OptionsAction : std::uint8_t { None, Back };

    // The options page (menu-shell.md): Remake's grid of 280 wide sections, with the ones that exist now,
    // Graphics (full screen, VSync) and Controls (scroll speed). It holds the values the player set; the
    // shell reads them back and stores them.
    class OptionsPage {
    public:
        OptionsPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                    const data::DisplaySettings& display, const data::InputSettings& input);

        [[nodiscard]] OptionsAction update(const ui::UiUpdate& update);

        [[nodiscard]] const data::DisplaySettings& display() const noexcept { return m_display; }
        [[nodiscard]] const data::InputSettings& input() const noexcept { return m_input; }

    private:
        ui::ControlId m_fullscreen = ui::kNoControl;
        ui::ControlId m_vsync = ui::kNoControl;
        ui::ControlId m_scrollSpeed = ui::kNoControl;
        ui::ControlId m_back = ui::kNoControl;
        data::DisplaySettings m_display;
        data::InputSettings m_input;
    };

}
