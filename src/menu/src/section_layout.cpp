#include <kr/menu/section_layout.hpp>
#include <kr/ui/text_layout.hpp>

#include <algorithm>

namespace kr::menu {

    namespace {

        constexpr int kRowGap = 10;
        constexpr int kPad = 10; // between a bevel's edge and its first and last row
        constexpr int kHeaderHeight = 20;
        constexpr int kSliderHeight = 40;
        constexpr int kButtonHeight = 30;
        constexpr int kLineHeight = 20;

        [[nodiscard]] int roundUpToGrid(int value) {
            return (value + kGrid - 1) / kGrid * kGrid;
        }

    }

    int wrappedTextHeight(const ui::UiTree& tree, ui::FontId font, const std::string& text, int width) {
        const ui::UiFont& source = tree.assets().fonts[static_cast<std::size_t>(font)];
        if (source.font == nullptr || text.empty()) {
            return 0;
        }
        ui::TextOptions options;
        options.boxWidth = width;
        options.wrap = true;
        return ui::layoutText(*source.font, source.atlasSet, text, options).height;
    }

    Section::Section(ui::UiTree& tree, ui::ControlId page, int x, int y, const std::string& title,
                     int labelWidth)
        : m_tree(tree), m_page(page), m_x(x), m_y(y), m_headerHeight(title.empty() ? 0 : kHeaderHeight),
          m_cursor(y + m_headerHeight + kPad) {
        if (!title.empty()) {
            tree.addLabel({x + 6, y, labelWidth, kHeaderHeight}, title, ui::FontId::Outline, page);
        }
        m_bevel = tree.addBevel({x, y + m_headerHeight, kSectionWidth, 0}, page);
    }

    int Section::row(int height, bool checkboxRow) {
        if (m_hasRows && !(checkboxRow && m_lastCheckbox)) {
            m_cursor += kRowGap;
        }
        const int top = m_cursor;
        m_cursor += height;
        m_hasRows = true;
        m_lastCheckbox = checkboxRow;
        return top;
    }

    ui::ControlId Section::checkbox(const std::string& caption, bool enabled, bool checked) {
        // The check square is as wide as the font's "x" is high, plus one (see UiTree::drawCheckItem).
        const int markWidth = wrappedTextHeight(m_tree, ui::FontId::Metal, "x", kContentWidth) + 1;
        const int textHeight =
            wrappedTextHeight(m_tree, ui::FontId::Metal, caption, kContentWidth - markWidth);
        const int top = row(std::max(kLineHeight, textHeight), true);
        const ui::ControlId id = m_tree.addCheckbox(
            {contentX(), top, kContentWidth, std::max(kLineHeight, textHeight)}, caption, m_page);
        ui::Control& control = m_tree.control(id);
        control.enabled = enabled;
        control.value = checked;
        control.wrap = true;
        return id;
    }

    ui::ControlId Section::slider(const std::string& caption, int maxValue, int value, bool enabled) {
        const int top = row(kSliderHeight);
        const ui::ControlId id =
            m_tree.addTrackBar({contentX(), top, kContentWidth, kSliderHeight}, maxValue, m_page);
        ui::Control& control = m_tree.control(id);
        control.text = caption;
        control.value = value;
        control.enabled = enabled;
        return id;
    }

    void Section::disabledButton(const std::string& caption) {
        const int top = row(kButtonHeight);
        m_tree.control(m_tree.addMenuButton({contentX(), top, kContentWidth, kButtonHeight}, caption, m_page))
            .enabled = false;
    }

    void Section::disabledDropdown() {
        const int top = row(kLineHeight);
        m_tree.control(m_tree.addDropdown({contentX(), top, kContentWidth, kLineHeight}, m_page)).enabled =
            false;
    }

    ui::ControlId Section::dropdown(const std::string& caption, std::vector<std::string> items,
                                    int selected) {
        // One row: the caption left, the dropdown on the right.
        constexpr int kDropdownWidth = 80;
        const int top = row(kLineHeight);
        m_tree.addLabel({contentX(), top, kContentWidth - kDropdownWidth - 10, kLineHeight}, caption,
                        ui::FontId::Metal, m_page);
        const ui::ControlId id = m_tree.addDropdown(
            {contentX() + kContentWidth - kDropdownWidth, top, kDropdownWidth, kLineHeight}, m_page);
        std::vector<ui::DropItem> rows;
        for (std::string& item : items) {
            rows.push_back({.text = std::move(item), .swatch = std::nullopt, .selectable = true});
        }
        m_tree.setDropdownItems(id, std::move(rows));
        m_tree.setDropdownSelected(id, selected);
        return id;
    }

    ui::Box Section::end() {
        const int height = roundUpToGrid(m_cursor + kPad - m_y);
        m_tree.control(m_bevel).box.height = height - m_headerHeight;
        return {m_x, m_y, kSectionWidth, height};
    }

}
