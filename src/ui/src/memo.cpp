#include <kr/ui/widgets.hpp>

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace kr::ui {

    namespace {

        using platform::Key;
        using platform::MouseButton;

        constexpr Key kNavigationKeys[] = {Key::Left, Key::Right, Key::Up,     Key::Down,
                                           Key::Home, Key::End,   Key::PageUp, Key::PageDown};

        std::size_t lastCaret(const TextLayout& layout, int row) {
            const auto next = static_cast<std::size_t>(row + 1);
            return (next < layout.lines.size() ? layout.lines[next].firstCaret : layout.carets.size()) - 1;
        }

        std::size_t nearestCaret(const TextLayout& layout, int row, int x) {
            const auto first = layout.lines[static_cast<std::size_t>(row)].firstCaret;
            const auto last = lastCaret(layout, row);
            std::size_t best = first;
            for (std::size_t i = first + 1; i <= last; ++i) {
                if (std::abs(layout.carets[i].x - x) <= std::abs(layout.carets[best].x - x)) {
                    best = i;
                }
            }
            return best;
        }

        int caretRow(const TextLayout& layout, std::size_t caret) {
            const auto next = std::upper_bound(
                layout.lines.begin(), layout.lines.end(), caret,
                [](std::size_t index, const TextLine& line) { return index < line.firstCaret; });
            return static_cast<int>(next - layout.lines.begin()) - 1;
        }

    }

    // The memo keeps one empty row per text line in a column list state, so it scrolls, wheels and draws its
    // bar with the list's own code.
    ControlId UiTree::addMemo(Box box, FontId font, ControlId parent, int rowHeight) {
        const ControlId id = add(ControlKind::Memo, box, parent);
        m_controls[id].font = font;
        ColumnListState& state = m_lists.emplace(id, ColumnListState{}).first->second;
        state.showHeader = false;
        state.rowHeight = rowHeight;
        return id;
    }

    void UiTree::setMemoText(ControlId id, std::string text) {
        Control& c = m_controls[id];
        if (m_focusMemo == id && c.text != text) {
            const std::string_view next = text;
            const auto suffix = next.starts_with(c.text) ? next.substr(c.text.size()) : std::string_view{};
            // Appending whole lines keeps the visual character boundaries of the existing selection.
            if (!suffix.starts_with('|') && !suffix.starts_with("[]|") && !suffix.starts_with('\n')) {
                clearMemoFocus();
            }
        }
        c.text = std::move(text);
        ColumnListState& state = m_lists.at(id);
        recountMemoRows(c, state);
        state.topRow = 0;
    }

    void UiTree::appendMemoLine(ControlId id, std::string_view line) {
        Control& c = m_controls[id];
        ColumnListState& state = m_lists.at(id);
        const bool follow = state.topRow >= state.maxTopRow(c.box.height) - 2;
        if (!c.text.empty()) {
            if (!c.text.ends_with("[]")) {
                c.text += "[]";
            }
            c.text += '|';
        }
        c.text += line;
        recountMemoRows(c, state);
        state.topRow = follow ? state.maxTopRow(c.box.height) : state.topRow;
    }

    void UiTree::scrollMemoDown(ControlId id) {
        ColumnListState& state = m_lists.at(id);
        state.topRow = state.maxTopRow(m_controls[id].box.height);
    }

    void UiTree::recountMemoRows(const Control& c, ColumnListState& state) const {
        state.clear();
        const std::optional<TextLayout> layout = memoLayout(c, c.box);
        for (std::size_t i = 0; layout && i < layout->lines.size(); ++i) {
            state.addRow(static_cast<int>(i), {});
        }
    }

    void UiTree::setMemoSelectable(ControlId id, bool selectable) {
        if (selectable) {
            m_memoSelections.try_emplace(id);
        } else {
            if (m_focusMemo == id) {
                clearMemoFocus();
            }
            m_memoSelections.erase(id);
        }
    }

    ControlId UiTree::focusedMemo() const {
        return m_focusMemo != kNoControl && m_controls[m_focusMemo].enabled && shown(m_focusMemo) &&
                       (!modalActive() || inModal(m_focusMemo))
                   ? m_focusMemo
                   : kNoControl;
    }

    void UiTree::clearMemoFocus() noexcept {
        if (m_focusMemo != kNoControl) {
            m_memoSelections.at(m_focusMemo) = {};
            m_focusMemo = kNoControl;
        }
    }

    void UiTree::updateMemo(const platform::Input& input, bool listPress) {
        if (!input.focused() || input.focusLost() || focusedMemo() == kNoControl) {
            clearMemoFocus();
        }
        if (!input.focused() || input.focusLost()) {
            return;
        }

        const bool press = input.wasPressed(MouseButton::Left);
        if ((press || input.wasPressed(MouseButton::Right) || input.wasPressed(MouseButton::Middle)) &&
            m_hovered != m_focusMemo) {
            clearMemoFocus();
        }

        const bool point =
            listPress && m_memoSelections.contains(m_hovered) && !m_lists.at(m_hovered).onScrollBar;
        const ControlId id = point ? m_hovered : m_focusMemo;
        if (id == kNoControl) {
            return;
        }

        MemoSelection& selection = m_memoSelections.at(id);
        const bool drag = selection.dragging && !press && m_pressed == id &&
                          (input.isDown(MouseButton::Left) || input.wasReleased(MouseButton::Left));
        selection.dragging = drag && input.isDown(MouseButton::Left);
        const bool keyboard =
            input.wasPressed(Key::A) || input.wasPressed(Key::C) || input.wasPressed(Key::X) ||
            std::ranges::any_of(kNavigationKeys, [&input](Key key) { return input.wasTyped(key); });
        if (!point && !drag && !keyboard) {
            return;
        }
        const Control& c = m_controls[id];
        const Box abs = absoluteBox(id);
        const auto layout = memoLayout(c, abs, true);
        ColumnListState& list = m_lists.at(id);
        const int shownRows = list.visibleRows(abs.height);
        if (!layout || layout->plainText.empty() || shownRows <= 0) {
            clearMemoFocus();
            return;
        }
        const int lastRow = static_cast<int>(layout->lines.size()) - 1;
        if (point || drag) {
            const int localY = m_pointerY - abs.y - 3;
            const int row = std::clamp(localY / list.rowHeight, 0, shownRows - 1) + list.topRow;
            const std::size_t caret = nearestCaret(*layout, std::min(row, lastRow), m_pointerX - abs.x - 4);
            if (point) {
                if (m_focusMemo != id || !input.modifiersAtPress(MouseButton::Left).shift) {
                    selection.anchor = caret;
                }
                m_focusMemo = id;
                selection.dragging = true;
            }
            selection.caret = caret;
        }
        keyMemo(input, *layout, id);
    }

    void UiTree::keyMemo(const platform::Input& input, const TextLayout& layout, ControlId id) {
        MemoSelection& selection = m_memoSelections.at(id);
        const std::size_t end = layout.carets.size() - 1;
        selection.anchor = std::min(selection.anchor, end);
        selection.caret = std::min(selection.caret, end);
        const auto chord = [&input](Key key) {
            const platform::Modifiers mods = input.modifiersAtPress(key);
            return input.wasPressed(key) && mods.ctrl && !mods.alt;
        };
        if (chord(Key::A)) {
            selection.anchor = 0;
            selection.caret = end;
        }
        if (platform::Clipboard* clipboard = input.clipboard();
            clipboard && selection.anchor != selection.caret && (chord(Key::C) || chord(Key::X))) {
            const auto [first, last] = std::minmax(selection.anchor, selection.caret);
            const auto from = layout.carets[first].byteOffset;
            const auto to = layout.carets[last].byteOffset;
            clipboard->setText(std::string_view(layout.plainText).substr(from, to - from));
        }

        ColumnListState& list = m_lists.at(id);
        const int height = absoluteBox(id).height;
        const int visibleRows = list.visibleRows(height);
        for (const Key key : kNavigationKeys) {
            if (!input.wasTyped(key)) {
                continue;
            }
            const auto mods = input.wasPressed(key)
                                  ? input.modifiersAtPress(key)
                                  : platform::Modifiers{input.isDown(Key::Shift), input.isDown(Key::Ctrl),
                                                        input.isDown(Key::Alt)};
            const int row = caretRow(layout, selection.caret);
            std::size_t caret = selection.caret;
            switch (key) {
            case Key::Left:
                caret -= caret > 0;
                break;
            case Key::Right:
                caret += caret < end;
                break;
            case Key::Home:
                caret = mods.ctrl ? 0 : layout.lines[static_cast<std::size_t>(row)].firstCaret;
                break;
            case Key::End:
                caret = mods.ctrl ? end : lastCaret(layout, row);
                break;
            default: {
                const int step = key == Key::PageUp || key == Key::PageDown ? visibleRows : 1;
                const int delta = key == Key::Up || key == Key::PageUp ? -step : step;
                const int target = std::clamp(row + delta, 0, static_cast<int>(layout.lines.size()) - 1);
                if (target != row) {
                    caret = nearestCaret(layout, target, layout.carets[caret].x);
                }
                break;
            }
            }
            selection.caret = caret;
            if (!mods.shift) {
                selection.anchor = caret;
            }
            list.scrollIntoView(caretRow(layout, caret), height);
        }
    }

    // Reserve room for the scrollbar even when it is hidden so the same text keeps its line breaks.
    std::optional<TextLayout> UiTree::memoLayout(const Control& c, Box abs, bool trackCarets) const {
        const UiFont& source = m_assets.fonts[static_cast<std::size_t>(c.font)];
        if (source.font == nullptr) {
            return std::nullopt;
        }
        TextOptions options;
        options.boxWidth = abs.width - kScrollBarWidth - 8;
        options.wrap = true;
        options.defaultColor = c.textColor;
        options.indentAfterWrap = true;
        options.trackCarets = trackCarets;
        return layoutText(*source.font, source.atlasSet, c.text, options);
    }

}
