#include <kr/menu/game_options_page.hpp>
#include <kr/menu/section_layout.hpp>

#include <algorithm>

namespace kr::menu {

    namespace {

        constexpr int kSectionWidthPx = 280;
        constexpr int kHeaderHeight = 20;
        constexpr int kRowHeight = 20;
        constexpr int kRowX = 10;
        constexpr int kRowWidth = 256;
        constexpr int kTrackHeight = 40;
        constexpr int kButtonHeight = 30;
        constexpr int kRightColumnX = 300;
        constexpr int kSliderRange = 20; // Remake's OPT_SLIDER_MAX, for the placeholder sliders

        // Where Remake's Key-bindings button (10, 77, 260 x 30) would sit in the Controls section; left free.
        constexpr int kControlsHeight = 120;

        // One titled section: a header label and a bevel under it, then rows at fixed tops inside it.
        class Block {
        public:
            Block(ui::UiTree& tree, ui::ControlId parent, int x, int y, int height, const std::string& title)
                : m_tree(tree), m_parent(parent), m_x(x), m_y(y) {
                tree.addLabel({x + 6, y, 270, kHeaderHeight}, title, ui::FontId::Outline, parent);
                tree.addBevel({x, y + kHeaderHeight, kSectionWidthPx, height - kHeaderHeight}, parent);
            }

            ui::ControlId checkbox(int top, int height, const std::string& caption, bool enabled,
                                   bool checked) {
                const ui::ControlId id =
                    m_tree.addCheckbox({m_x + kRowX, m_y + top, kRowWidth, height}, caption, m_parent);
                ui::Control& control = m_tree.control(id);
                control.enabled = enabled;
                control.value = checked;
                control.wrap = true;
                return id;
            }

            ui::ControlId slider(int top, const std::string& caption, int maxValue, int value, bool enabled) {
                const ui::ControlId id =
                    m_tree.addTrackBar({m_x + kRowX, m_y + top, kRowWidth, kTrackHeight}, maxValue, m_parent);
                ui::Control& control = m_tree.control(id);
                control.text = caption;
                control.value = value;
                control.enabled = enabled;
                return id;
            }

            [[nodiscard]] int x() const noexcept { return m_x; }
            [[nodiscard]] int y() const noexcept { return m_y; }

        private:
            ui::UiTree& m_tree;
            ui::ControlId m_parent;
            int m_x;
            int m_y;
        };

        // Extra height of a caption that wraps onto more lines than one (Remake measures the text the same
        // way).
        [[nodiscard]] int extraHeight(const ui::UiTree& tree, const std::string& caption) {
            return std::max(0,
                            wrappedTextHeight(tree, ui::FontId::Metal, caption, kRowWidth - 14) - kRowHeight);
        }

    }

