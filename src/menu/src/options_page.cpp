#include <kr/data/own_texts.hpp>
#include <kr/menu/main_page.hpp>
#include <kr/menu/options_page.hpp>
#include <kr/menu/section_layout.hpp>

#include <algorithm>
#include <array>

namespace kr::menu {

    namespace {

        // Remake's options panel (KM_GUICommonOptions.pas): 880 wide, centred, three 280 wide columns. The
        // sections and columns are Remake's; their tops and heights follow the grid of section_layout.hpp
        // (deviation #56).
        constexpr int kPanelWidth = 880;
        constexpr int kPanelX = (kPageWidth - kPanelWidth) / 2;
        constexpr int kPanelY = (kPageHeight - 620) / 2 - 40;
        constexpr int kColumn1X = kPanelX;
        constexpr int kColumn2X = kPanelX + kSectionWidth + kSectionGap;
        constexpr int kColumn3X = kPanelX + 2 * (kSectionWidth + kSectionGap);
        constexpr int kLanguageRowHeight = 20;
        constexpr int kBackHeight = 30;
        constexpr int kSliderRange = 20; // Remake's OPT_SLIDER_MAX, for the placeholder sliders

        // The dropdown's items in order: Auto, x1, x1.25, x1.5, x1.75, x2 (the labels are in the
        // constructor).
        constexpr std::array<int, 6> kUiScaleChoices{data::kUiScaleAuto, 100, 125, 150, 175,
                                                     data::kUiScaleMax};

        [[nodiscard]] int uiScaleIndex(int uiScale) {
            const auto found = std::ranges::find(kUiScaleChoices, uiScale);
            return found == kUiScaleChoices.end() ? 0 : static_cast<int>(found - kUiScaleChoices.begin());
        }

        [[nodiscard]] int bottomOf(const ui::Box& box) {
            return box.y + box.height;
        }

    }

