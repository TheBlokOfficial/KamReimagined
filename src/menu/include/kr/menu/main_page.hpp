#pragma once

#include <kr/data/localized_texts.hpp>
#include <kr/ui/widgets.hpp>

#include <array>
#include <cstdint>

namespace kr::menu {

    // What a page asks of the application. StartMatch is today's default match until the map pages (M3).
    enum class MenuRequest : std::uint8_t { None, StartMatch, Quit };

    inline constexpr int kPageWidth = 1024;
    inline constexpr int kPageHeight = 768;

    // Adds the logo, the side decorations and the "Reimagined" label that the main and single player pages
    // share.
    void addPageDecor(ui::UiTree& tree, ui::ControlId page);

    enum class MainAction : std::uint8_t { None, SinglePlayer, Quit };

    // The main page (menu-shell.md): logo, decorations and the seven buttons, on a page panel of the tree.
    class MainPage {
    public:
        // Adds the controls under `page`; the version label hangs from the window corner, so it is a root.
        // Positions are relative to the page's top-left corner.
        MainPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts);

        [[nodiscard]] MainAction update(const ui::UiUpdate& update) const;

        // The root version label: the menu hides it on the other pages.
        [[nodiscard]] ui::ControlId version() const noexcept { return m_version; }

    private:
        static constexpr std::size_t kButtonCount = 7;

        ui::ControlId m_version = ui::kNoControl;
        ui::ControlId m_single = ui::kNoControl;
        ui::ControlId m_exit = ui::kNoControl;
    };

}
