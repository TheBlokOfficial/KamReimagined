#include <kr/ui/popup.hpp>

#include <algorithm>
#include <cstddef>

namespace kr::ui {

    namespace {

        constexpr int kPad = 20;
        constexpr int kMinContentWidth = 450;
        constexpr int kContentHeight = 200;
        constexpr int kDimExtent = 5000; // Remake's modal bevel reaches far past any window

    }

    Popup addPopup(UiTree& tree, ControlId page, int pageWidth, int pageHeight, const PopupTexts& texts) {
        const UiFont& metal = tree.assets().fonts[static_cast<std::size_t>(FontId::Metal)];
        const int questionWidth =
            metal.font != nullptr ? measureText(*metal.font, metal.atlasSet, texts.question).width : 0;
        const int contentWidth = std::max(kMinContentWidth, questionWidth + 2 * kPad);
        const int formWidth = contentWidth + 2 * kPad;
        const Box form{pageWidth / 2 - formWidth / 2, pageHeight / 2 - 90, formWidth, kContentHeight + 60};

        Popup popup;
        popup.root = tree.addPanel({0, 0, pageWidth, pageHeight}, page);
        tree.control(popup.root).visible = false;
        tree.addBevel({-kDimExtent, -kDimExtent, 2 * kDimExtent, 2 * kDimExtent}, popup.root);

        const ControlId background = tree.addImage(form, tree.guiMain(15), popup.root);
        tree.control(background).anchors = {true, true, true, true};
        const ControlId items =
            tree.addPanel({form.x + kPad, form.y + 2 * kPad, contentWidth, kContentHeight}, popup.root);

        tree.addLabel({0, -25, contentWidth, 20}, texts.title, FontId::Outline, items, TextAlign::Center);
        tree.addLabel({0, 85, contentWidth, 20}, texts.question, FontId::Metal, items, TextAlign::Center);

        const int buttonWidth = (contentWidth - 3 * kPad) / 2;
        popup.yes = tree.addMenuButton({kPad, 155, buttonWidth, 30}, texts.yes, items);
        popup.no = tree.addMenuButton({(contentWidth + kPad) / 2, 155, buttonWidth, 30}, texts.no, items);
        return popup;
    }

    ControlId addFormPopup(UiTree& tree, ControlId page, Box form) {
        const ControlId root = tree.addPanel(form, page);
        tree.control(root).visible = false;
        tree.addBevel({-kDimExtent, -kDimExtent, 2 * kDimExtent, 2 * kDimExtent}, root);
        const ControlId frame = tree.addImage({-20, -75, 340, 310}, tree.guiMain(15), root);
        tree.control(frame).anchors = {true, true, true, true};
        tree.addBevel({0, 0, form.width, form.height}, root);
        return root;
    }

    void showPopup(UiTree& tree, const Popup& popup) {
        showPopup(tree, popup.root);
    }

    void showPopup(UiTree& tree, ControlId root) {
        tree.control(root).visible = true;
        tree.setModal(root);
    }

    void hidePopup(UiTree& tree, const Popup& popup) {
        hidePopup(tree, popup.root);
    }

    void hidePopup(UiTree& tree, ControlId root) {
        tree.control(root).visible = false;
        if (tree.modal() == root) {
            tree.clearModal();
        }
    }

}
