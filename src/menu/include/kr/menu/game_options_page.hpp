#pragma once

#include <kr/data/localized_texts.hpp>
#include <kr/data/settings.hpp>
#include <kr/ui/widgets.hpp>

namespace kr::menu {

    // The in-match settings form's contents (Remake's TKMGUICommonGameOptions without replay and spectator
    // rows): Graphics, Sound, Video clips, Controls, Gameplay and Mods at Remake's pixel positions inside a
    // content area of kContentWidth x kContentHeight, and the Close button. The rows whose setting does not
    // exist yet are disabled placeholders. The Key-bindings button of Remake's Controls section is left out;
    // its place under the scroll speed stays empty and the section keeps Remake's height.
    // It shows the values of `settings` (which must outlive the page) and writes each change straight back
    // into them: the page keeps no copy.
    class GameOptionsPage {
    public:
        static constexpr int kContentWidth = 600;
        static constexpr int kContentHeight = 510;

        // Builds the widgets as children of `content`, a panel of the size above.
        GameOptionsPage(ui::UiTree& tree, ui::ControlId content, const data::LocalizedTexts& texts,
                        data::Settings& settings);

        // Applies the changes of this frame; true when the Close button was clicked.
        [[nodiscard]] bool update(const ui::UiUpdate& update);

    private:
        ui::ControlId m_sfxVolume = ui::kNoControl;
        ui::ControlId m_musicVolume = ui::kNoControl;
        ui::ControlId m_musicDisabled = ui::kNoControl;
        ui::ControlId m_shuffle = ui::kNoControl;
        ui::ControlId m_scrollSpeed = ui::kNoControl;
        ui::ControlId m_autosave = ui::kNoControl;
        ui::ControlId m_close = ui::kNoControl;
        data::Settings* m_settings;
    };

}
