#pragma once

#include <kr/ui/widgets.hpp>

#include <array>
#include <span>
#include <string_view>

namespace kr::ui {

    inline constexpr std::size_t kMaxHaltButtons = 3;

    // The overlay every in-match state that halts the game shares (the P pause, the victory/defeat popup):
    // a dim over the game view, the banner (GUI 556), a title, a hint line and up to `kMaxHaltButtons` game
    // buttons below them. Dim, banner position and text placement are fixed here so all such states look
    // alike; the caller chooses the texts, the title font, the buttons and whether the pointer is blocked.
    struct HaltOverlay {
        ControlId root = kNoControl;
        ControlId dim = kNoControl;
        ControlId banner = kNoControl;
        ControlId title = kNoControl;
        ControlId hint = kNoControl;
        std::array<ControlId, kMaxHaltButtons> buttons{kNoControl, kNoControl, kNoControl};
        std::size_t buttonCount = 0;
    };

    // Builds the overlay hidden, at the tree's top level so it draws above everything made before it.
    // `buttonCount` is clamped to `kMaxHaltButtons`.
    [[nodiscard]] HaltOverlay addHaltOverlay(UiTree& tree, FontId titleFont, std::size_t buttonCount);

    // Fits the overlay to a window of `width` x `height` pixels: the banner is centred 40 px above the
    // vertical centre, the title sits at the centre, the hint 20 px below it and the buttons below that; the
    // dim covers x >= `dimLeft` (the side panel stays bright). Cheap, call it every frame.
    void placeHaltOverlay(UiTree& tree, const HaltOverlay& overlay, int width, int height, int dimLeft);

    // Shows or hides the overlay and sets its texts (`buttonTexts` beyond the overlay's buttons are ignored).
    // `blocking` (only with `shown`) makes it the tree's modal, so nothing below it, message icons included,
    // gets the pointer; without it the game stays usable under the overlay. Hiding, or a non-blocking show,
    // releases the modal if this overlay holds it. When two overlays are shown in one frame, call the one
    // that must win the modal last.
    void showHaltOverlay(UiTree& tree, const HaltOverlay& overlay, bool shown, bool blocking,
                         std::string_view title, std::string_view hint,
                         std::span<const std::string_view> buttonTexts = {});

}
