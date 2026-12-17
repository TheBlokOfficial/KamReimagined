#include <kr/ui/halt_overlay.hpp>

#include <algorithm>

namespace kr::ui {

    namespace {

        constexpr int kBannerSprite = 556;
        constexpr int kBannerLift = 40;
        constexpr int kLineHeight = 20;
        constexpr int kButtonWidth = 200;
        constexpr int kButtonHeight = 30;
        constexpr int kButtonStep = 40;
        // Remake's bevel darkens by 0.4; the dim here is about two thirds of that, so the game stays easy to
        // read under it (the owner's choice, deviation #59).
        constexpr float kDimAlpha = 0.27F;

        void setText(UiTree& tree, ControlId id, std::string_view text) {
            Control& control = tree.control(id);
            if (control.text != text) {
                control.text = text;
            }
        }

    }

    HaltOverlay addHaltOverlay(UiTree& tree, FontId titleFont, std::size_t buttonCount) {
        HaltOverlay overlay;
        overlay.root = tree.addPanel({});
        tree.control(overlay.root).visible = false;
        overlay.dim = tree.addBevel({}, overlay.root);
        Control& dim = tree.control(overlay.dim);
        dim.backAlpha = kDimAlpha;
        dim.edgeAlpha = 0.0F; // no frame: the dim is a tint, not a widget
        overlay.banner = tree.addImage({}, tree.gui(kBannerSprite), overlay.root);
        // Anchors off: the sprite is centred in the box, which is the whole window (they default to
        // top-left).
        tree.control(overlay.banner).anchors = {false, false, false, false};
        overlay.title = tree.addLabel({}, {}, titleFont, overlay.root, TextAlign::Center);
        overlay.hint = tree.addLabel({}, {}, FontId::Grey, overlay.root, TextAlign::Center);
        overlay.buttonCount = std::min(buttonCount, kMaxHaltButtons);
        for (std::size_t i = 0; i < overlay.buttonCount; ++i) {
            overlay.buttons[i] = tree.addGameButton({}, {}, overlay.root);
        }
        return overlay;
    }

    void placeHaltOverlay(UiTree& tree, const HaltOverlay& overlay, int width, int height, int dimLeft) {
        tree.control(overlay.root).box = {0, 0, width, height};
        tree.control(overlay.dim).box = {dimLeft, 0, std::max(width - dimLeft, 0), height};
        // Remake puts the sprite's centre 40 px above the title.
        tree.control(overlay.banner).box = {0, -kBannerLift, width, height};
        tree.control(overlay.title).box = {0, height / 2, width, kLineHeight};
        tree.control(overlay.hint).box = {0, height / 2 + kLineHeight, width, kLineHeight};
        // The buttons start below the hint line, so a hint never overlaps them.
        const int firstButtonY = height / 2 + 2 * kLineHeight;
        for (std::size_t i = 0; i < overlay.buttonCount; ++i) {
            tree.control(overlay.buttons[i]).box = {(width - kButtonWidth) / 2,
                                                    firstButtonY + static_cast<int>(i) * kButtonStep,
                                                    kButtonWidth, kButtonHeight};
        }
    }

    void showHaltOverlay(UiTree& tree, const HaltOverlay& overlay, bool shown, bool blocking,
                         std::string_view title, std::string_view hint,
                         std::span<const std::string_view> buttonTexts) {
        tree.control(overlay.root).visible = shown;
        if (shown) {
            setText(tree, overlay.title, title);
            setText(tree, overlay.hint, hint);
            for (std::size_t i = 0; i < overlay.buttonCount && i < buttonTexts.size(); ++i) {
                setText(tree, overlay.buttons[i], buttonTexts[i]);
            }
        }
        if (shown && blocking) {
            tree.setModal(overlay.root);
        } else if (tree.modal() == overlay.root) {
            tree.clearModal();
        }
    }

}
