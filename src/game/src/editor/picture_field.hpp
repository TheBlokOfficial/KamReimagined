#pragma once

#include <kr/ui/panel_kit.hpp>
#include <kr/ui/widgets.hpp>

namespace kr::game {

    // A flat field showing one of the game's pictures at its own size, centred, with an optional 16x16 mark
    // towards its lower right corner. `button` takes the clicks and the hint; both ids belong to the tree.
    struct PictureField {
        ui::ControlId button = ui::kNoControl;
        ui::ControlId mark = ui::kNoControl;
    };

    // Adds a field with `box` under `parent`, unmarked. kNoUiSprite leaves the picture to be set later.
    inline PictureField addPictureField(ui::UiTree& tree, ui::Box box, render::UiSpriteId picture,
                                        ui::ControlId parent) {
        constexpr ui::Box kMark{15, 15, 16, 16};
        PictureField field;
        field.button = tree.addFlatButton(box, picture, parent);
        field.mark = ui::addIcon(tree, kMark, field.button);
        return field;
    }

    // Shows `mark` on the field; kNoUiSprite takes it away.
    inline void setMark(ui::UiTree& tree, const PictureField& field, render::UiSpriteId mark) {
        tree.control(field.mark).sprite = mark;
    }

}
