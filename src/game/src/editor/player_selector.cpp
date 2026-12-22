#include "player_selector.hpp"

#include <string>

namespace kr::game {

    namespace {

        constexpr std::uint32_t kPlayerText = 273;

    }

    PlayerSelector::PlayerSelector(ui::UiTree& tree, ui::ControlId strip, ui::Box box,
                                   const EditorContext& context)
        : m_text(context.ui.texts().text(kPlayerText)), m_button(tree.addGameButton(box, {}, strip)) {
        tree.control(m_button).enabled = false;
    }

    void PlayerSelector::handle(const EditorFrame&) {
    }

    void PlayerSelector::refresh(ui::UiTree& tree, const EditorSession& session, bool) {
        std::string text = m_text;
        if (const std::size_t at = text.find("%d"); at != std::string::npos) {
            text.replace(at, 2, std::to_string(session.player + 1));
        }
        tree.control(m_button).text = text;
    }

}
