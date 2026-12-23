#pragma once

#include "editor_context.hpp"
#include "editor_page.hpp"

#include <kr/data/localized_texts.hpp>
#include <kr/mapdoc/validate.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace kr::game {

    // The list of the map's problems, a row each: errors in red, and the one last gone to in yellow.
    class ProblemList final : public TablessPage {
    public:
        // `texts` is borrowed and must outlive the page.
        ProblemList(ui::UiTree& tree, const data::LocalizedTexts& texts);

        [[nodiscard]] bool isOpen() const noexcept override { return m_open; }
        void open() noexcept { m_open = true; }
        void close() noexcept override { m_open = false; }
        void refresh(ui::UiTree& tree, const EditorSession& session) override;

        void set(std::vector<mapdoc::Problem> problems);
        [[nodiscard]] std::size_t count() const noexcept { return m_problems.size(); }
        // The place of the problem whose row the mouse chose this frame, which becomes the current one.
        [[nodiscard]] std::optional<sim::TilePos> pick(ui::UiTree& tree, const ui::UiUpdate& update);
        // Makes the next problem with a place the current one, from the last to the first again, and
        // returns that place; none when no problem has one.
        [[nodiscard]] std::optional<sim::TilePos> next();

    private:
        void fill(ui::UiTree& tree);

        const data::LocalizedTexts* m_texts;
        ui::ControlId m_list = ui::kNoControl;
        ui::ControlId m_none = ui::kNoControl;
        std::vector<mapdoc::Problem> m_problems;
        std::optional<std::size_t> m_current;
        bool m_open = false;
        bool m_stale = true; // the rows differ from the problems or the current one
    };

    // The Problems button of the foot with their count, its list, and F3, which moves the camera from one
    // problem to the next. The map is checked anew after every step of the history, not during a stroke.
    class CheckView {
    public:
        // Makes its button under `strip`, inside `box`.
        CheckView(ui::UiTree& tree, ui::ControlId strip, ui::Box box, const EditorContext& context);

        [[nodiscard]] ProblemList& list() noexcept { return m_list; }
        void handle(const EditorFrame& frame);
        void refresh(ui::UiTree& tree, const EditorSession& session);

    private:
        ProblemList m_list;
        ui::ControlId m_button = ui::kNoControl;
        ui::ControlId m_plate = ui::kNoControl;
        ui::ControlId m_count = ui::kNoControl;
        std::optional<std::uint64_t> m_checked; // the document's revision the list shows
    };

}