    OptionsPage::OptionsPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                             data::Settings& settings, const LanguageList& languages,
                             std::optional<bool> developerMode)
        : m_fontsFull(languages.fontsFull), m_language(languages.current), m_settings(&settings) {
        const data::DisplaySettings& display = settings.display;
        const data::InputSettings& input = settings.input;
        const data::GameplaySettings& gameplay = settings.gameplay;
        const data::AudioSettings& audio = settings.audio;
        addHelmetDecor(tree, page); // first, so the translucent bevels draw over it
        const int rows = static_cast<int>(languages.locales.size());

        // Row 1: Resolution, Sound, Language share the top; rows 2 and 3 start below the lower of their two
        // neighbours, so the tops of columns 1 and 2 line up.
        Section resolution(tree, page, kColumn1X, kPanelY, texts.text(240));
        m_fullscreen = resolution.checkbox(texts.text(data::kTextFullscreenBorderless), true,
                                           display.windowMode == data::WindowMode::BorderlessFullscreen);
        resolution.disabledDropdown();
        resolution.disabledDropdown();
        resolution.disabledButton(texts.text(309));
        const ui::Box resolutionBox = resolution.end();

        Section sound(tree, page, kColumn2X, kPanelY, texts.text(303));
        m_sfxVolume = sound.slider(texts.text(118), data::kMaxVolume, audio.sfxVolume);
        m_musicVolume = sound.slider(texts.text(121), data::kMaxVolume, audio.musicVolume);
        m_musicDisabled = sound.checkbox(texts.text(304), true, !audio.musicEnabled);
        m_shuffle = sound.checkbox(texts.text(593), true, audio.shuffle);
        const ui::Box soundBox = sound.end();

        int rowTop = std::max(bottomOf(resolutionBox), bottomOf(soundBox)) + kSectionGap;
        Section graphics(tree, page, kColumn1X, rowTop, texts.text(305));
        graphics.checkbox(texts.text(1516), false);
        graphics.checkbox(texts.text(1526), false);
        m_vsync = graphics.checkbox(texts.text(307), true, display.vsync);
        graphics.checkbox(texts.text(311), false);
        m_uiScale = graphics.dropdown(texts.text(data::kTextUiScale),
                                      {texts.text(data::kTextAuto), "x1", "x1.25", "x1.5", "x1.75", "x2"},
                                      uiScaleIndex(display.uiScale));
        graphics.slider(texts.text(306), kSliderRange, 1, false);
        const ui::Box graphicsBox = graphics.end();

        Section controls(tree, page, kColumn2X, rowTop, texts.text(301));
        m_scrollSpeed = controls.slider(texts.text(591), data::kMaxScrollSpeed, input.scrollSpeed);
        controls.disabledButton(texts.text(838));
        const ui::Box controlsBox = controls.end();

        rowTop = std::max(bottomOf(graphicsBox), bottomOf(controlsBox)) + kSectionGap;
        Section videos(tree, page, kColumn1X, rowTop, texts.text(1398));
        videos.checkbox(texts.text(1399), false);
        videos.checkbox(texts.text(1400), false);
        videos.checkbox(texts.text(1401), false);
        videos.slider(texts.text(1402), kSliderRange, kSliderRange, false);
        videos.disabledButton(texts.text(1403));
        const ui::Box videosBox = videos.end();

        Section gameplaySection(tree, page, kColumn2X, rowTop, texts.text(302));
        m_autosave = gameplaySection.checkbox(texts.text(123), true, gameplay.autosave);
        gameplaySection.checkbox(texts.text(1221), false);
        gameplaySection.checkbox(texts.text(1429), false);
        // The section is full at 768 px: the classic minimap takes the place of the last unused Remake row
        // (1600).
        m_minimapClassic =
            gameplaySection.checkbox(texts.text(data::kTextClassicMinimap), true, gameplay.minimapClassic);
        const ui::Box gameplayBox = gameplaySection.end();

        Section replays(tree, page, kColumn2X, bottomOf(gameplayBox) + kSectionGap, texts.text(1103) + ":");
        replays.checkbox(texts.text(1034), false);
        const ui::Box replaysBox = replays.end();

        // The mode checkbox takes the place of the Mods placeholder (Mods are not planned); the in-match page
        // has no mode to show and keeps the placeholder.
        int lowest = 0;
        if (developerMode) {
            Section mode(tree, page, kColumn2X, bottomOf(replaysBox) + kSectionGap, {});
            m_developerMode = mode.checkbox(texts.text(data::kTextDeveloperMode), true, *developerMode);
            lowest = bottomOf(mode.end());
        } else {
            Section mods(tree, page, kColumn2X, bottomOf(replaysBox) + kSectionGap, texts.text(1404) + ":");
            mods.checkbox(texts.text(1405), false);
            lowest = bottomOf(mods.end());
        }

        if (!languages.locales.empty()) {
            // Column 3
            Section language(tree, page, kColumn3X, kPanelY, texts.text(310), kSectionWidth - 38);
            // The flag sits left of the radio, which starts after it; a click on the flag picks its row.
            const int radioTop = language.row(rows * kLanguageRowHeight);
            m_languageRadio =
                tree.addRadioGroup({kColumn3X + 28, radioTop, 220, rows * kLanguageRowHeight}, page);
            std::vector<std::string> titles;
            for (int i = 0; i < rows; ++i) {
                const data::LocaleInfo& locale = languages.locales[static_cast<std::size_t>(i)];
                titles.push_back(locale.title);
                m_codes.push_back(locale.code);
                m_flags.push_back(
                    tree.addImage({kColumn3X + 6, radioTop + 1 + i * kLanguageRowHeight, 16, 11},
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

            // Asian fonts: a locale that needs them shows it checked and locked; otherwise the setting
            // decides. A section of its own, without a title.
            bool needed = false;
            for (const data::LocaleInfo& locale : languages.locales) {
                needed = needed || (locale.code == languages.current && locale.needsFullFonts);
            }
            Section fonts(tree, page, kColumn3X, bottomOf(language.end()) + kSectionGap, {});
            m_fullFonts = fonts.checkbox(texts.text(830), !needed, needed || display.loadFullFonts);
            lowest = std::max(lowest, bottomOf(fonts.end()));
        }

        // Back closes column 1 on the line of the lowest section's bottom edge, or below Videos if that is
        // lower.
        const int backBottom = std::max(lowest, bottomOf(videosBox) + kSectionGap + kBackHeight);
        m_back = tree.addMenuButton({kColumn1X, backBottom - kBackHeight, kSectionWidth, kBackHeight},
                                    texts.text(232), page);
    }

    OptionsAction OptionsPage::update(ui::UiTree& tree, const ui::UiUpdate& update) {
        data::Settings& settings = *m_settings;
        for (const ui::UiCheckChange& change : update.checkChanges) {
            if (change.control == m_fullscreen) {
                settings.display.windowMode =
                    change.checked ? data::WindowMode::BorderlessFullscreen : data::WindowMode::Windowed;
            } else if (change.control == m_vsync) {
                settings.display.vsync = change.checked;
            } else if (change.control == m_autosave) {
                settings.gameplay.autosave = change.checked;
            } else if (change.control == m_minimapClassic) {
                settings.gameplay.minimapClassic = change.checked;
            } else if (change.control == m_musicDisabled) {
                settings.audio.musicEnabled = !change.checked;
            } else if (change.control == m_shuffle) {
                settings.audio.shuffle = change.checked;
            } else if (change.control == m_developerMode) {
                settings.developerMode = change.checked;
                return OptionsAction::DeveloperMode;
            } else if (change.control == m_fullFonts) {
                settings.display.loadFullFonts = change.checked;
                // Only an upgrade applies at once; unchecking waits for the next start.
                if (change.checked && !m_fontsFull) {
                    return OptionsAction::FullFonts;
                }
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
        for (const ui::UiDropChange& change : update.dropChanges) {
            if (change.control == m_uiScale) {
                settings.display.uiScale = kUiScaleChoices[static_cast<std::size_t>(
                    std::clamp(change.index, 0, static_cast<int>(kUiScaleChoices.size()) - 1))];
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
