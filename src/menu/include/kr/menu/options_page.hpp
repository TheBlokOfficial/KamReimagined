#pragma once

#include <kr/data/libx_file.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/data/settings.hpp>
#include <kr/ui/widgets.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace kr::menu {

    // FullFonts: the Asian fonts box was checked while the fonts are not full; the shell reloads them.
    // DeveloperMode: the mode box changed (settings.developerMode holds the new value); the shell rebuilds
    // the menu.
    enum class OptionsAction : std::uint8_t { None, Back, Language, FullFonts, DeveloperMode };

    // The languages the player can pick, in list order, and the code in use now; `fontsFull` tells whether
    // all font atlases are loaded already.
    struct LanguageList {
        std::span<const data::LocaleInfo> locales;
        std::string_view current;
        bool fontsFull = false;
    };

    // The options page (menu-shell.md): all of Remake's sections at Remake's positions. Full screen, VSync,
    // scroll speed, autosave, the sound rows and the language work; the other rows are disabled placeholders.
    // It shows the values of `settings` (the shell's, which must outlive the page) and writes each change
    // straight back into them: the page keeps no copy. Only the language pick is its own, as the shell
    // applies it through a reload. `developerMode`, when set, is the mode now in force and shows the mode
    // checkbox (the menu); empty (the in-match page) keeps the Mods placeholder.
    class OptionsPage {
    public:
        OptionsPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                    data::Settings& settings, const LanguageList& languages,
                    std::optional<bool> developerMode = std::nullopt);

        // Language when the player picked another one, by its row or its flag; language() is the new code.
        [[nodiscard]] OptionsAction update(ui::UiTree& tree, const ui::UiUpdate& update);

        [[nodiscard]] const std::string& language() const noexcept { return m_language; }

    private:
        ui::ControlId m_sfxVolume = ui::kNoControl;
        ui::ControlId m_musicVolume = ui::kNoControl;
        ui::ControlId m_musicDisabled = ui::kNoControl;
        ui::ControlId m_shuffle = ui::kNoControl;
        ui::ControlId m_fullscreen = ui::kNoControl;
        ui::ControlId m_autosave = ui::kNoControl;
        ui::ControlId m_minimapClassic = ui::kNoControl;
        ui::ControlId m_vsync = ui::kNoControl;
        ui::ControlId m_uiScale = ui::kNoControl;
        ui::ControlId m_scrollSpeed = ui::kNoControl;
        ui::ControlId m_back = ui::kNoControl;
        ui::ControlId m_fullFonts = ui::kNoControl;
        ui::ControlId m_developerMode = ui::kNoControl;
        bool m_fontsFull = false; // all atlases loaded now
        ui::ControlId m_languageRadio = ui::kNoControl;
        std::vector<ui::ControlId> m_flags; // one per row of the radio, in the same order
        std::vector<std::string> m_codes;   // the code of each row
        std::string m_language;
        data::Settings* m_settings; // a pointer, so the owner of the page stays assignable
    };

}
