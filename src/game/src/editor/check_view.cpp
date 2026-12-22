#include "check_view.hpp"

#include <kr/data/own_texts.hpp>

namespace kr::game {

    namespace {

        constexpr std::int32_t kProblemsSprite = 54; // an exclamation mark

    }

    CountersView::CountersView(ui::UiTree&, ui::ControlId, ui::Box) {
    }

    void CountersView::refresh(ui::UiTree&, const EditorSession&) {
    }

    CheckView::CheckView(ui::UiTree& tree, ui::ControlId strip, ui::Box box, const EditorContext& context)
        : m_list(tree) {
        const ui::ControlId button = tree.addButton(box, tree.gui(kProblemsSprite), strip);
        tree.control(button).hint = context.ui.texts().text(data::kTextEditorProblems);
        tree.control(button).enabled = false;
    }

    void CheckView::handle(const EditorFrame&) {
    }

    void CheckView::refresh(ui::UiTree&, const EditorSession&) {
    }

}
