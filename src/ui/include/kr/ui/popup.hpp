#pragma once

#include <kr/ui/widgets.hpp>

#include <string>

namespace kr::ui {

    // The texts of a confirmation popup; the caller looks them up (Delete: TX 321 to 324).
    struct PopupTexts {
        std::string title;
        std::string question;
        std::string yes;
        std::string no;
    };

    // A confirmation popup (Remake's fbGray form, e.g. the Load page's Delete). `root` is a hidden panel over
    // the page that holds the dim, the form and the buttons; read `yes` and `no` in UiUpdate::clicks.
    struct Popup {
        ControlId root = kNoControl;
        ControlId yes = kNoControl;
        ControlId no = kNoControl;
    };

    // Builds the popup in `page`, whose size is pageWidth x pageHeight: the form is centred horizontally with
    // its top at half the page height minus 90, wide enough for the question. Hidden until showPopup.
    [[nodiscard]] Popup addPopup(UiTree& tree, ControlId page, int pageWidth, int pageHeight,
                                 const PopupTexts& texts);

    // Shows the popup and makes it the tree's modal.
    void showPopup(UiTree& tree, const Popup& popup);
    // Hides the popup and releases the modal, if it is this one.
    void hidePopup(UiTree& tree, const Popup& popup);

}
