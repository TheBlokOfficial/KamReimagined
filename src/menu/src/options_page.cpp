#include <kr/menu/main_page.hpp>
#include <kr/menu/options_page.hpp>

namespace kr::menu {

    namespace {

        // Remake's options panel (KM_GUICommonOptions.pas): 880 wide, centred, one 280 wide column per
        // section stack with 18 between sections; more sections slot into columns 2 and 3.
        constexpr int kPanelWidth = 880;
        constexpr int kPanelX = (kPageWidth - kPanelWidth) / 2;
        constexpr int kPanelY = (kPageHeight - 620) / 2 - 20;
        constexpr int kSectionWidth = 280;
        constexpr int kBlockSpan = 18;
        constexpr int kSectionHeight = 80;
        constexpr int kControlsY = kSectionHeight + kBlockSpan;
        constexpr int kBackY = kControlsY + kSectionHeight + kBlockSpan;

        // The label over a bevel; `y` is relative to the panel.
        void addSection(ui::UiTree& tree, ui::ControlId page, int y, const std::string& title) {
            tree.addLabel({kPanelX + 6, kPanelY + y, 270, 20}, title, ui::FontId::Outline, page);
            tree.addBevel({kPanelX, kPanelY + y + 20, kSectionWidth, kSectionHeight - 20}, page);
        }

    }

    OptionsPage::OptionsPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                             const data::DisplaySettings& display, const data::InputSettings& input)
        : m_display(display), m_input(input) {
        addSection(tree, page, 0, texts.text(305));
        m_fullscreen = tree.addCheckbox({kPanelX + 10, kPanelY + 30, 260, 20}, texts.text(308), page);
        tree.control(m_fullscreen).value = display.windowMode == data::WindowMode::BorderlessFullscreen;
        m_vsync = tree.addCheckbox({kPanelX + 10, kPanelY + 50, 260, 20}, texts.text(307), page);
        tree.control(m_vsync).value = display.vsync;

        addSection(tree, page, kControlsY, texts.text(301));
        m_scrollSpeed =
            tree.addTrackBar({kPanelX + 10, kPanelY + kControlsY + 27, 256, 40}, data::kMaxScrollSpeed, page);
        ui::Control& slider = tree.control(m_scrollSpeed);
        slider.text = texts.text(591);
        slider.value = input.scrollSpeed;

        m_back = tree.addMenuButton({kPanelX, kPanelY + kBackY, kSectionWidth, 30}, texts.text(232), page);
    }

    OptionsAction OptionsPage::update(const ui::UiUpdate& update) {
        for (const ui::UiCheckChange& change : update.checkChanges) {
            if (change.control == m_fullscreen) {
                m_display.windowMode =
                    change.checked ? data::WindowMode::BorderlessFullscreen : data::WindowMode::Windowed;
            } else if (change.control == m_vsync) {
                m_display.vsync = change.checked;
            }
        }
        for (const ui::UiChange& change : update.changes) {
            if (change.control == m_scrollSpeed) {
                m_input.scrollSpeed = change.value;
            }
        }
        for (const ui::UiClick& click : update.clicks) {
            if (click.button == platform::MouseButton::Left && click.control == m_back) {
                return OptionsAction::Back;
            }
        }
        return OptionsAction::None;
    }

}
