#include "players_page.hpp"

#include "stub_page.hpp"

namespace kr::game {

    namespace {

        constexpr std::uint32_t kTitleText = 520; // "Players"

    }

    PlayersPage::PlayersPage(ui::UiTree& tree, const EditorContext& context) : EditorPage(tree) {
        addStubContent(tree, root(), context.ui.texts(), kTitleText);
    }

}
