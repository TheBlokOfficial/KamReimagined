#pragma once

#include <kr/ui/widgets.hpp>

#include <string>

namespace kr::ui {

    // The pause overlay (Remake's Panel_Pause): a dim over the whole window, the pause banner (GUI 556) and
    // two lines of text. It is the tree's modal while shown, so nothing below it gets the pointer.
    struct PauseOverlay {
        ControlId root = kNoControl;
        ControlId banner = kNoControl;
        ControlId title = kNoControl;
        ControlId hint = kNoControl;
    };

    // Builds the overlay hidden, at the tree's top level so it draws above everything made before it.
    [[nodiscard]] PauseOverlay addPauseOverlay(UiTree& tree, std::string title, std::string hint);

    // Fits the overlay to a window of `width` x `height` pixels: the banner is centred, the title sits at the
    // vertical centre and the hint 20 px below it. Cheap, call it every frame.
    void placePauseOverlay(UiTree& tree, const PauseOverlay& overlay, int width, int height);

    // Shows or hides the overlay and takes or releases the modal with it.
    void showPauseOverlay(UiTree& tree, const PauseOverlay& overlay, bool shown);

}
