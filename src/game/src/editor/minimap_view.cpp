#include "minimap_view.hpp"

namespace kr::game {

    MinimapView::MinimapView(ui::UiTree& tree, ui::ControlId minimap, const EditorContext&)
        : m_minimap(minimap) {
        tree.control(m_minimap).visible = false;
    }

    void MinimapView::show(ui::UiTree& tree, bool) {
        tree.control(m_minimap).visible = false;
    }

    void MinimapView::handle(const EditorFrame&) {
    }

}
