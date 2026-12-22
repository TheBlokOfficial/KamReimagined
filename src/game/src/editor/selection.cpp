#include "selection.hpp"

namespace kr::game {

    SelectionPage::SelectionPage(ui::UiTree& tree, const EditorContext&) : TablessPage(tree) {
    }

    void SelectionPage::select(EditorSession&, sim::TilePos) {
    }

}
