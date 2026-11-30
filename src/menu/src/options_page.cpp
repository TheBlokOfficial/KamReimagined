#include <kr/data/own_texts.hpp>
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
        constexpr int kColumn2X = 300;
        constexpr int kLanguageX = 600; // column 3
        constexpr int kLanguageRowHeight = 20;
        constexpr int kSliderRange = 20; // Remake's OPT_SLIDER_MAX, for the placeholder sliders
        // Remake's section tops and heights: a column is a stack with 18 between sections, and a few have an
        // extra gap (KM_GUICommonOptions.pas).
        constexpr int kGraphicsY = 193;
        constexpr int kVideosY = 376;
        constexpr int kControlsY = 193;
        constexpr int kGameplayY = 356;
        constexpr int kReplaysY = 478;
        constexpr int kModsY = 546;

        // One section: the label over a bevel, and the rows in it at Remake's offsets. Positions are relative
        // to the options panel. The rows we do not implement are disabled placeholders showing Remake's
        // default.
        struct Section {
            ui::UiTree& tree;
            ui::ControlId page;
            int x;
            int y;

            Section(ui::UiTree& uiTree, ui::ControlId parent, int left, int top, int height,
                    const std::string& title, int labelWidth = 270)
                : tree(uiTree), page(parent), x(left), y(top) {
                tree.addLabel(box(6, 0, labelWidth, 20), title, ui::FontId::Outline, page);
                tree.addBevel(box(0, 20, kSectionWidth, height - 20), page);
            }

            [[nodiscard]] ui::Box box(int dx, int dy, int width, int height) const {
                return {kPanelX + x + dx, kPanelY + y + dy, width, height};
            }

            ui::ControlId checkbox(int dy, int width, const std::string& caption, bool enabled = true,
                                   bool checked = false) const {
                const ui::ControlId id = tree.addCheckbox(box(10, dy, width, 20), caption, page);
                tree.control(id).enabled = enabled;
                tree.control(id).value = checked;
                return id;
            }

            ui::ControlId slider(int dy, const std::string& caption, int maxValue, int value,
                                 bool enabled = true) const {
                const ui::ControlId id = tree.addTrackBar(box(10, dy, 256, 40), maxValue, page);
                ui::Control& control = tree.control(id);
                control.text = caption;
                control.value = value;
                control.enabled = enabled;
                return id;
            }

            void disabledButton(int dy, const std::string& caption) const {
                tree.control(tree.addMenuButton(box(10, dy, 260, 30), caption, page)).enabled = false;
            }

            void disabledDropdown(int dy) const {
                tree.control(tree.addDropdown(box(10, dy, 260, 20), page)).enabled = false;
            }
        };

    }

    OptionsPage::OptionsPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                             const data::DisplaySettings& display, const data::InputSettings& input,
                             const data::GameplaySettings& gameplay, const LanguageList& languages)
        : m_fontsFull(languages.fontsFull), m_language(languages.current), m_display(display), m_input(input),
          m_gameplay(gameplay) {
        addHelmetDecor(tree, page); // first, so the translucent bevels draw over it
        const int rows = static_cast<int>(languages.locales.size());
        const int bottomLine = 30 + rows * kLanguageRowHeight + 10;

        // Column 1
        const Section resolution(tree, page, 0, 0, 175, texts.text(240));
        m_fullscreen = resolution.checkbox(30, 260, texts.text(data::kTextFullscreenBorderless), true,
                                           display.windowMode == data::WindowMode::BorderlessFullscreen);
        resolution.disabledDropdown(50);
        resolution.disabledDropdown(85);
        resolution.disabledButton(125, texts.text(309));

        const Section graphics(tree, page, 0, kGraphicsY, 165, texts.text(305));
        graphics.checkbox(30, 260, texts.text(1516), false);
        graphics.checkbox(50, 260, texts.text(1526), false);
        m_vsync = graphics.checkbox(70, 260, texts.text(307), true, display.vsync);
        graphics.checkbox(90, 260, texts.text(311), false);
        graphics.slider(110, texts.text(306), kSliderRange, 1, false);

        const Section videos(tree, page, 0, kVideosY, 190, texts.text(1398));
        videos.checkbox(30, 260, texts.text(1399), false);
        videos.checkbox(50, 260, texts.text(1400), false);
        videos.checkbox(70, 260, texts.text(1401), false);
        videos.slider(90, texts.text(1402), kSliderRange, kSliderRange, false);
        videos.disabledButton(150, texts.text(1403));

        // Column 2
        const Section sound(tree, page, kColumn2X, 0, 175, texts.text(303));
        sound.slider(27, texts.text(118), kSliderRange, kSliderRange / 2, false);
        sound.slider(77, texts.text(121), kSliderRange, kSliderRange / 2, false);
        sound.checkbox(127, 256, texts.text(304), false);
        sound.checkbox(147, 256, texts.text(593), false);

        const Section controls(tree, page, kColumn2X, kControlsY, 120, texts.text(301));
        m_scrollSpeed = controls.slider(27, texts.text(591), data::kMaxScrollSpeed, input.scrollSpeed);
        controls.disabledButton(77, texts.text(838));

        const Section gameplaySection(tree, page, kColumn2X, kGameplayY, 110, texts.text(302));
        m_autosave = gameplaySection.checkbox(27, 256, texts.text(123), true, gameplay.autosave);
        gameplaySection.checkbox(47, 256, texts.text(1221), false);
        gameplaySection.checkbox(67, 256, texts.text(1429), false);
        gameplaySection.checkbox(87, 256, texts.text(1600), false);

        const Section replays(tree, page, kColumn2X, kReplaysY, 50, texts.text(1103) + ":");
        replays.checkbox(27, 256, texts.text(1034), false);

        const Section mods(tree, page, kColumn2X, kModsY, 50, texts.text(1404) + ":");
        mods.checkbox(27, 256, texts.text(1405), false);

        m_back =
            tree.addMenuButton({kPanelX, kPanelY + bottomLine, kSectionWidth, 30}, texts.text(232), page);

        if (languages.locales.empty()) {
            return;
        }
        // Column 3
        const Section language(tree, page, kLanguageX, 0, 30 + rows * kLanguageRowHeight, texts.text(310),
                               242);
        // The flag sits left of the radio, which starts after it; a click on the flag picks its row.
        m_languageRadio = tree.addRadioGroup(
            {kPanelX + kLanguageX + 28, kPanelY + 27, 220, rows * kLanguageRowHeight}, page);
        std::vector<std::string> titles;
        for (int i = 0; i < rows; ++i) {
            const data::LocaleInfo& locale = languages.locales[static_cast<std::size_t>(i)];
            titles.push_back(locale.title);
            m_codes.push_back(locale.code);
            m_flags.push_back(
                tree.addImage({kPanelX + kLanguageX + 6, kPanelY + 28 + i * kLanguageRowHeight, 16, 11},
                              tree.guiMain(locale.flagSpriteId), page));
            ui::Control& flag = tree.control(m_flags.back());
            flag.interactive = true; // takes the click
            flag.noHoverLift = true;
        }
        tree.setRadioItems(m_languageRadio, std::move(titles));
        for (int i = 0; i < rows; ++i) {
            if (m_codes[static_cast<std::size_t>(i)] == languages.current) {
                tree.setRadioSelected(m_languageRadio, i);
            }
        }

        // Asian fonts: a locale that needs them shows it checked and locked; otherwise the setting decides.
        bool needed = false;
        for (const data::LocaleInfo& locale : languages.locales) {
            needed = needed || (locale.code == languages.current && locale.needsFullFonts);
        }
        tree.addBevel(language.box(0, bottomLine, kSectionWidth, 30), page);
        m_fullFonts =
            language.checkbox(bottomLine + 7, 260, texts.text(830), !needed, needed || display.loadFullFonts);
    }

    OptionsAction OptionsPage::update(ui::UiTree& tree, const ui::UiUpdate& update) {
        for (const ui::UiCheckChange& change : update.checkChanges) {
            if (change.control == m_fullscreen) {
                m_display.windowMode =
                    change.checked ? data::WindowMode::BorderlessFullscreen : data::WindowMode::Windowed;
            } else if (change.control == m_vsync) {
                m_display.vsync = change.checked;
            } else if (change.control == m_autosave) {
                m_gameplay.autosave = change.checked;
            } else if (change.control == m_fullFonts) {
                m_display.loadFullFonts = change.checked;
                // Only an upgrade applies at once; unchecking waits for the next start.
                if (change.checked && !m_fontsFull) {
                    return OptionsAction::FullFonts;
                }
            }
        }
        for (const ui::UiChange& change : update.changes) {
            if (change.control == m_scrollSpeed) {
                m_input.scrollSpeed = change.value;
            }
        }
        for (const ui::UiRadioChange& change : update.radioChanges) {
            if (change.control == m_languageRadio) {
                m_language = m_codes[static_cast<std::size_t>(change.index)];
                return OptionsAction::Language;
            }
        }
        for (const ui::UiClick& click : update.clicks) {
            if (click.button != platform::MouseButton::Left) {
                continue;
            }
            if (click.control == m_back) {
                return OptionsAction::Back;
            }
            for (std::size_t i = 0; i < m_flags.size(); ++i) {
                if (click.control == m_flags[i] && m_codes[i] != m_language) {
                    tree.setRadioSelected(m_languageRadio, static_cast<int>(i));
                    m_language = m_codes[i];
                    return OptionsAction::Language;
                }
            }
        }
        return OptionsAction::None;
    }

}