    GameOptionsPage::GameOptionsPage(ui::UiTree& tree, ui::ControlId content,
                                     const data::LocalizedTexts& texts, data::Settings& settings)
        : m_settings(&settings) {
        constexpr int kBlockSpan = 18;

        // Left column
        const int soundTop = 125 + kBlockSpan;
        const int videoTop = soundTop + 175 + kBlockSpan;
        Block graphics(tree, content, 0, 0, 125, texts.text(305));
        graphics.checkbox(30, kRowHeight, texts.text(1516), false, false);
        graphics.checkbox(50, kRowHeight, texts.text(1526), false, false);
        graphics.slider(70, texts.text(306), kSliderRange, 1, false);

        Block sound(tree, content, 0, soundTop, 175, texts.text(303));
        m_sfxVolume = sound.slider(27, texts.text(118), data::kMaxVolume, settings.audio.sfxVolume, true);
        m_musicVolume = sound.slider(77, texts.text(121), data::kMaxVolume, settings.audio.musicVolume, true);
        m_musicDisabled =
            sound.checkbox(127, kRowHeight, texts.text(304), true, !settings.audio.musicEnabled);
        m_shuffle = sound.checkbox(147, kRowHeight, texts.text(593), true, settings.audio.shuffle);

        Block video(tree, content, 0, videoTop, 95, texts.text(1398));
        video.checkbox(30, kRowHeight, texts.text(1399), false, false);
        video.checkbox(50, kRowHeight, texts.text(1400), false, false);
        video.checkbox(70, kRowHeight, texts.text(1401), false, false);

        // Right column
        Block controls(tree, content, kRightColumnX, 0, kControlsHeight, texts.text(301));
        m_scrollSpeed =
            controls.slider(27, texts.text(591), data::kMaxScrollSpeed, settings.input.scrollSpeed, true);

        // Gameplay: each caption that wraps pushes the rows below it down by its extra lines.
        const std::string saveAtEnd = texts.text(1221);
        const std::string savePoints = texts.text(1429);
        const std::string wareDistribution = texts.text(1600);
        const int extraEnd = extraHeight(tree, saveAtEnd);
        const int extraPoints = extraHeight(tree, savePoints);
        const int extraWare = extraHeight(tree, wareDistribution);
        const int topEnd = 47;
        const int topPoints = topEnd + kRowHeight + extraEnd;
        const int topWare = topPoints + kRowHeight + extraPoints;
        const int topLabel = topWare + kRowHeight + extraWare + 15;
        const int topRadio = topLabel + kRowHeight;
        const int gameplayHeight = topRadio + 63; // 205 when no caption wraps
        const int gameplayTop = 143;
        Block gameplay(tree, content, kRightColumnX, gameplayTop, gameplayHeight, texts.text(302));
        m_autosave = gameplay.checkbox(27, kRowHeight, texts.text(123), true, settings.gameplay.autosave);
        gameplay.checkbox(topEnd, kRowHeight + extraEnd, saveAtEnd, false, false);
        gameplay.checkbox(topPoints, kRowHeight + extraPoints, savePoints, false, false);
        gameplay.checkbox(topWare, kRowHeight + extraWare, wareDistribution, false, false);
        tree.addLabel({kRightColumnX + kRowX, gameplayTop + topLabel, kRowWidth, kRowHeight},
                      texts.text(1248), ui::FontId::Metal, content);
        const ui::ControlId radio =
            tree.addRadioGroup({kRightColumnX + kRowX, gameplayTop + topRadio, kRowWidth, 60}, content);
        tree.setRadioItems(radio, {texts.text(1249), texts.text(1250), texts.text(1251)});
        tree.setRadioSelected(radio, 0);
        tree.control(radio).enabled = false;

        const int modsTop =
            gameplayTop + gameplayHeight + 8; // Remake closes the gap by 10 below the block span
        Block mods(tree, content, kRightColumnX, modsTop, 50, texts.text(1404) + ":");
        mods.checkbox(27, kRowHeight, texts.text(1405), false, false);

        m_close = tree.addMenuButton({0, kContentHeight - kButtonHeight - 20, kSectionWidthPx, kButtonHeight},
                                     texts.text(1117), content);
    }

    bool GameOptionsPage::update(const ui::UiUpdate& update) {
        data::Settings& settings = *m_settings;
        for (const ui::UiCheckChange& change : update.checkChanges) {
            if (change.control == m_autosave) {
                settings.gameplay.autosave = change.checked;
            } else if (change.control == m_musicDisabled) {
                settings.audio.musicEnabled = !change.checked;
            } else if (change.control == m_shuffle) {
                settings.audio.shuffle = change.checked;
            }
        }
        for (const ui::UiChange& change : update.changes) {
            if (change.control == m_scrollSpeed) {
                settings.input.scrollSpeed = change.value;
            } else if (change.control == m_sfxVolume) {
                settings.audio.sfxVolume = change.value;
            } else if (change.control == m_musicVolume) {
                settings.audio.musicVolume = change.value;
            }
        }
        return std::ranges::any_of(update.clicks, [this](const ui::UiClick& click) {
            return click.button == platform::MouseButton::Left && click.control == m_close;
        });
    }

}
