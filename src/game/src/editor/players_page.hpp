#pragma once

#include "editor_context.hpp"
#include "editor_page.hpp"

namespace kr::game {

    // The settings of the active player. Holds only its title and a note that there is nothing to use yet.
    class PlayersPage final : public EditorPage {
    public:
        PlayersPage(ui::UiTree& tree, const EditorContext& context);
    };

}
