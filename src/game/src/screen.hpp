#pragma once

#include "transition.hpp"

#include <kr/ui/widgets.hpp>

#include <string>

namespace kr::game {

    // One full-window mode of the game, such as the menu or a match. A ScreenStack owns it and only the top
    // one gets frames; a screen never creates or destroys a screen, it asks for that with a Transition.
    class Screen {
    public:
        virtual ~Screen() = default;
        // One whole frame: poll the window, update, draw and present. Returns what the screen asks for,
        // applied between frames.
        [[nodiscard]] virtual Transition frame() = 0;
        // The screen became the top one, for the first time or again: it binds the shared renderers, panel
        // and window state it needs.
        virtual void onEnter() {}
        // The screen is about to be covered or destroyed: it releases the window state it set.
        virtual void onLeave() {}
        // The click sound of the buttons pressed since the last call, once.
        [[nodiscard]] virtual ui::ClickSound takeClickSound() { return ui::ClickSound::None; }
        // The music track buttons since the last call, once: +1 next, -1 previous, 0 none.
        [[nodiscard]] virtual int takeTrackStep() { return 0; }
        // The name of the music track playing, for a screen that shows it.
        virtual void setTrackTitle(const std::string& /*title*/) {}
        // Whether the screen shows a settings form of its own, whose changes apply at once.
        [[nodiscard]] virtual bool settingsOpen() const { return false; }
        // Such a form was closed since the last call, once: the settings are to be stored.
        [[nodiscard]] virtual bool takeSettingsClosed() { return false; }
        // A launch starts above this screen: shows a loading page with `title`, or the default title when
        // empty.
        virtual void showLoading(const std::string& /*title*/) {}
        // The launch announced by showLoading() failed: shows `text` as its error.
        virtual void showLaunchError(const std::string& /*text*/) {}
        // The player asked to close the program's window while this is the top screen. True when the screen
        // keeps it open to ask them something or to leave first; it then ends the program itself with a
        // quit transition, or requests the close again for the screen uncovered. Asked again while the
        // question is up, it keeps the one question.
        [[nodiscard]] virtual bool holdClose() { return false; }
    };

}
