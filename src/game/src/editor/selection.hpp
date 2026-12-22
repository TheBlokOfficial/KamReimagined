#pragma once

#include "editor_context.hpp"
#include "editor_page.hpp"

namespace kr::game {

    // The page of the selected house or group. Selects nothing yet, so it never opens.
    class SelectionPage final : public TablessPage {
    public:
        SelectionPage(ui::UiTree& tree, const EditorContext& context);

        // A left click on `tile` while no tool works.
        void select(EditorSession& session, sim::TilePos tile);
        [[nodiscard]] bool isOpen() const noexcept override { return false; }
        void close() noexcept override {}
    };

}
