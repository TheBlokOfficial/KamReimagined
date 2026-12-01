#pragma once

#include <kr/data/libx_file.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/data/settings.hpp>
#include <kr/ui/widgets.hpp>

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace kr::menu {

    // FullFonts: the Asian fonts box was checked while the fonts are not full; the shell reloads them.
    enum class OptionsAction : std::uint8_t { None, Back, Language, FullFonts };

    // The languages the player can pick, in list order, and the code in use now; `fontsFull` tells whether
    // all font atlases are loaded already.
    struct LanguageList {
        std::span<const data::LocaleInfo> locales;
        std::string_view current;
        bool fontsFull = false;
    };

    // The options page (menu-shell.md): all of Remake's sections at Remake's positions. Full screen, VSync,
    // scroll speed, autosave, the sound rows and the language work; the other rows are disabled placeholders.
    // It holds the values the player set; the shell reads them back and stores them.
    class OptionsPage {
    public:
        OptionsPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                    const data::DisplaySettings& display, const data::InputSettings& input,
                    const data::GameplaySettings& gameplay, const data::AudioSettings& audio,
                    const LanguageList& languages);

        // Language when the player picked another one, by its row or its flag; language() is the new code.
        [[nodiscard]] OptionsAction update(ui::UiTree& tree, const ui::UiUpdate& update);

        [[nodiscard]] const data::DisplaySettings& display() const noexcept { return m_display; }
        [[nodiscard]] const data::InputSettings& input() const noexcept { return m_input; }
        [[nodiscard]] const data::GameplaySettings& gameplay() const noexcept { return m_gameplay; }
        [[nodiscard]] const data::AudioSettings& audio() const noexcept { return m_audio; }
        [[nodiscard]] const std::string& language() const noexcept { return m_language; }

    private:
        ui::ControlId m_sfxVolume = ui::kNoControl;
        ui::ControlId m_musicVolume = ui::kNoControl;
        ui::ControlId m_musicDisabled = ui::kNoControl;
        ui::ControlId m_shuffle = ui::kNoControl;
        ui::ControlId m_fullscreen = ui::kNoControl;
        ui::ControlId m_autosave = ui::kNoControl;
        ui::ControlId m_vsync = ui::kNoControl;
        ui::ControlId m_uiScale = ui::kNoControl;
        ui::ControlId m_scrollSpeed = ui::kNoControl;
        ui::ControlId m_back = ui::kNoControl;
        ui::ControlId m_fullFonts = ui::kNoControl;
        bool m_fontsFull = false; // all atlases loaded now
        ui::ControlId m_languageRadio = ui::kNoControl;
        std::vector<ui::ControlId> m_flags; // one per row of the radio, in the same order
        std::vector<std::string> m_codes;   // the code of each row
        std::string m_language;
        data::DisplaySettings m_display;
        data::InputSettings m_input;
        data::GameplaySettings m_gameplay;
        data::AudioSettings m_audio;
    };

}
