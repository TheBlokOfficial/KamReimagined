#pragma once

#include <kr/ui/widgets.hpp>

#include <string>
#include <vector>

namespace kr::menu {

    // The menu page grid (deviation #56): everything sits on a 20 px grid, sections are 280 wide with 20
    // between sections and columns, and a section's height follows from its rows, wrapped captions included.
    inline constexpr int kGrid = 20;
    inline constexpr int kSectionWidth = 280;
    inline constexpr int kSectionGap = 20;
    inline constexpr int kContentWidth = 260; // rows, sliders and buttons: the same width in every column

    // A titled bevel with rows stacked top down. Positions are page coordinates. The bevel is added first,
    // so it draws under its rows, and `end()` sets its height from the rows that were added, rounded up to
    // the grid. Stack the next section of a column at `end().y + end().height + kSectionGap`.
    class Section {
    public:
        // An empty title gives a section without the header line.
        Section(ui::UiTree& tree, ui::ControlId page, int x, int y, const std::string& title,
                int labelWidth = kSectionWidth - 10);

        // A checkbox row as high as its caption wrapped to the row width.
        ui::ControlId checkbox(const std::string& caption, bool enabled = true, bool checked = false);
        ui::ControlId slider(const std::string& caption, int maxValue, int value, bool enabled = true);
        void disabledButton(const std::string& caption);
        void disabledDropdown();
        // A row with a caption and, right of it, a dropdown with `items`, `selected` shown; its id (reported
        // in `UiUpdate::dropChanges`). Reusable by the in-match settings form.
        ui::ControlId dropdown(const std::string& caption, std::vector<std::string> items, int selected);

        // Reserves a row of `height` and returns its top; for a widget the section does not know. Checkbox
        // rows touch each other, any other neighbour gets a 10 px gap.
        int row(int height, bool checkboxRow = false);
        [[nodiscard]] int contentX() const noexcept { return m_x + 10; }

        // Closes the section and returns its rectangle.
        ui::Box end();

    private:
        ui::UiTree& m_tree;
        ui::ControlId m_page;
        ui::ControlId m_bevel = ui::kNoControl;
        int m_x;
        int m_y;
        int m_headerHeight;
        int m_cursor;
        bool m_hasRows = false;
        bool m_lastCheckbox = false;
    };

    // Height of `text` wrapped to `width` in `font`; 0 when the font is missing or the text is empty.
    [[nodiscard]] int wrappedTextHeight(const ui::UiTree& tree, ui::FontId font, const std::string& text,
                                        int width);

}
