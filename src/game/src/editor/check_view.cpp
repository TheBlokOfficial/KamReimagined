#include "check_view.hpp"

#include <kr/data/own_texts.hpp>

namespace kr::game {

    CountersView::CountersView(ui::UiTree&, ui::ControlId, ui::Box) {
    }

    void CountersView::refresh(ui::UiTree&, const EditorSession&) {
    }

    CheckView::CheckView(ui::UiTree& tree, ui::ControlId strip, ui::Box box, const EditorContext& context)
        : m_list(tree) {
        const ui::ControlId button =
            tree.addGameButton(box, context.ui.texts().text(data::kTextEditorProblems), strip);
        tree.control(button).enabled = false;
    }

    void CheckView::handle(const EditorFrame&) {
    }

    void CheckView::refresh(ui::UiTree&, const EditorSession&) {
    }

}
