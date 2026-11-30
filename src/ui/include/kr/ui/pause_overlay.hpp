#pragma once

#include <kr/ui/widgets.hpp>

#include <string>

namespace kr::ui {

    // The pause overlay (Remake's Panel_Pause): the pause banner (GUI 556) and two lines of text. Shown alone
    // it takes no input, so the game stays usable below it (the P pause). Shown blocking it adds the dim over
    // the whole window and becomes the tree's modal, so nothing below it gets the pointer. The dim tints only
    // the game view, from `dimLeft` rightwards, and shows with the overlay either way.
    struct PauseOverlay {
        ControlId root = kNoControl;
        ControlId dim = kNoControl;
        ControlId banner = kNoControl;
        ControlId title = kNoControl;
        ControlId hint = kNoControl;
    };

    // Builds the overlay hidden, at the tree's top level so it draws above everything made before it.
    [[nodiscard]] PauseOverlay addPauseOverlay(UiTree& tree, std::string title, std::string hint);

    // Fits the overlay to a window of `width` x `height` pixels: the banner is centred, the title sits at the
    // vertical centre and the hint 20 px below it; the dim covers x >= `dimLeft`. Cheap, call it every frame.
    void placePauseOverlay(UiTree& tree, const PauseOverlay& overlay, int width, int height, int dimLeft);

    // Shows or hides the overlay. `blocking` (only with `shown`) takes the modal; hiding or a non-blocking
    // show releases it.
    void showPauseOverlay(UiTree& tree, const PauseOverlay& overlay, bool shown, bool blocking);

}
