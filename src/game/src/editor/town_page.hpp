#pragma once

#include "editor_context.hpp"
#include "editor_page.hpp"

namespace kr::game {

    // Houses, roads, fields and units. Holds only its title and a note that there is nothing to use yet.
    class TownPage final : public EditorPage {
    public:
        TownPage(ui::UiTree& tree, const EditorContext& context);
    };

}
