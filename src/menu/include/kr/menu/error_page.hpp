#pragma once

#include <kr/data/localized_texts.hpp>
#include <kr/ui/widgets.hpp>

#include <cstdint>
#include <string>

namespace kr::menu {

    enum class ErrorAction : std::uint8_t { None, Back };

    // The error page (menu-shell.md): a title, the wrapped message and a button back to the main page.
    class ErrorPage {
    public:
        ErrorPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts);

        // `||` in the text starts a new paragraph, as in Remake.
        void setMessage(ui::UiTree& tree, std::string text) const;

        [[nodiscard]] ErrorAction update(const ui::UiUpdate& update) const;

    private:
        ui::ControlId m_message = ui::kNoControl;
        ui::ControlId m_back = ui::kNoControl;
    };

}
