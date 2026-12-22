#pragma once

#include "editor_context.hpp"
#include "editor_page.hpp"

namespace kr::game {

    // The deposits and trees near the active player's start, for a page that shows them. Shows nothing yet.
    class CountersView {
    public:
        CountersView(ui::UiTree& tree, ui::ControlId parent, ui::Box box);

        void refresh(ui::UiTree& tree, const EditorSession& session);
    };

    // The list of the map's problems, opened by the Problems button of the foot. Never opens yet.
    class ProblemList final : public TablessPage {
    public:
        explicit ProblemList(ui::UiTree& tree) : TablessPage(tree) {}

        [[nodiscard]] bool isOpen() const noexcept override { return false; }
        void close() noexcept override {}
    };

    // The Problems button of the foot, its list and the key that steps through the problems. The button is
    // disabled and counts nothing: nothing checks the map yet.
    class CheckView {
    public:
        // Makes its button under `strip`, inside `box`.
        CheckView(ui::UiTree& tree, ui::ControlId strip, ui::Box box, const EditorContext& context);

        [[nodiscard]] ProblemList& list() noexcept { return m_list; }
        void handle(const EditorFrame& frame);
        void refresh(ui::UiTree& tree, const EditorSession& session);

    private:
        ProblemList m_list;
    };

}
