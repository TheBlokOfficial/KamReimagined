#include <kr/ui/pause_overlay.hpp>

#include <algorithm>
#include <utility>

namespace kr::ui {

    namespace {

        constexpr int kBannerSprite = 556;
        constexpr int kBannerLift = 40;
        constexpr int kLineHeight = 20;
        // Remake's bevel darkens by 0.4; the dim here is about two thirds of that, so the game stays easy to
        // read under it (the owner's choice, deviation #59).
        constexpr float kDimAlpha = 0.27F;

    }

    PauseOverlay addPauseOverlay(UiTree& tree, std::string title, std::string hint) {
        PauseOverlay overlay;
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
        overlay.title = tree.addLabel({}, std::move(title), FontId::Antiqua, overlay.root, TextAlign::Center);
        overlay.hint = tree.addLabel({}, std::move(hint), FontId::Grey, overlay.root, TextAlign::Center);
        return overlay;
    }

    void placePauseOverlay(UiTree& tree, const PauseOverlay& overlay, int width, int height, int dimLeft) {
        tree.control(overlay.root).box = {0, 0, width, height};
        tree.control(overlay.dim).box = {dimLeft, 0, std::max(width - dimLeft, 0), height};
        // Remake puts the sprite's centre 40 px above the title.
        tree.control(overlay.banner).box = {0, -kBannerLift, width, height};
        tree.control(overlay.title).box = {0, height / 2, width, kLineHeight};
        tree.control(overlay.hint).box = {0, height / 2 + kLineHeight, width, kLineHeight};
    }

    void showPauseOverlay(UiTree& tree, const PauseOverlay& overlay, bool shown, bool blocking) {
        tree.control(overlay.root).visible = shown;
        if (shown && blocking) {
            tree.setModal(overlay.root);
        } else if (tree.modal() == overlay.root) {
            tree.clearModal();
        }
    }

}
