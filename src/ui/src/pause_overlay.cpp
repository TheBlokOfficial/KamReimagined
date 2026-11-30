#include <kr/ui/pause_overlay.hpp>

#include <utility>

namespace kr::ui {

    namespace {

        constexpr int kBannerSprite = 556;
        constexpr int kDimExtent = 5000; // as the popups' dim: reaches far past any window
        constexpr int kLineHeight = 20;

    }

    PauseOverlay addPauseOverlay(UiTree& tree, std::string title, std::string hint) {
        PauseOverlay overlay;
        overlay.root = tree.addPanel({});
        tree.control(overlay.root).visible = false;
        overlay.dim = tree.addBevel({-kDimExtent, -kDimExtent, 2 * kDimExtent, 2 * kDimExtent}, overlay.root);
        // No anchors: the sprite is centred in the box, which is the whole window.
        overlay.banner = tree.addImage({}, tree.gui(kBannerSprite), overlay.root);
        overlay.title = tree.addLabel({}, std::move(title), FontId::Antiqua, overlay.root, TextAlign::Center);
        overlay.hint = tree.addLabel({}, std::move(hint), FontId::Grey, overlay.root, TextAlign::Center);
        return overlay;
    }

    void placePauseOverlay(UiTree& tree, const PauseOverlay& overlay, int width, int height) {
        tree.control(overlay.root).box = {0, 0, width, height};
        tree.control(overlay.banner).box = {0, 0, width, height};
        tree.control(overlay.title).box = {0, height / 2, width, kLineHeight};
        tree.control(overlay.hint).box = {0, height / 2 + kLineHeight, width, kLineHeight};
    }

    void showPauseOverlay(UiTree& tree, const PauseOverlay& overlay, bool shown, bool blocking) {
        tree.control(overlay.root).visible = shown;
        tree.control(overlay.dim).visible = blocking;
        if (shown && blocking) {
            tree.setModal(overlay.root);
        } else if (tree.modal() == overlay.root) {
            tree.clearModal();
        }
    }

}
