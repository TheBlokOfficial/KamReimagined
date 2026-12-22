#pragma once

#include <kr/game/panel_ui.hpp>
#include <kr/ui/panel_kit.hpp>
#include <kr/ui/widgets.hpp>

#include <string>
#include <utility>

namespace kr::game {

    struct QuitPage {
        ui::ControlId question = ui::kNoControl;
        ui::ControlId yes = ui::kNoControl;
        ui::ControlId back = ui::kNoControl;
    };

    // The side panel's question before leaving, the same for a match and the editor: the question and under
    // it the button that leaves and the one that goes back. The controls go under `parent`, at coordinates
    // from the top left corner of a menu page; the caller shows and hides them through it or one by one.
    [[nodiscard]] inline QuitPage addQuitPage(ui::UiTree& tree, ui::ControlId parent, std::string question,
                                              std::string yes, std::string back) {
        const auto addButton = [&](int y, std::string caption) {
            return tree.addGameButton({0, y, kMenuPageWidth, kMenuButtonHeight}, std::move(caption), parent);
        };
        QuitPage page;
        page.question =
            tree.addLabel({0, kQuitQuestionY, kMenuPageWidth, kQuitQuestionHeight}, std::move(question),
                          ui::FontId::Outline, parent, ui::TextAlign::Center);
        tree.control(page.question).wrap = true;
        page.yes = addButton(kQuitYesY, std::move(yes));
        page.back = addButton(kQuitBackY, std::move(back));
        return page;
    }

}
