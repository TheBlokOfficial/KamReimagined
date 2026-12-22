#include "town_page.hpp"

#include "stub_page.hpp"

namespace kr::game {

    namespace {

        constexpr std::uint32_t kTitleText = 268; // "Houses", which fits the page in every language

    }

    TownPage::TownPage(ui::UiTree& tree, const EditorContext& context) : EditorPage(tree) {
        addStubContent(tree, root(), context.ui.texts(), kTitleText);
    }

}
