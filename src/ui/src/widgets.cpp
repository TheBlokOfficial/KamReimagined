#include <kr/ui/widgets.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace kr::ui {

    namespace {

        using render::UiColor;

        constexpr float kButtonHover = 0.15F;                 // white overlay of a 3D button
        constexpr float kButtonDisabled = 0.5F;               // black overlay of a disabled 3D button
        constexpr int kStoneBackground = 402;                 // GUI.rxx background of the bsGame button
        constexpr int kMenuBackground = 9;                    // GUIMain.rxx background of the bsMenu button
        constexpr std::uint32_t kGray = 0xFF808080U;          // icGray, the caption of a disabled button
        constexpr std::uint32_t kLabelDisabled = 0xFF888888U; // a disabled label
        constexpr std::uint32_t kTextSelection = 0xFFA56D53U; // the selection bar of an edit: steel blue
        constexpr std::uint32_t kBlack = 0xFF000000U;         // the shadow of a bar caption
        constexpr int kNoClipY = 1 << 14;                     // half the vertical extent of an X-only scissor
        constexpr UiColor kBarGreen{38.0F / 255.0F, 170.0F / 255.0F, 0.0F, 1.0F}; // $FF00AA26

        // Delphi's Round: halves go to the even neighbour.
        int roundHalfEven(double value) {
            return static_cast<int>(std::nearbyint(value));
        }

        // Delphi's EnsureRange: the upper bound wins when the range is empty.
        int ensureRange(int value, int low, int high) {
            return std::min(std::max(value, low), high);
        }

        UiColor colorOf(std::uint32_t abgr) {
            return {static_cast<float>(abgr & 0xFFU) / 255.0F,
                    static_cast<float>((abgr >> 8) & 0xFFU) / 255.0F,
                    static_cast<float>((abgr >> 16) & 0xFFU) / 255.0F,
                    static_cast<float>((abgr >> 24) & 0xFFU) / 255.0F};
        }

        // Where a sprite of `native` size sits on one axis of a `span`-long box, and how far it extends.
        struct Placement {
            int offset = 0;
            int extent = 0;
        };
        Placement placeOnAxis(int span, int native, bool nearAnchor, bool farAnchor, bool tiled) {
            if (tiled || (nearAnchor && farAnchor)) {
                return {0, span};
            }
            if (nearAnchor) {
                return {0, native};
            }
            if (farAnchor) {
                return {span - native, native};
            }
            return {(span - native) / 2, native};
        }

        // WriteBevel: a black fill one pixel inside the box, a dark left/top edge and a bright right/bottom
        // edge that brightens what is behind it, all one pixel thick.
        void drawBevelOn(render::UiDrawList& list, Box box, float edgeAlpha, UiColor back) {
            if (box.width < 0 || box.height < 0) {
                return;
            }
            list.fillRect({box.x + 1, box.y + 1, box.width - 2, box.height - 2, back});
            if (edgeAlpha <= 0.0F) {
                return;
            }
            const float bright = 0.75F * edgeAlpha;
            const UiColor light{bright, bright, bright, 1.0F};
            const UiColor dark{0.0F, 0.0F, 0.0F, edgeAlpha};
            const int right = box.x + box.width;
            const int bottom = box.y + box.height;
            list.line({right - 1, box.y, right - 1, bottom - 1, light, render::UiBlend::Bevel});
            list.line({box.x, bottom - 1, right, bottom - 1, light, render::UiBlend::Bevel});
            list.line({box.x, box.y, box.x, bottom, dark, render::UiBlend::Alpha});
            list.line({box.x + 1, box.y, right, box.y, dark, render::UiBlend::Alpha});
        }

        void drawBevel(render::UiDrawList& list, Box box, float edgeAlpha, float backAlpha) {
            drawBevelOn(list, box, edgeAlpha, {0.0F, 0.0F, 0.0F, backAlpha});
        }

        // WritePercentBar without the seam: the frame, the fill at least two pixels wide so that it shows
        // from under the shadow, and the shadow on the top and left inside the frame.
        void drawPercentBar(render::UiDrawList& list, Box box, float percent) {
            drawBevel(list, box, 1.0F, 0.5F);
            const double position = std::clamp(static_cast<double>(percent), 0.0, 1.0);
            const int barWidth = roundHalfEven((box.width - 2) * position) + 2;
            if (barWidth > 2 && box.height > 2) {
                list.fillRect({box.x + 1, box.y + 1, barWidth - 2, box.height - 2, kBarGreen});
            }
            const UiColor shadow{0.0F, 0.0F, 0.0F, 0.5F};
            const int right = box.x + box.width;
            const int bottom = box.y + box.height;
            // The vertical lines start below the horizontal ones so that no pixel is shaded twice.
            list.line({box.x + 1, box.y + 2, box.x + 1, bottom - 1, shadow, render::UiBlend::Alpha});
            list.line({box.x + 1, box.y + 1, right - 1, box.y + 1, shadow, render::UiBlend::Alpha});
            list.line({box.x + 2, box.y + 2, right - 1, box.y + 2, shadow, render::UiBlend::Alpha});
            list.line({box.x + 2, box.y + 3, box.x + 2, bottom - 1, shadow, render::UiBlend::Alpha});
        }

    }

    std::vector<SpriteSize> spriteSizesOf(std::span<const data::RxxSprite> gui,
                                          std::span<const data::RxxSprite> flags,
                                          std::span<const data::RxxSprite> guiMain,
                                          std::span<const data::RxxSprite> campaigns,
                                          std::span<const data::RxxSprite> pictures) {
        std::vector<SpriteSize> sizes;
        sizes.reserve(gui.size() + render::kUiFlagCount + guiMain.size() + campaigns.size() +
                      pictures.size());
        for (const data::RxxSprite& sprite : gui) {
            sizes.push_back({sprite.width, sprite.height});
        }
        for (std::size_t i = 0; i < static_cast<std::size_t>(render::kUiFlagCount); ++i) {
            sizes.push_back(i < flags.size() ? SpriteSize{flags[i].width, flags[i].height} : SpriteSize{});
        }
        for (const data::RxxSprite& sprite : guiMain) {
            sizes.push_back({sprite.width, sprite.height});
        }
        for (const data::RxxSprite& sprite : campaigns) {
            sizes.push_back({sprite.width, sprite.height});
        }
        for (const data::RxxSprite& sprite : pictures) {
            sizes.push_back({sprite.width, sprite.height});
        }
        return sizes;
    }

    ControlId UiTree::add(ControlKind kind, Box box, ControlId parent) {
        Control control;
        control.kind = kind;
        control.box = box;
        control.parent = parent;
        m_controls.push_back(std::move(control));
        rebuildOrder();
        return m_controls.size() - 1;
    }

    // Depth-first: a parent, then its children in creation order.
    void UiTree::rebuildOrder() {
        std::vector<std::vector<ControlId>> children(m_controls.size());
        std::vector<ControlId> stack;
        for (ControlId id = m_controls.size(); id-- > 0;) {
            const ControlId parent = m_controls[id].parent;
            if (parent == kNoControl) {
                stack.push_back(id);
            } else {
                children[parent].push_back(id);
            }
        }
        m_order.clear();
        m_order.reserve(m_controls.size());
        while (!stack.empty()) {
            const ControlId id = stack.back();
            stack.pop_back();
            m_order.push_back(id);
            // children[id] is in descending id order, so the lowest id is popped first.
            stack.insert(stack.end(), children[id].begin(), children[id].end());
        }
    }

    ControlId UiTree::addPanel(Box box, ControlId parent) {
        return add(ControlKind::Panel, box, parent);
    }

    ControlId UiTree::addImage(Box box, render::UiSpriteId sprite, ControlId parent) {
        const ControlId id = add(ControlKind::Image, box, parent);
        m_controls[id].sprite = sprite;
        return id;
    }

    ControlId UiTree::addButton(Box box, render::UiSpriteId icon, ControlId parent) {
        const ControlId id = add(ControlKind::Button, box, parent);
        m_controls[id].sprite = icon;
        m_controls[id].font = FontId::Metal;
        return id;
    }

    ControlId UiTree::addMenuButton(Box box, std::string caption, ControlId parent) {
        const ControlId id = addButton(box, render::kNoUiSprite, parent);
        m_controls[id].background = m_assets.atlas.guiMain(kMenuBackground);
        m_controls[id].text = std::move(caption);
        return id;
    }

    ControlId UiTree::addGameButton(Box box, std::string caption, ControlId parent) {
        const ControlId id = addButton(box, render::kNoUiSprite, parent);
        m_controls[id].text = std::move(caption);
        return id;
    }

    ControlId UiTree::addFlatButton(Box box, render::UiSpriteId icon, ControlId parent) {
        const ControlId id = addButton(box, icon, parent);
        Control& c = m_controls[id];
        c.flat = true;
        // A flat button's bevel is darker than a plain bevel's (Remake's button defaults, not the bevel
        // ones).
        c.edgeAlpha = 1.0F;
        c.backAlpha = 0.5F;
        return id;
    }

    ControlId UiTree::addBevel(Box box, ControlId parent) {
        return add(ControlKind::Bevel, box, parent);
    }

    ControlId UiTree::addFrame(Box box, ControlId parent) {
        return add(ControlKind::Frame, box, parent);
    }

    ControlId UiTree::addChart(Box box, ControlId parent) {
        const ControlId id = add(ControlKind::Chart, box, parent);
        m_charts[id];
        return id;
    }

    ControlId UiTree::addMinimap(Box box, ControlId parent) {
        const ControlId id = add(ControlKind::Minimap, box, parent);
        m_minimapEdges[id];
        return id;
    }

    ControlId UiTree::addLabel(Box box, std::string text, FontId font, ControlId parent, TextAlign align) {
        const ControlId id = add(ControlKind::Label, box, parent);
        m_controls[id].text = std::move(text);
        m_controls[id].font = font;
        m_controls[id].align = align;
        return id;
    }

    ControlId UiTree::addPercentBar(Box box, ControlId parent) {
        const ControlId id = add(ControlKind::PercentBar, box, parent);
        control(id).font = FontId::Mini;
        return id;
    }

    ControlId UiTree::addTrackBar(Box box, int maxValue, ControlId parent) {
        const ControlId id = add(ControlKind::TrackBar, box, parent);
        m_controls[id].maxValue = std::max(maxValue, 1);
        m_controls[id].font = FontId::Metal;
        return id;
    }

    ControlId UiTree::addImageStack(Box box, render::UiSpriteId sprite, render::UiSpriteId highlighted,
                                    ControlId parent) {
        const ControlId id = add(ControlKind::ImageStack, box, parent);
        m_controls[id].sprite = sprite;
        m_controls[id].sprite2 = highlighted;
        return id;
    }

    ControlId UiTree::addCheckbox(Box box, std::string caption, ControlId parent) {
        const ControlId id = add(ControlKind::Checkbox, box, parent);
        m_controls[id].text = std::move(caption);
        m_controls[id].font = FontId::Metal;
        return id;
    }

    ControlId UiTree::addRadioGroup(Box box, ControlId parent) {
        const ControlId id = add(ControlKind::Radio, box, parent);
        m_controls[id].font = FontId::Metal;
        m_radios[id];
        return id;
    }

    void UiTree::setRadioItems(ControlId id, std::vector<std::string> items) {
        RadioState& state = m_radios.at(id);
        state.items = std::move(items);
        state.selected =
            ensureRange(state.selected, -1, std::max(static_cast<int>(state.items.size()) - 1, 0));
    }

    void UiTree::setRadioSelected(ControlId id, int index) {
        RadioState& state = m_radios.at(id);
        state.selected = ensureRange(index, -1, std::max(static_cast<int>(state.items.size()) - 1, 0));
    }

    void UiTree::setRadioItemEnabled(ControlId id, int index, bool enabled) {
        RadioState& state = m_radios.at(id);
        const auto i = static_cast<std::size_t>(index);
        if (i >= state.enabled.size()) {
            state.enabled.resize(i + 1, true);
        }
        state.enabled[i] = enabled;
        if (!enabled && state.selected == index) {
            state.selected = -1;
        }
    }

    namespace {

        // Top of row `index` of `count` rows over `height`, halves rounded to even, so a height that does not
        // divide evenly spreads its spare pixels over the group instead of leaving them under the last row.
        int radioRowTop(int index, int count, int height) {
            const int scaled = index * height;
            const int top = scaled / count;
            const int twice = 2 * (scaled % count);
            return twice > count || (twice == count && top % 2 != 0) ? top + 1 : top;
        }

        // The row holding `localY`, the first or last one outside the rows.
        int radioRowAt(int localY, int count, int height) {
            int row = 0;
            while (row + 1 < count && radioRowTop(row + 1, count, height) <= localY) {
                ++row;
            }
            return row;
        }

    }

    ControlId UiTree::addDropdown(Box box, ControlId parent) {
        const ControlId id = add(ControlKind::Dropdown, box, parent);
        m_controls[id].font = FontId::Metal;
        m_controls[id].edgeAlpha = 1.0F;
        m_controls[id].backAlpha = 0.5F;
        m_drops[id];
        return id;
    }

    void UiTree::setDropdownItems(ControlId id, std::vector<DropItem> items) {
        DropState& state = m_drops.at(id);
        state.items = std::move(items);
        const int count = static_cast<int>(state.items.size());
        state.selected = count == 0 ? -1 : ensureRange(state.selected, 0, count - 1);
        state.topRow = 0;
        if (m_openDrop == id && count == 0) {
            m_openDrop = kNoControl;
        }
    }

    void UiTree::setDropdownSelected(ControlId id, int index) {
        DropState& state = m_drops.at(id);
        const int count = static_cast<int>(state.items.size());
        state.selected = count == 0 ? -1 : ensureRange(index, 0, count - 1);
    }

    namespace {

        // Remake shows the bar only for more than the list's rows.
        bool dropHasBar(const DropState& state) {
            return static_cast<int>(state.items.size()) > state.maxRows;
        }

        // The column list's scroll maths over the drop list's rows, so the bar is drawn and dragged alike.
        ColumnListState dropScrollModel(const DropState& state) {
            ColumnListState model;
            model.rowHeight = UiTree::kDropRowHeight;
            model.showHeader = false;
            for (std::size_t i = 0; i < state.items.size(); ++i) {
                model.addRow(static_cast<int>(i), {});
            }
            model.topRow = state.topRow;
            model.thumbGrab = state.thumbGrab;
            return model;
        }

    }

    // The open list sits right under the box, as wide as the box, up to `maxRows` rows.
    Box UiTree::dropListBox(ControlId id) const {
        const Box abs = absoluteBox(id);
        const int rows = std::min(static_cast<int>(m_drops.at(id).items.size()), m_drops.at(id).maxRows);
        return {abs.x, abs.y + abs.height, abs.width, rows * kDropRowHeight};
    }

    void UiTree::closeStaleDropdown() {
        if (m_openDrop == kNoControl) {
            return;
        }
        const bool columns = m_controls[m_openDrop].kind == ControlKind::DropColumns;
        if (!m_controls[m_openDrop].enabled || !shown(m_openDrop) ||
            (columns && m_dropCols.at(m_openDrop).list.rows().empty())) {
            m_openDrop = kNoControl;
        }
    }

    ControlId UiTree::addEdit(Box box, ControlId parent) {
        const ControlId id = add(ControlKind::Edit, box, parent);
        Control& c = m_controls[id];
        c.font = FontId::Grey;
        c.edgeAlpha = 1.0F;
        c.backAlpha = 0.5F;
        m_edits.emplace(id, EditBox(kEditDefaultMax, AllowedChars::Text));
        return id;
    }

    void UiTree::clearFocus() noexcept {
        m_focusEdit = kNoControl;
        clearMemoFocus();
    }

    void UiTree::focusEdit(ControlId id) {
        clearMemoFocus();
        if (id != kNoControl && m_controls[id].enabled && shown(id)) {
            if (m_focusEdit != id) {
                m_blinkStartMs = m_nowMs;
            }
            m_focusEdit = id;
        } else {
            m_focusEdit = kNoControl;
        }
    }

    // A left press focuses the edit under the pointer or, anywhere else, drops the focus; the focused edit
    // then edits with this frame's keys.
    void UiTree::updateEdit(const platform::Input& input) {
        if (m_focusEdit != kNoControl && (!m_controls[m_focusEdit].enabled || !shown(m_focusEdit))) {
            m_focusEdit = kNoControl;
        }
        if (!input.isDown(platform::MouseButton::Left) || input.focusLost() || m_focusEdit != m_dragEdit) {
            m_dragEdit = kNoControl;
        }
        bool pointed = false;
        if (!input.focusLost() && input.wasPressed(platform::MouseButton::Left)) {
            if (m_hovered != kNoControl && m_controls[m_hovered].kind == ControlKind::Edit) {
                focusEdit(m_hovered);
                if (m_focusEdit == m_hovered) {
                    const bool extend = input.modifiersAtPress(platform::MouseButton::Left).shift;
                    m_edits.at(m_hovered).setCaret(editCaretAt(m_hovered, m_pointerX), extend);
                    m_dragEdit = m_hovered;
                    pointed = true;
                }
            } else {
                m_focusEdit = kNoControl;
            }
        } else if (m_dragEdit != kNoControl) {
            EditBox& dragged = m_edits.at(m_dragEdit);
            const std::size_t caret = dragged.caret();
            dragged.setCaret(editCaretAt(m_dragEdit, m_pointerX), true);
            pointed = dragged.caret() != caret;
        }
        if (m_focusEdit == kNoControl) {
            return;
        }
        EditBox& edit = m_edits.at(m_focusEdit);
        const std::size_t caret = edit.caret();
        if (edit.update(input) || edit.caret() != caret || pointed) {
            m_blinkStartMs = m_nowMs;
        }
    }

    // TKMDropList: a left press on the box opens the list; with it open the row under the pointer is only
    // highlighted, a press that began on a row and is released over a row chooses it and closes the list, a
    // press elsewhere or Esc closes it (Remake's full-screen shape swallows that press, so does the pressed
    // state here). The open list takes the pointer over any control.
    void UiTree::updateDropdown(const platform::Input& input, int x, int y, UiUpdate& result) {
        using platform::MouseButton;
        closeStaleDropdown();
        if (input.focusLost()) {
            return;
        }
        const bool press = m_pressed == kNoControl && input.wasPressed(MouseButton::Left);
        const auto isKind = [this](ControlId id, ControlKind kind) {
            return id != kNoControl && m_controls[id].kind == kind;
        };
        // A list that stays open (DropColumns without autoClose) gives way to any other drop-down pressed
        // while it is open: Remake has no shape behind it, so the other box opens as usual. Only one list is
        // open at a time here, so the first closes.
        if (press && isKind(m_openDrop, ControlKind::DropColumns) && m_hovered != m_openDrop &&
            (isKind(m_hovered, ControlKind::Dropdown) || isKind(m_hovered, ControlKind::DropColumns)) &&
            !m_dropCols.at(m_openDrop).autoClose) {
            m_openDrop = kNoControl;
        }
        if (isKind(m_openDrop, ControlKind::DropColumns) ||
            (m_openDrop == kNoControl && isKind(m_hovered, ControlKind::DropColumns))) {
            updateDropColumns(input, x, y, result);
            return;
        }
        if (m_openDrop == kNoControl) {
            if (press && m_hovered != kNoControl && m_controls[m_hovered].kind == ControlKind::Dropdown &&
                !m_drops.at(m_hovered).items.empty()) {
                DropState& state = m_drops.at(m_hovered);
                const int count = static_cast<int>(state.items.size());
                if (state.selected < state.topRow || state.selected >= state.topRow + state.maxRows) {
                    state.topRow = state.selected;
                }
                state.topRow = ensureRange(state.topRow, 0, std::max(count - state.maxRows, 0));
                state.pointerRow = state.cameFromRow = -1;
                state.rowPressed = false;
                m_openDrop = m_pressed = m_hovered;
                m_pressedButton = MouseButton::Left;
            }
            return;
        }
        const ControlId id = m_openDrop;
        DropState& state = m_drops.at(id);
        const Box list = dropListBox(id);
        const bool inList = input.pointerInside() && list.contains(x, y);
        if (inList) {
            m_hovered = id;
        }
        if (input.wasPressed(platform::Key::Escape)) {
            m_openDrop = kNoControl;
            return;
        }
        const int count = static_cast<int>(state.items.size());
        if (inList && input.scroll().y != 0.0F) {
            state.topRow = ensureRange(state.topRow + (input.scroll().y > 0.0F ? -1 : 1), 0,
                                       std::max(count - state.maxRows, 0));
        }
        if (press) {
            m_pressed = m_hovered = id;
            m_pressedButton = MouseButton::Left;
            m_openDrop = inList ? id : kNoControl;
            state.onScrollBar = false;
            state.thumbGrab = -1;
            state.rowPressed = inList;
            if (inList && dropHasBar(state) && x >= list.x + list.width - kScrollBarWidth) {
                state.rowPressed = false;
                // Same as the column list: the arrows step a row, on the track the thumb's centre jumps to
                // the pointer and the drag goes on from there, on the thumb it is held where grabbed.
                state.onScrollBar = true;
                ColumnListState model = dropScrollModel(state);
                const int localY = y - list.y;
                const int size = model.thumbSize(list.height);
                const int top = list.y + kScrollBarWidth + model.thumbTop(list.height);
                if (localY < kScrollBarWidth || localY >= list.height - kScrollBarWidth) {
                    model.scrollTo(model.topRow + (localY < kScrollBarWidth ? -1 : 1), list.height);
                    state.topRow = model.topRow;
                } else {
                    state.thumbGrab = y >= top && y < top + size ? y - top : size / 2;
                }
            }
        }
        if (state.onScrollBar && m_pressed == id) {
            if (state.thumbGrab >= 0 && input.isDown(MouseButton::Left)) {
                ColumnListState model = dropScrollModel(state);
                model.scrollTo(
                    model.rowAtThumbTop(y - list.y - kScrollBarWidth - state.thumbGrab, list.height),
                    list.height);
                state.topRow = model.topRow;
            }
            if (input.wasReleased(MouseButton::Left)) {
                state.onScrollBar = false;
                state.thumbGrab = -1;
            }
            return; // the bar never selects a row nor closes the list
        }
        const int row = state.topRow + (y - list.y) / kDropRowHeight;
        if (inList) {
            if (row != state.pointerRow) {
                state.cameFromRow = state.pointerRow;
                state.pointerRow = row;
            }
        } else {
            state.pointerRow = -1;
            state.cameFromRow = -1;
        }
        if (!input.wasReleased(MouseButton::Left)) {
            return;
        }
        const bool chosen = inList && m_pressed == id && state.rowPressed;
        state.rowPressed = false;
        if (!chosen) {
            return;
        }
        // The choice is made once, here, and the list closes with it: a layout change after it can select
        // nothing, and a press or a drag over the rows only highlights.
        int index = row;
        // A separator is not a choice: a pointer that came from above passes to the row below, one that came
        // from below to the row above.
        if (!state.items[static_cast<std::size_t>(row)].selectable) {
            index = ensureRange(state.cameFromRow < row ? row + 1 : row - 1, 0, count - 1);
        }
        if (index != state.selected && state.items[static_cast<std::size_t>(index)].selectable) {
            state.selected = index;
            result.dropChanges.push_back({id, index});
        }
        m_openDrop = kNoControl;
    }

    Box UiTree::absoluteBox(ControlId id) const {
        Box box = m_controls[id].box;
        for (ControlId p = m_controls[id].parent; p != kNoControl; p = m_controls[p].parent) {
            box.x += m_controls[p].box.x;
            box.y += m_controls[p].box.y;
        }
        return box;
    }

    bool UiTree::shown(ControlId id) const {
        for (; id != kNoControl; id = m_controls[id].parent) {
            if (!m_controls[id].visible) {
                return false;
            }
        }
        return true;
    }

    bool UiTree::clickable(ControlId id) const {
        if (id == kNoControl) {
            return false;
        }
        const Control& c = m_controls[id];
        return c.enabled && shown(id) &&
               (c.kind == ControlKind::Button || c.kind == ControlKind::Radio ||
                c.kind == ControlKind::Checkbox || c.kind == ControlKind::Chart ||
                ((c.kind == ControlKind::Image || c.kind == ControlKind::Minimap) && c.interactive));
    }

    // A control takes the pointer when it is enabled and is a button, an interactive image or has a hint;
    // backgrounds and plain labels do not, so a panel column is the game's to claim as a whole. Disabled
    // controls are skipped as in Remake's HitControl: no hover, no hint, and the control below can be hit.
    // The topmost control wins, i.e. the last one drawn. Under a modal only its subtree counts.
    bool UiTree::inModal(ControlId id) const {
        for (; id != kNoControl; id = m_controls[id].parent) {
            if (id == m_modal) {
                return true;
            }
        }
        return false;
    }

    ControlId UiTree::hitTest(int x, int y) const {
        const bool underModal = modalActive();
        for (auto it = m_order.rbegin(); it != m_order.rend(); ++it) {
            const ControlId id = *it;
            const Control& c = m_controls[id];
            if (underModal && !inModal(id)) {
                continue;
            }
            const bool takes =
                c.enabled && (c.kind == ControlKind::Button || c.kind == ControlKind::TrackBar ||
                              c.kind == ControlKind::ColumnList || c.kind == ControlKind::Radio ||
                              c.kind == ControlKind::Dropdown || c.kind == ControlKind::DropColumns ||
                              c.kind == ControlKind::Checkbox || c.kind == ControlKind::Memo ||
                              c.kind == ControlKind::Minimap || c.kind == ControlKind::Chart ||
                              c.kind == ControlKind::Edit || c.interactive || !c.hint.empty());
            if (!takes || !shown(id)) {
                continue;
            }
            const Box abs = absoluteBox(id);
            if (!abs.contains(x, y)) {
                continue;
            }
            if (c.kind == ControlKind::Radio && !radioContains(c, m_radios.at(id), abs, x, y)) {
                continue;
            }
            return id;
        }
        return kNoControl;
    }

    // TKMTrackBar: the thumb is as wide as the digit in the metal font plus 24 px unless the control sets it.
    int UiTree::trackThumbWidth(const Control& c) const {
        if (c.thumbWidth > 0) {
            return c.thumbWidth;
        }
        const UiFont& source = m_assets.fonts[static_cast<std::size_t>(FontId::Metal)];
        const int digit = source.font != nullptr ? measureText(*source.font, source.atlasSet, "5").width : 0;
        return digit + 24;
    }

    // The 20 px bar strip; under the 20 px caption strip when there is a caption.
    Box UiTree::trackStrip(const Control& c, Box abs) {
        const int top = c.text.empty() ? 0 : 20;
        return {abs.x, abs.y + top, abs.width, 20};
    }

    // round((x - thumb / 2) / (width - thumb - 4) * max) in integers, halves up, clamped to the range.
    int UiTree::trackValueAt(const Control& c, Box abs, int x) const {
        const int thumb = trackThumbWidth(c);
        const int span = abs.width - thumb - 4;
        if (span <= 0) {
            return c.maxValue;
        }
        const long long numerator = static_cast<long long>(2 * (x - abs.x) - thumb) * c.maxValue;
        if (numerator <= 0) {
            return 0;
        }
        return ensureRange(static_cast<int>((numerator + span) / (2LL * span)), 0, c.maxValue);
    }

    void UiTree::setTrackValue(ControlId id, int value, UiUpdate& result) {
        Control& c = m_controls[id];
        value = ensureRange(value, 0, c.maxValue);
        if (value != c.value) {
            c.value = value;
            result.changes.push_back({id, value});
        }
    }

    namespace {

        platform::Modifiers heldModifiers(const platform::Input& input) {
            return {.shift = input.isDown(platform::Key::Shift),
                    .ctrl = input.isDown(platform::Key::Ctrl),
                    .alt = input.isDown(platform::Key::Alt)};
        }

    }

    UiUpdate UiTree::update(const platform::Input& input) {
        return update(input, m_clock.nowNs() / 1'000'000);
    }

    UiUpdate UiTree::update(const platform::Input& input, std::int64_t nowMs) {
        using platform::MouseButton;
        UiUpdate result;
        m_nowMs = nowMs;
        if (input.focusLost()) {
            m_pressed = kNoControl; // Focus loss cancels a held press.
        }
        const bool pressBefore = m_pressed != kNoControl;
        if (!pressBefore) {
            m_repeated = false;
            m_holdCancelled = false;
        }

        // Whole logical pixels: the framebuffer pixel is floored first, so the scale divides an integer.
        const platform::PointerPosition pointer = input.pointer();
        const int pointerX = static_cast<int>(std::floor(pointer.x)) * 100 / m_pointerScale;
        const int pointerY = static_cast<int>(std::floor(pointer.y)) * 100 / m_pointerScale;
        const ControlId hovered = input.pointerInside() ? hitTest(pointerX, pointerY) : kNoControl;
        if (hovered != m_hovered) {
            m_hoverSinceMs = nowMs;
        }
        m_hovered = hovered;
        m_pointerX = pointerX;
        m_pointerY = pointerY;
        for (auto& [id, chart] : m_charts) {
            chart.hoverLine =
                id == m_hovered ? chartLegendRowAt(chart, absoluteBox(id), pointerX, pointerY) : -1;
        }

        // Track bars: a left press in the bar strip starts a drag, the value follows the pointer while the
        // button is held and the pointer is within the strip's rows, the wheel steps by one.
        updatePopUp(input, pointerX, pointerY, result);
        updateDropdown(input, pointerX, pointerY, result);
        const auto isTrackBar = [this](ControlId id) {
            return id != kNoControl && m_controls[id].kind == ControlKind::TrackBar;
        };
        if (!input.focusLost()) {
            if (m_pressed == kNoControl && input.wasPressed(MouseButton::Left) && isTrackBar(m_hovered) &&
                trackStrip(m_controls[m_hovered], absoluteBox(m_hovered)).contains(pointerX, pointerY)) {
                m_pressed = m_hovered;
                m_pressedButton = MouseButton::Left;
            }
            if (isTrackBar(m_pressed) && m_controls[m_pressed].enabled &&
                (input.wasPressed(MouseButton::Left) || input.isDown(MouseButton::Left))) {
                const Box abs = absoluteBox(m_pressed);
                const Box strip = trackStrip(m_controls[m_pressed], abs);
                if (pointerY >= strip.y && pointerY < strip.y + strip.height) {
                    setTrackValue(m_pressed, trackValueAt(m_controls[m_pressed], abs, pointerX), result);
                }
            } else if (m_pressed == kNoControl && isTrackBar(m_hovered) && input.scroll().y != 0.0F) {
                setTrackValue(m_hovered, m_controls[m_hovered].value + (input.scroll().y > 0.0F ? 1 : -1),
                              result);
            }
        }

        if (m_hovered != m_wheelControl) {
            m_wheelControl = m_hovered;
            m_wheelCarry = 0.0F;
        }
        if (!input.focusLost() && m_pressed == kNoControl && m_hovered != kNoControl &&
            m_controls[m_hovered].wheels) {
            m_wheelCarry += input.scroll().y;
            const float notches = std::trunc(m_wheelCarry);
            if (notches != 0.0F) {
                m_wheelCarry -= notches;
                result.wheels.push_back({m_hovered, static_cast<int>(notches), heldModifiers(input)});
            }
        }

        // Column lists: the press selects (or reports a header click), a held button drags the selection.
        // Memos share their scrolling.
        for (auto& [id, state] : m_lists) {
            state.scrollTo(state.topRow, absoluteBox(id).height); // the rows may have been refilled
        }
        const auto scrolls = [this](ControlId id) {
            return id != kNoControl && (m_controls[id].kind == ControlKind::ColumnList ||
                                        m_controls[id].kind == ControlKind::Memo);
        };
        bool listPress = false;
        if (!input.focusLost()) {
            if (m_pressed == kNoControl && scrolls(m_hovered)) {
                m_lists.at(m_hovered).scrollWheel(input.scroll().y, absoluteBox(m_hovered).height);
            }
            listPress = m_pressed == kNoControl && input.wasPressed(MouseButton::Left) && scrolls(m_hovered);
            if (listPress) {
                m_pressed = m_hovered;
                m_pressedButton = MouseButton::Left;
                if (m_controls[m_hovered].kind == ControlKind::Memo) {
                    m_keyList = kNoControl; // a pressed memo takes the focus: the list greys out
                }
            }
            if (scrolls(m_pressed) && (listPress || input.isDown(MouseButton::Left))) {
                pointColumnList(m_pressed, pointerX, pointerY, listPress, result);
            }
        }

        updateEdit(input);
        updateMemo(input, listPress);

        const bool underModal = modalActive();
        if (underModal) {
            if (input.wasPressed(platform::Key::Enter)) {
                result.modalKey = ModalKey::Confirm;
            } else if (input.wasPressed(platform::Key::Escape)) {
                result.modalKey = ModalKey::Cancel;
            }
        } else if (m_keyList != kNoControl && shown(m_keyList)) {
            keyColumnList(m_keyList, input, result);
        }

        for (const MouseButton button : {MouseButton::Left, MouseButton::Right}) {
            if (!input.focusLost() && m_pressed == kNoControl && input.wasPressed(button) &&
                clickable(m_hovered)) {
                m_pressed = m_hovered;
                m_pressedButton = button;
                m_repeatAtMs = nowMs + kHoldDelayMs;
            }
            if (m_pressed == kNoControl || button != m_pressedButton) {
                continue;
            }
            if (m_controls[m_pressed].repeats) {
                // Not resumed when the button comes back: it may then stand for something else.
                m_holdCancelled = m_holdCancelled || !clickable(m_pressed);
                if (!m_holdCancelled && !input.wasReleased(button) && input.isDown(button) &&
                    m_hovered == m_pressed && nowMs >= m_repeatAtMs) {
                    result.clicks.push_back({m_pressed, button, heldModifiers(input), pointerX, pointerY});
                    m_repeatAtMs = nowMs + kHoldRepeatMs; // one per update, however late it comes
                    m_repeated = true;
                }
            }
            if (input.wasReleased(button)) {
                if (m_hovered == m_pressed && clickable(m_pressed) &&
                    m_controls[m_pressed].kind == ControlKind::Radio) {
                    // The release picks the item; a click on the selected one changes nothing unless the
                    // group lets it be unchecked.
                    RadioState& radio = m_radios.at(m_pressed);
                    const int count = static_cast<int>(radio.items.size());
                    const Box abs = absoluteBox(m_pressed);
                    if (count > 0 && abs.height >= count) {
                        int index = radioRowAt(pointerY - abs.y, count, abs.height);
                        if (radio.itemEnabled(index)) {
                            if (index == radio.selected && radio.allowUncheck) {
                                index = -1;
                            }
                            if (index != radio.selected) {
                                radio.selected = index;
                                result.radioChanges.push_back({m_pressed, index});
                            }
                        }
                    }
                } else if (m_hovered == m_pressed && clickable(m_pressed) &&
                           m_controls[m_pressed].kind == ControlKind::Checkbox) {
                    Control& box = m_controls[m_pressed];
                    box.value = box.value == 0 ? 1 : 0;
                    result.checkChanges.push_back({m_pressed, box.value != 0});
                } else if (m_hovered == m_pressed && clickable(m_pressed) &&
                           m_controls[m_pressed].kind == ControlKind::Chart) {
                    // A release on a legend row shows or hides that line.
                    ChartState& chart = m_charts.at(m_pressed);
                    if (const int row = chartLegendRowAt(chart, absoluteBox(m_pressed), pointerX, pointerY);
                        row >= 0) {
                        chart.hidden.resize(chart.lines.size(), false);
                        chart.hidden[static_cast<std::size_t>(row)] =
                            !chart.hidden[static_cast<std::size_t>(row)];
                    }
                } else if (m_hovered == m_pressed && clickable(m_pressed) &&
                           (m_repeated || !m_holdCancelled)) {
                    // A hold that has repeated has done its work: the release only sounds.
                    if (!m_repeated) {
                        result.clicks.push_back(
                            {m_pressed, button, input.modifiersAtRelease(button), pointerX, pointerY});
                    }
                    if (const Control& clicked = m_controls[m_pressed]; clicked.kind == ControlKind::Button) {
                        result.clickSound = clicked.flat || result.clickSound == ClickSound::Flat
                                                ? ClickSound::Flat
                                                : ClickSound::Button;
                    }
                }
                m_pressed = kNoControl;
            } else if (!input.isDown(button)) {
                m_pressed = kNoControl;
            }
        }
        result.captured = m_hovered != kNoControl || pressBefore || (underModal && input.pointerInside());
        return result;
    }

    void UiTree::drawText(render::UiDrawList& list, FontId font, std::string_view text, int x, int y,
                          const TextOptions& options, int clipWidth) const {
        const UiFont& source = m_assets.fonts[static_cast<std::size_t>(font)];
        // Colour 0 draws nothing, as in Remake.
        if (source.font == nullptr || options.defaultColor == 0) {
            return;
        }
        const TextLayout layout = layoutText(*source.font, source.atlasSet, text, options);
        // The clip is on X only, as in Remake: the scissor spans far beyond the text vertically.
        if (clipWidth > 0) {
            list.pushScissor(x, -kNoClipY, clipWidth, 2 * kNoClipY);
        }
        std::size_t drawn = layout.glyphs.size();
        if (options.maxLines > 0 && layout.lines.size() > static_cast<std::size_t>(options.maxLines)) {
            drawn = layout.lines[static_cast<std::size_t>(options.maxLines)].firstGlyph;
        }
        for (std::size_t i = 0; i < drawn; ++i) {
            const PlacedGlyph& placed = layout.glyphs[i];
            const data::FntxGlyph& g = *placed.glyph;
            list.glyph({source.firstPage + g.atlasIndex, g.atlasX, g.atlasY, g.atlasWidth, g.atlasHeight,
                        x + placed.x, y + placed.y, colorOf(placed.color), source.mode});
        }
        if (clipWidth > 0) {
            list.popScissor();
        }
    }

    // The character boundary nearest to `x`, measured the way drawEdit places the text.
    std::size_t UiTree::editCaretAt(ControlId id, int x) const {
        const Control& c = m_controls[id];
        const EditBox& edit = m_edits.at(id);
        const UiFont& source = m_assets.fonts[static_cast<std::size_t>(c.font)];
        if (source.font == nullptr) {
            return edit.text().size();
        }
        TextOptions options;
        options.markup = c.markup;
        const int relative = x - (absoluteBox(id).x + 4);
        std::size_t best = 0;
        int bestDistance = std::abs(relative);
        for (std::size_t count = 1; count <= edit.text().size(); ++count) {
            const int width =
                measureText(*source.font, source.atlasSet, edit.text().substr(0, count), options).width;
            if (std::abs(relative - width) < bestDistance) {
                bestDistance = std::abs(relative - width);
                best = count;
            }
        }
        return best;
    }

    void UiTree::drawEdit(render::UiDrawList& list, const Control& c, const EditBox& edit, bool focused,
                          Box abs) const {
        drawBevel(list, abs, c.edgeAlpha, c.backAlpha);
        const std::uint32_t color = c.enabled ? c.textColor : kLabelDisabled;
        TextOptions options;
        options.defaultColor = color;
        options.markup = c.markup;
        const UiFont& source = m_assets.fonts[static_cast<std::size_t>(c.font)];
        if (focused && edit.hasSelection() && source.font != nullptr) {
            const auto widthTo = [&](std::size_t count) {
                return measureText(*source.font, source.atlasSet, edit.text().substr(0, count), options)
                    .width;
            };
            const int left = std::min(widthTo(edit.selectionBegin()), abs.width - 8);
            const int right = std::min(widthTo(edit.selectionEnd()), abs.width - 8);
            list.fillRect(
                {abs.x + 4 + left, abs.y + 3, right - left, abs.height - 6, colorOf(kTextSelection)});
        }
        drawText(list, c.font, edit.text(), abs.x + 4, abs.y + 3, options, abs.width - 8);
        if (!focused || source.font == nullptr || (m_nowMs - m_blinkStartMs) / kEditBlinkMs % 2 != 0) {
            return;
        }
        const int textWidth =
            measureText(*source.font, source.atlasSet, edit.text().substr(0, edit.caret()), options).width;
        list.fillRect({abs.x + 2 + textWidth, abs.y + 2, 3, abs.height - 4, colorOf(color)});
    }

    void UiTree::drawImage(render::UiDrawList& list, const Control& c, Box abs, bool hover) const {
        const SpriteSize native = m_assets.spriteSize(c.sprite);
        if (native.width <= 0 || native.height <= 0) {
            return;
        }
        const bool tiled = c.tileX || c.tileY;
        const Placement px = placeOnAxis(abs.width, native.width, c.anchors.left, c.anchors.right, c.tileX);
        const Placement py = placeOnAxis(abs.height, native.height, c.anchors.top, c.anchors.bottom, c.tileY);
        render::UiSprite sprite;
        sprite.sprite = c.sprite;
        sprite.x = abs.x + px.offset;
        sprite.y = abs.y + py.offset;
        sprite.tiled = tiled;
        // With tiling on, the renderer ignores drawWidth/drawHeight: both opposite anchors on the untiled
        // axis then tile it as well instead of stretching. Without tiling the extents are the drawn size.
        (tiled ? sprite.width : sprite.drawWidth) = px.extent;
        (tiled ? sprite.height : sprite.drawHeight) = py.extent;
        sprite.lightness = c.lightness + (hover ? c.hoverLift : 0.0F);
        sprite.enabled = c.enabled && c.imageEnabled;
        sprite.teamColor = c.teamColor;
        list.sprite(sprite);
    }

    void UiTree::drawButton(render::UiDrawList& list, const Control& c, Box abs, bool hover,
                            bool down) const {
        const int d = down ? 1 : 0;
        const int w = abs.width;
        const int h = abs.height;

        // The stone background is shown at 2x and continues under neighbouring buttons (Write3DButton). The
        // texel window follows the position on the page, not on screen: Remake uses the screen position, so
        // the pattern moved whenever the window width moved the centred page (deviation #53). A screenStone
        // root keeps the window position: 402 darkens from top to bottom, so the window's y sets the shade.
        const render::UiSpriteId stone =
            c.background != render::kNoUiSprite ? c.background : m_assets.atlas.gui(kStoneBackground);
        const SpriteSize back = m_assets.spriteSize(stone);
        if (back.width > 0 && back.height > 0) {
            const int px = abs.x - m_drawOriginX;
            const int py = abs.y - m_drawOriginY;
            const float shiftX =
                static_cast<float>(back.width) * static_cast<float>((px + w / 2) / back.width) / 2.0F;
            const float shiftY =
                static_cast<float>(back.height) * static_cast<float>((py + h / 2) / back.height) / 2.0F;
            const auto edge = [](float v, int size) { return std::clamp(v, 0.0F, static_cast<float>(size)); };
            render::UiSprite sprite;
            sprite.sprite = stone;
            sprite.x = abs.x;
            sprite.y = abs.y;
            sprite.drawWidth = w;
            sprite.drawHeight = h;
            sprite.source =
                render::UiTexelRect{edge(static_cast<float>(px - d) / 2.0F - shiftX, back.width),
                                    edge(static_cast<float>(py - d) / 2.0F - shiftY, back.height),
                                    edge(static_cast<float>(px + w - d) / 2.0F - shiftX, back.width),
                                    edge(static_cast<float>(py + h - d) / 2.0F - shiftY, back.height)};
            list.sprite(sprite);
        }

        // Four chamfered edges, light from the top left; pressed inverts them.
        const int chamfer = std::min(w, h) > 25 ? 3 : 2;
        const float c1 = down ? 0.0F : 1.0F;
        const float c2 = down ? 1.0F : 0.0F;
        const int x0 = abs.x;
        const int y0 = abs.y;
        const int x1 = abs.x + w;
        const int y1 = abs.y + h;
        const auto quad = [&list](render::UiPoint a, render::UiPoint b, render::UiPoint cc,
                                  render::UiPoint dd, float shade, float alpha) {
            list.quad({{a, b, cc, dd}, {shade, shade, shade, alpha}, render::UiBlend::Alpha});
        };
        quad({x0, y0}, {x1, y0}, {x1 - chamfer, y0 + chamfer}, {x0 + chamfer, y0 + chamfer}, c1, 0.7F);
        quad({x0, y0}, {x0 + chamfer, y0 + chamfer}, {x0 + chamfer, y1 - chamfer}, {x0, y1}, c1, 0.6F);
        quad({x1, y0}, {x1, y1}, {x1 - chamfer, y1 - chamfer}, {x1 - chamfer, y0 + chamfer}, c2, 0.5F);
        quad({x0, y1}, {x0 + chamfer, y1 - chamfer}, {x1 - chamfer, y1 - chamfer}, {x1, y1}, c2, 0.4F);

        const SpriteSize icon = m_assets.spriteSize(c.sprite);
        if (icon.width > 0 && icon.height > 0) {
            Control image;
            image.sprite = c.sprite;
            image.anchors = {false, false, false, false}; // centred
            // Remake's ShowImageEnabled defaults to true: a disabled button's icon stays at full brightness
            // under the black overlay below.
            image.enabled = c.imageEnabled;
            image.teamColor = c.teamColor;
            drawImage(list, image, {abs.x + d, abs.y + d, w, h}, false);
        }

        if (hover) {
            list.fillRect({x0, y0, w, h, {1.0F, 1.0F, 1.0F, kButtonHover}});
        }
        if (!c.enabled) {
            list.fillRect({x0, y0, w, h, {0.0F, 0.0F, 0.0F, kButtonDisabled}});
        }

        // The caption goes over the overlays, clipped to the button.
        const UiFont& source = m_assets.fonts[static_cast<std::size_t>(c.font)];
        if (!(icon.width > 0 && icon.height > 0) && !c.text.empty() && source.font != nullptr) {
            TextOptions options;
            options.align = TextAlign::Center;
            options.boxWidth = w;
            options.defaultColor = c.enabled ? c.textColor : kGray;
            const int textHeight = measureText(*source.font, source.atlasSet, c.text).height;
            drawText(list, c.font, c.text, abs.x + d, abs.y + h / 2 - textHeight / 2 + 2 + d, options, w);
        }
    }

    // TKMButtonFlat: the bevel, the fill if any, the icon at native size in the middle, a white 0x40 veil one
    // pixel inside under the pointer, the caption (colour markup applied) when there is no icon, and a one
    // pixel white outline while down; nothing shifts.
    void UiTree::drawFlatButton(render::UiDrawList& list, const Control& c, Box abs, bool hover,
                                bool down) const {
        drawBevel(list, abs, c.edgeAlpha, c.backAlpha);
        if (c.fill) {
            list.fillRect({abs.x + 1, abs.y + 1, abs.width - 2, abs.height - 2, colorOf(*c.fill)});
        }
        const SpriteSize icon = m_assets.spriteSize(c.sprite);
        if (icon.width > 0 && icon.height > 0) {
            Control image;
            image.sprite = c.sprite;
            image.anchors = {false, false, false, false}; // centred
            image.teamColor = c.teamColor;
            Box area = abs;
            if (c.fitIcon && (icon.width > abs.width - 2 || icon.height > abs.height - 2)) {
                area = {abs.x + 1, abs.y + 1, abs.width - 2, abs.height - 2};
                image.anchors = {true, true, true, true}; // stretched over the area
            }
            drawImage(list, image, area, false);
        }
        if (hover) {
            list.fillRect({abs.x + 1, abs.y + 1, abs.width - 2, abs.height - 2, {1.0F, 1.0F, 1.0F, 0.25F}});
        }
        const UiFont& source = m_assets.fonts[static_cast<std::size_t>(c.font)];
        if (!(icon.width > 0 && icon.height > 0) && !c.text.empty() && source.font != nullptr) {
            TextOptions options;
            options.align = TextAlign::Center;
            options.boxWidth = abs.width;
            options.defaultColor = c.enabled ? c.textColor : kGray;
            const int textHeight = measureText(*source.font, source.atlasSet, c.text).height;
            drawText(list, c.font, c.text, abs.x, abs.y + abs.height / 2 - textHeight / 2 + 2, options,
                     abs.width);
        }
        if (down) {
            const UiColor white{1.0F, 1.0F, 1.0F, 1.0F};
            list.fillRect({abs.x, abs.y, abs.width, 1, white});
            list.fillRect({abs.x, abs.y + abs.height - 1, abs.width, 1, white});
            list.fillRect({abs.x, abs.y + 1, 1, abs.height - 2, white});
            list.fillRect({abs.x + abs.width - 1, abs.y + 1, 1, abs.height - 2, white});
        }
    }

    // TKMImageStack: `count` copies of the sprite in `columns` columns, shrunk to fit the box with the
    // sprite's proportions (at least 8 x 6), the grid centred; the highlighted index uses sprite2.
    void UiTree::drawImageStack(render::UiDrawList& list, const Control& c, Box abs) const {
        const SpriteSize native = m_assets.spriteSize(c.sprite);
        if (c.count <= 0 || native.width <= 0 || native.height <= 0) {
            return;
        }
        const int columns = std::max(1, c.columns);
        const int rows = (c.count + columns - 1) / columns;
        int drawWidth = ensureRange(abs.width / columns, 8, native.width);
        int drawHeight = ensureRange(abs.height / rows, 6, native.height);
        const double aspect = static_cast<double>(native.width) / native.height;
        if (drawHeight * aspect <= drawWidth) {
            drawWidth = roundHalfEven(drawHeight * aspect);
        } else {
            drawHeight = roundHalfEven(drawWidth / aspect);
        }
        const int stepX = abs.width / columns;
        const int stepY = abs.height / rows;
        const int originX = abs.x + (abs.width - stepX * (columns - 1) - drawWidth) / 2;
        const int originY = abs.y + (abs.height - stepY * (rows - 1) - drawHeight) / 2;
        for (int i = 0; i < c.count; ++i) {
            render::UiSprite sprite;
            sprite.sprite = i == c.highlight && c.sprite2 != render::kNoUiSprite ? c.sprite2 : c.sprite;
            sprite.x = originX + stepX * (i % columns);
            sprite.y = originY + stepY * (i / columns);
            sprite.drawWidth = drawWidth;
            sprite.drawHeight = drawHeight;
            sprite.enabled = c.enabled;
            list.sprite(sprite);
        }
    }

    // TKMPercentBar's caption (combat-ui-hp-owner.md 2): the control's font, centred in the width less 4 px,
    // white over a black shadow one pixel right and down. The left caption is right-aligned to end where the
    // centred one starts, the right one left-aligned from where it ends. Empty captions draw nothing.
    void UiTree::drawBarCaption(render::UiDrawList& list, const Control& c, Box abs) const {
        const int y = abs.y + abs.height / 2 - 5 + c.textYOffset;
        const auto write = [&](std::string_view text, int x, TextAlign align, int boxWidth) {
            if (text.empty()) {
                return;
            }
            TextOptions options;
            options.align = align;
            options.boxWidth = boxWidth;
            options.defaultColor = kBlack;
            drawText(list, c.font, text, x + 1, y + 1, options);
            options.defaultColor = kWhite;
            drawText(list, c.font, text, x, y, options);
        };
        write(c.text, abs.x + 1, TextAlign::Center, abs.width - 4);
        if (c.leftText.empty() && c.rightText.empty()) {
            return;
        }
        int middleWidth = 0;
        const UiFont& source = m_assets.fonts[static_cast<std::size_t>(c.font)];
        if (source.font != nullptr && !c.text.empty()) {
            middleWidth = measureText(*source.font, source.atlasSet, c.text).width;
        }
        const int middleStart = abs.x + 1 + (abs.width - 4 - middleWidth) / 2;
        write(c.leftText, middleStart - (abs.width - 4), TextAlign::Right, abs.width - 4);
        write(c.rightText, middleStart + middleWidth, TextAlign::Left, abs.width - 4);
    }

    // TKMTrackBar: the caption on top, a bevel over the bar strip (2 px inset top and bottom), the thumb
    // (GUI sprite 132) slid along the strip with the value centred on it in the metal font.
    void UiTree::drawTrackBar(render::UiDrawList& list, const Control& c, Box abs) const {
        if (!c.text.empty()) {
            TextOptions options;
            options.boxWidth = abs.width;
            options.defaultColor = c.enabled ? c.textColor : kLabelDisabled;
            drawText(list, c.font, c.text, abs.x, abs.y, options, abs.width);
        }
        const Box strip = trackStrip(c, abs);
        drawBevel(list, {strip.x, strip.y + 2, strip.width, strip.height - 4}, c.edgeAlpha, c.backAlpha);

        const int thumb = trackThumbWidth(c);
        const int range = std::max(c.maxValue, 1);
        const int value = ensureRange(c.value, 0, range);
        const int thumbX = strip.x + (2 * (strip.width - thumb) * value + range) / (2 * range);
        const render::UiSpriteId sprite = gui(132);
        render::UiSprite thumbSprite;
        thumbSprite.sprite = sprite;
        thumbSprite.x = thumbX;
        thumbSprite.y = strip.y;
        thumbSprite.drawWidth = thumb;
        thumbSprite.drawHeight = m_assets.spriteSize(sprite).height;
        thumbSprite.enabled = c.enabled;
        list.sprite(thumbSprite);

        TextOptions options;
        options.align = TextAlign::Center;
        options.boxWidth = thumb;
        options.defaultColor = c.enabled ? kWhite : kLabelDisabled;
        drawText(list, FontId::Metal, c.thumbText.empty() ? std::to_string(value) : c.thumbText, thumbX,
                 strip.y + 3, options);
    }

    // TKMRadioGroup: per item a small bevel box (CheckSize - 4 square, CheckSize = the font's "x" height + 1)
    // with a centred "x" in it when selected, and the caption at CheckSize.
    void UiTree::drawRadio(render::UiDrawList& list, const Control& c, const RadioState& state,
                           Box abs) const {
        const int count = static_cast<int>(state.items.size());
        for (int i = 0; i < count; ++i) {
            drawCheckItem(list, c, abs.x, abs.y + radioRowTop(i, count, abs.height), abs.width,
                          i == state.selected, state.items[static_cast<std::size_t>(i)],
                          c.enabled && state.itemEnabled(i));
        }
    }

    // An item is hit only on its text, so a click beside a short caption does nothing: from the box's left
    // edge to the end of the caption (the check square included). Without a font the whole row counts. A
    // disabled item is never hit.
    bool UiTree::radioContains(const Control& c, const RadioState& state, Box abs, int x, int y) const {
        const int count = static_cast<int>(state.items.size());
        const UiFont& source = m_assets.fonts[static_cast<std::size_t>(c.font)];
        if (count <= 0 || abs.height < count) {
            return true;
        }
        const int index = radioRowAt(y - abs.y, count, abs.height);
        if (!state.itemEnabled(index)) {
            return false;
        }
        if (source.font == nullptr) {
            return true;
        }
        const int checkSize = measureText(*source.font, source.atlasSet, "x").height + 1;
        const int textWidth =
            measureText(*source.font, source.atlasSet, state.items[static_cast<std::size_t>(index)]).width;
        return x < abs.x + std::min(checkSize + textWidth, abs.width);
    }

    void UiTree::drawCheckbox(render::UiDrawList& list, const Control& c, Box abs) const {
        drawCheckItem(list, c, abs.x, abs.y, abs.width, c.value != 0, c.text, c.enabled);
    }

    // `width` is the item's box; the caption wraps to what is left of it when the control asks
    // (Control::wrap).
    void UiTree::drawCheckItem(render::UiDrawList& list, const Control& c, int x, int y, int width,
                               bool checked, const std::string& caption, bool enabled) const {
        const UiFont& source = m_assets.fonts[static_cast<std::size_t>(c.font)];
        const int markHeight =
            source.font != nullptr ? measureText(*source.font, source.atlasSet, "x").height : 0;
        const int checkSize = markHeight + 1;
        const int side = checkSize - 4;
        drawBevel(list, {x, y, side, side}, c.edgeAlpha, 0.3F);
        TextOptions options;
        if (checked) {
            options.align = TextAlign::Center;
            options.boxWidth = side;
            options.defaultColor = enabled ? kWhite : kLabelDisabled;
            drawText(list, c.font, "x", x, y + (side - markHeight) / 2, options);
        }
        options = {};
        options.boxWidth = width - checkSize;
        options.wrap = c.wrap;
        options.defaultColor = enabled ? c.textColor : kLabelDisabled;
        drawText(list, c.font, caption, x + checkSize, y, options);
    }

    // A colour row's swatch: rxGuiMain 30 at its native size, centred in `box` and tinted like a team flag
    // (Remake's WritePicture without anchors).
    void UiTree::drawSwatch(render::UiDrawList& list, const data::Rgb8& color, Box box) const {
        const render::UiSpriteId id = guiMain(30);
        const SpriteSize native = m_assets.spriteSize(id);
        if (native.width <= 0 || native.height <= 0) {
            return;
        }
        render::UiSprite sprite;
        sprite.sprite = id;
        sprite.x = box.x + (box.width - native.width) / 2;
        sprite.y = box.y + (box.height - native.height) / 2;
        sprite.drawWidth = native.width;
        sprite.drawHeight = native.height;
        sprite.teamColor = color;
        list.sprite(sprite);
    }

    // TKMDropList's closed box: a bevel, the selected item at (4, 4) in the font and the 20 px arrow button
    // (GUI 590) in the main menu's stone at the right end.
    void UiTree::drawDropdown(render::UiDrawList& list, const Control& c, const DropState& state,
                              Box abs) const {
        drawBevel(list, abs, c.edgeAlpha, c.backAlpha);
        drawDropArrow(list, c.enabled, gui(590), abs);
        if (state.selected >= 0) {
            const DropItem& item = state.items[static_cast<std::size_t>(state.selected)];
            if (item.swatch) {
                drawSwatch(list, *item.swatch,
                           {abs.x + 4, abs.y + 1, abs.width - abs.height - 8, kDropRowHeight});
            }
            TextOptions options;
            options.defaultColor = c.enabled ? c.textColor : kLabelDisabled;
            const int width = abs.width - abs.height - 8;
            drawText(list, c.font, state.items[static_cast<std::size_t>(state.selected)].text, abs.x + 4,
                     abs.y + 4, options, width);
        } else if (!state.emptyCaption.empty()) {
            TextOptions options;
            options.defaultColor = c.enabled ? c.textColor : kLabelDisabled;
            drawText(list, c.font, state.emptyCaption, abs.x + 4, abs.y + 4, options,
                     abs.width - abs.height - 8);
        }
    }

    // The Height x Height arrow button at the right end of a drop box, in the main menu's stone.
    void UiTree::drawDropArrow(render::UiDrawList& list, bool enabled, render::UiSpriteId sprite,
                               Box abs) const {
        Control arrow;
        arrow.enabled = enabled;
        arrow.background = m_assets.atlas.guiMain(kMenuBackground);
        arrow.sprite = sprite;
        drawButton(list, arrow, {abs.x + abs.width - abs.height, abs.y, abs.height, abs.height}, false,
                   false);
    }

    // TKMDropColumns' closed box: a bevel, the selected row's flagged columns painted by the list's row
    // painter at the box's top left (or the default caption at (4, 4)) and the arrow button. Without
    // autoClose the arrow turns up (GUI 591) while the list is open.
    void UiTree::drawDropColumns(render::UiDrawList& list, const Control& c, const DropColumnsState& state,
                                 bool open, Box abs) const {
        drawBevel(list, abs, c.edgeAlpha, c.backAlpha);
        drawDropArrow(list, c.enabled, gui(open && !state.autoClose ? 591 : 590), abs);
        const int width = abs.width - abs.height;
        if (const int row = state.list.selectedRow(); row >= 0) {
            drawListCells(list, state.list, state.listFont, state.list.rows()[static_cast<std::size_t>(row)],
                          abs.x, abs.y, width, &state.showWhenClosed, -1, c.enabled);
        } else if (!state.defaultCaption.empty()) {
            TextOptions options;
            options.defaultColor = c.enabled ? c.textColor : kLabelDisabled;
            drawText(list, c.font, state.defaultCaption, abs.x + 4, abs.y + 4, options, width - 8);
        }
    }

    // The open list, drawn after the tree: a bevel (back alpha 0.85) of up to kDropRows rows, the selected
    // one with TKMListBox's grey fill and white outline.
    void UiTree::drawDropList(render::UiDrawList& list) const {
        if (m_openDrop == kNoControl || !shown(m_openDrop)) {
            return;
        }
        setDrawOrigin(m_openDrop);
        if (m_controls[m_openDrop].kind == ControlKind::DropColumns) {
            const DropColumnsState& columns = m_dropCols.at(m_openDrop);
            drawColumnList(list, columns.list, columns.listFont, dropColumnsListBox(m_openDrop), true, 0.85F,
                           true);
            return;
        }
        const Control& c = m_controls[m_openDrop];
        const DropState& state = m_drops.at(m_openDrop);
        const Box box = dropListBox(m_openDrop);
        drawBevel(list, box, 1.0F, 0.85F);
        const UiColor white = colorOf(kWhite);
        const int rows = box.height / kDropRowHeight;
        // Remake paints the rows over the width less the bar, which shows only for more than kDropRows rows.
        const bool bar = dropHasBar(state);
        const int itemWidth = box.width - (bar ? kScrollBarWidth : 0);
        for (int i = 0; i < rows; ++i) {
            const int row = state.topRow + i;
            const int y = box.y + i * kDropRowHeight;
            // Remake's list box marks only its selected item, and the selection follows the pointer only
            // while the button is held; a pointer that merely passes over the rows highlights nothing.
            const bool followsPointer = state.rowPressed && state.pointerRow >= 0 &&
                                        state.pointerRow < static_cast<int>(state.items.size()) &&
                                        state.items[static_cast<std::size_t>(state.pointerRow)].selectable;
            if (row == (followsPointer ? state.pointerRow : state.selected)) {
                list.fillRect({box.x, y, itemWidth, kDropRowHeight, colorOf(0x88888888U)});
                list.fillRect({box.x, y, itemWidth, 2, white});
                list.fillRect({box.x, y + kDropRowHeight - 2, itemWidth, 2, white});
                list.fillRect({box.x, y + 2, 2, kDropRowHeight - 4, white});
                list.fillRect({box.x + itemWidth - 2, y + 2, 2, kDropRowHeight - 4, white});
            }
            const DropItem& item = state.items[static_cast<std::size_t>(row)];
            if (item.swatch) {
                drawSwatch(list, *item.swatch, {box.x + 4, y + 1, itemWidth - 8, kDropRowHeight});
            }
            TextOptions options;
            options.defaultColor = c.textColor;
            drawText(list, c.font, item.text, box.x + 4, y + 4, options, itemWidth - 8);
        }
        if (bar) {
            drawListScrollBar(list, dropScrollModel(state), box);
        }
    }

    // The open pop-up menu: a bevel (back alpha 0.8) of 20 px rows in Grey, the selected one with the
    // unfocused column box's grey fill and outline (a pop-up list takes no focus).
    void UiTree::drawPopUp(render::UiDrawList& list) const {
        if (m_openPopUp == kNoControl || !shown(m_openPopUp)) {
            return;
        }
        setDrawOrigin(m_openPopUp);
        const PopUpState& state = m_popups.at(m_openPopUp);
        const Box box = absoluteBox(m_openPopUp);
        drawBevel(list, box, 1.0F, 0.8F);
        const UiFont& source = m_assets.fonts[static_cast<std::size_t>(FontId::Grey)];
        const UiColor edge = colorOf(0xFFA0A0A0U);
        for (std::size_t i = 0; i < state.items.size(); ++i) {
            const int y = box.y + static_cast<int>(i) * kPopUpRowHeight;
            if (static_cast<int>(i) == state.selected) {
                list.fillRect({box.x, y, box.width, kPopUpRowHeight, colorOf(0x66666666U)});
                list.fillRect({box.x, y, box.width, 1, edge});
                list.fillRect({box.x, y + kPopUpRowHeight - 1, box.width, 1, edge});
                list.fillRect({box.x, y + 1, 1, kPopUpRowHeight - 2, edge});
                list.fillRect({box.x + box.width - 1, y + 1, 1, kPopUpRowHeight - 2, edge});
            }
            const int textHeight = source.font != nullptr
                                       ? measureText(*source.font, source.atlasSet, state.items[i]).height
                                       : 0;
            drawText(list, FontId::Grey, state.items[i], box.x + 4,
                     y + 2 + (kPopUpRowHeight - textHeight) / 2, {}, box.width - 8);
        }
    }

    // TKMColumnBox: per column a header bevel with the caption (or glyph) and, on the sorted one, the sort
    // arrow; below it a bevel, the grid lines, the selected row's grey fill with a 2 px white outline and
    // the cell texts. All clipped to the list, so rows past the bottom are cut.
    void UiTree::drawColumnList(render::UiDrawList& list, const ColumnListState& state, FontId font, Box abs,
                                bool focused, float backAlpha, bool headerHover) const {
        const int headerH = state.showHeader ? state.headerHeight : 0;
        // The scroll bar, when shown, takes the right strip from the columns and the rows.
        const bool bar = state.hasScrollBar(abs.height);
        const int listW = abs.width - (bar ? kScrollBarWidth : 0);
        list.pushScissor(abs.x, abs.y, abs.width, abs.height);

        if (state.showHeader) {
            for (std::size_t i = 0; i < state.columns.size(); ++i) {
                const ListColumn& column = state.columns[i];
                const int left = abs.x + column.offset;
                const int width = state.columnWidth(i, listW);
                // The header takes the list's back alpha, as Remake's SetBackAlpha does.
                drawBevel(list, {left, abs.y, width, headerH}, 1.0F, backAlpha);
                if (headerHover && m_pointerY >= abs.y && m_pointerY < abs.y + headerH &&
                    m_pointerX >= left && m_pointerX < left + width) {
                    list.fillRect({left, abs.y, width, headerH, colorOf(0x20FFFFFFU)});
                }
                if (const SpriteSize glyph = m_assets.spriteSize(column.glyph); glyph.width > 0) {
                    render::UiSprite sprite;
                    sprite.sprite = column.glyph;
                    sprite.x = left + 4 + (width - 8 - glyph.width) / 2;
                    sprite.y = abs.y + (headerH - glyph.height) / 2;
                    sprite.drawWidth = glyph.width;
                    sprite.drawHeight = glyph.height;
                    list.sprite(sprite);
                } else {
                    TextOptions options;
                    options.align = state.headerAlign;
                    options.boxWidth = width - 8;
                    drawText(list, FontId::Outline, column.header, left + 4,
                             centredTextY(FontId::Outline, column.header, abs.y, headerH) + 2, options,
                             width - 8);
                }
                // Remake draws 60 for a descending (down) sort and 59 for an ascending one.
                const render::UiSpriteId arrow = gui(state.sortDescending ? 60 : 59);
                if (static_cast<int>(i) == state.sortColumn && m_assets.spriteSize(arrow).width > 0) {
                    const SpriteSize size = m_assets.spriteSize(arrow);
                    render::UiSprite sprite;
                    sprite.sprite = arrow;
                    sprite.x = left + width - 14;
                    sprite.y = abs.y + 6;
                    sprite.drawWidth = size.width;
                    sprite.drawHeight = size.height;
                    list.sprite(sprite);
                }
            }
        }

        const int bodyTop = abs.y + headerH;
        drawBevel(list, {abs.x, bodyTop, listW, abs.height - headerH}, 1.0F, backAlpha);
        const int shown =
            std::min(static_cast<int>(state.rows().size()) - state.topRow, state.visibleRows(abs.height) + 1);
        const UiColor gridColor = colorOf(0xFFBBBBBBU);
        for (int i = 0; state.showLines && i <= shown; ++i) {
            list.fillRect({abs.x + 1, bodyTop + i * state.rowHeight - 1, listW - 2, 1, gridColor});
        }
        const int selected = state.selectedRow();
        // The cell under the pointer, found as a press finds it: not on the header or the scroll bar.
        int hoverRow = -1;
        int hoverColumn = -1;
        if (const int localX = m_pointerX - abs.x, localY = m_pointerY - abs.y - headerH;
            localX >= 0 && localX < listW && localY >= 0 && m_pointerY < abs.y + abs.height) {
            hoverRow = localY / state.rowHeight;
            hoverColumn = state.columnAt(localX);
        }
        for (int i = 0; i < shown; ++i) {
            const int row = state.topRow + i;
            const int rowY = bodyTop + i * state.rowHeight;
            if (row == selected) {
                // The keyboard target stands for focus; any other list shows Remake's inactive selection.
                const UiColor edge = colorOf(focused ? kWhite : 0xFFA0A0A0U);
                list.fillRect(
                    {abs.x, rowY, listW, state.rowHeight, colorOf(focused ? 0x88888888U : 0x66666666U)});
                const int t = state.showLines ? 2 : 1;
                list.fillRect({abs.x, rowY, listW, t, edge});
                list.fillRect({abs.x, rowY + state.rowHeight - t, listW, t, edge});
                list.fillRect({abs.x, rowY + t, t, state.rowHeight - 2 * t, edge});
                list.fillRect({abs.x + listW - t, rowY + t, t, state.rowHeight - 2 * t, edge});
            }
            const bool underPointer = i == hoverRow;
            drawListCells(list, state, font, state.rows()[static_cast<std::size_t>(row)], abs.x, rowY, listW,
                          nullptr, underPointer ? hoverColumn : -1);
        }
        if (bar) {
            drawListScrollBar(list, state, abs);
        }
        list.popScissor();
    }

    int UiTree::centredTextY(FontId font, std::string_view text, int top, int height) const {
        const UiFont& source = m_assets.fonts[static_cast<std::size_t>(font)];
        const int textHeight =
            source.font != nullptr ? measureText(*source.font, source.atlasSet, text).height : 0;
        return top + (height - textHeight) / 2;
    }

    // The cells of one row, the icons and the texts, over `width` from `x`. `only` is DropColumns' "shown
    // when closed" flags; a column past its end is shown.
    void UiTree::drawListCells(render::UiDrawList& list, const ColumnListState& state, FontId font,
                               const ListRow& listRow, int x, int rowY, int width,
                               const std::vector<bool>* only, int hoverColumn, bool enabled) const {
        const std::vector<std::string>& cells = listRow.cells;
        // Width of the hidden columns before this one: the shown ones close up, as in Remake.
        int hidden = 0;
        for (std::size_t j = 0; j < state.columns.size(); ++j) {
            if (only != nullptr && j < only->size() && !(*only)[j]) {
                hidden += state.columnWidth(j, width);
                continue;
            }
            // The last column keeps a further 4 px at its right edge, as Remake's paint width does.
            int cellW = state.columnWidth(j, width) - 4 - (j + 1 == state.columns.size() ? 4 : 0);
            if (only != nullptr) {
                cellW = std::min(cellW, width - state.columns[j].offset);
                if (cellW <= 0) {
                    continue; // a cell that overflows the paint width is not painted
                }
            }
            const int cellX = x + state.columns[j].offset - hidden;
            const bool cellOn = listRow.cellEnabled(j);
            // A missing atlas sprite has size 0 and draws nothing. Remake centres the picture in a box
            // of the column's available width and the row's height, one pixel below the row's top.
            if (j < listRow.icons.size()) {
                if (const SpriteSize icon = m_assets.spriteSize(listRow.icons[j]); icon.width > 0) {
                    render::UiSprite sprite;
                    sprite.sprite = listRow.icons[j];
                    sprite.x = cellX + 4 + (cellW - icon.width) / 2;
                    sprite.y = rowY + 1 + (state.rowHeight - icon.height) / 2;
                    sprite.drawWidth = icon.width;
                    sprite.drawHeight = icon.height;
                    sprite.enabled = cellOn;
                    if (cellOn && enabled && static_cast<int>(j) == hoverColumn) {
                        sprite.lightness = state.columns[j].hoverLift;
                    }
                    if (j < listRow.iconTints.size()) {
                        sprite.teamColor = listRow.iconTints[j];
                    }
                    list.sprite(sprite);
                }
            }
            if (j >= cells.size()) {
                continue;
            }
            TextOptions options;
            options.align = state.columns[j].align;
            options.defaultColor = cellOn ? listRow.cellColor(j) : kLabelDisabled;
            if (cellOn && !enabled) {
                // Remake's ReduceBrightness(color, 136): each channel scaled to 136/255, alpha kept.
                std::uint32_t dimmed = options.defaultColor & 0xFF000000U;
                for (int shift = 0; shift <= 16; shift += 8) {
                    const std::uint32_t channel = (options.defaultColor >> shift) & 0xFFU;
                    dimmed |= ((channel * 136U + 127U) / 255U) << shift;
                }
                options.defaultColor = dimmed;
            }
            if (cellOn && enabled && static_cast<int>(j) == hoverColumn && state.columns[j].hoverColor != 0) {
                options.defaultColor = state.columns[j].hoverColor;
            }
            options.boxWidth = cellW;
            const bool sub = static_cast<int>(j) == state.subTextColumn && !listRow.subText.empty();
            // With a sub-text the two lines share the row: the title on the upper half, the hint below.
            const int textY = sub ? rowY + 4 : centredTextY(font, cells[j], rowY, state.rowHeight);
            drawText(list, font, cells[j], cellX + 4, textY + 2, options, cellW);
            if (sub) {
                options.defaultColor = 0xFFB0B0B0U;
                drawText(list, FontId::Grey, listRow.subText, cellX + 4, rowY + state.rowHeight / 2 + 2,
                         options, cellW);
            }
        }
    }
    // TKMScrollBar: a bevel track between two 20 px arrow buttons (GUI 591 up, 590 down) and a thumb drawn as
    // a 3D button that never shows a hover or pressed state (Remake paints it with an empty button state),
    // all in the main menu's stone.
    void UiTree::drawListScrollBar(render::UiDrawList& list, const ColumnListState& state, Box abs) const {
        const int x = abs.x + abs.width - kScrollBarWidth;
        Control part;
        part.background = m_assets.atlas.guiMain(kMenuBackground);
        part.sprite = gui(591);
        drawButton(list, part, {x, abs.y, kScrollBarWidth, kScrollBarWidth}, false, false);
        part.sprite = gui(590);
        drawButton(list, part, {x, abs.y + abs.height - kScrollBarWidth, kScrollBarWidth, kScrollBarWidth},
                   false, false);
        drawBevel(list, {x, abs.y + kScrollBarWidth, kScrollBarWidth, abs.height - 2 * kScrollBarWidth},
                  0.75F, 0.5F);
        part.sprite = render::kNoUiSprite;
        drawButton(list, part,
                   {x, abs.y + kScrollBarWidth + state.thumbTop(abs.height), kScrollBarWidth,
                    state.thumbSize(abs.height)},
                   false, false);
    }

    void UiTree::drawMemo(render::UiDrawList& list, ControlId id, Box abs) const {
        const ColumnListState& state = m_lists.at(id);
        const bool bar = state.hasScrollBar(abs.height);
        drawBevel(list, {abs.x, abs.y, abs.width - (bar ? kScrollBarWidth : 0), abs.height}, 1.0F, 0.5F);
        const Control& c = m_controls[id];
        const UiFont& source = m_assets.fonts[static_cast<std::size_t>(c.font)];
        const bool focused = focusedMemo() == id;
        if (const auto layout = memoLayout(c, abs, focused); layout && c.textColor != 0) {
            const int last = std::min(static_cast<int>(layout->lines.size()),
                                      state.topRow + state.visibleRows(abs.height));
            for (int row = state.topRow; row < last; ++row) {
                const TextLine& line = layout->lines[static_cast<std::size_t>(row)];
                const int top = abs.y + 3 + (row - state.topRow) * state.rowHeight - line.y;
                if (focused && !layout->carets.empty()) {
                    const MemoSelection& selection = m_memoSelections.at(id);
                    const auto [begin, end] = std::minmax(selection.anchor, selection.caret);
                    const auto next = static_cast<std::size_t>(row + 1);
                    const std::size_t first = line.firstCaret;
                    const std::size_t after =
                        next < layout->lines.size() ? layout->lines[next].firstCaret : layout->carets.size();
                    if (begin < end && begin < after && end > first) {
                        const int left = layout->carets[std::max(begin, first)].x;
                        const int right = end < after ? layout->carets[end].x : line.width + 3;
                        const int limit = abs.width - (bar ? kScrollBarWidth : 0) - 4;
                        if (std::min(limit, right) > left) {
                            list.fillRect({abs.x + 4 + left, top + line.y, std::min(limit, right) - left,
                                           state.rowHeight - 3, colorOf(kTextSelection)});
                        }
                    } else if (begin == end && first <= end && end < after) {
                        const int x = layout->carets[end].x;
                        list.fillRect(
                            {abs.x + 4 + x, top + line.y, 1, state.rowHeight - 3, colorOf(c.textColor)});
                    }
                }
                for (std::size_t i = line.firstGlyph; i < line.firstGlyph + line.glyphCount; ++i) {
                    const PlacedGlyph& placed = layout->glyphs[i];
                    const data::FntxGlyph& g = *placed.glyph;
                    list.glyph({source.firstPage + g.atlasIndex, g.atlasX, g.atlasY, g.atlasWidth,
                                g.atlasHeight, abs.x + 4 + placed.x, top + placed.y, colorOf(placed.color),
                                source.mode});
                }
            }
        }
        if (bar) {
            drawListScrollBar(list, state, abs);
        }
    }

    void trimChartToFirstVariation(ChartState& chart) {
        std::size_t maxLength = 0;
        for (const ChartLine& line : chart.lines) {
            maxLength = std::max(maxLength, line.values.size());
        }
        // The stored value is K - 1 of the earliest variation, but a later line replaces it only when its K
        // is below the stored value, so a line whose K equals it does not (kept from the original).
        long long stored = -1;
        for (const ChartLine& line : chart.lines) {
            const auto& values = line.values;
            for (std::size_t k = 1; k < values.size(); ++k) {
                if (values[k] != values.front()) {
                    if (stored == -1 || static_cast<long long>(k) < stored) {
                        stored = static_cast<long long>(k) - 1;
                    }
                    break;
                }
            }
        }
        chart.minSeconds = 0;
        if (stored <= 0) {
            return;
        }
        // Five percent of the rest before the variation, rounded half up, at least one sample.
        const long long margin =
            std::max<long long>(1, (static_cast<long long>(maxLength) - stored + 10) / 20);
        const auto start = static_cast<std::size_t>(std::max<long long>(0, stored - margin));
        for (ChartLine& line : chart.lines) {
            line.values.erase(line.values.begin(), line.values.begin() + static_cast<std::ptrdiff_t>(std::min(
                                                                             start, line.values.size())));
        }
        const std::uint64_t length = maxLength;
        chart.minSeconds =
            static_cast<std::uint32_t>((2ULL * start * chart.maxSeconds + length) / (2ULL * length));
    }

    int chartLegendRowAt(const ChartState& chart, Box abs, int x, int y) {
        const int top = abs.y + 8;
        if (x < abs.x + abs.width - kChartLegendWidth + 5 || y < top) {
            return -1;
        }
        const int row = (y - top) / kChartLegendRow;
        return row < static_cast<int>(chart.lines.size()) ? row : -1;
    }

    // TKMChart: a white outlined plot with dashed grid lines at round quantity and time steps (labels on the
    // left and below, ticks under the plot) and a legend column to the right of it. Only the lines not hidden
    // in the legend are drawn and count towards the scale; the line under the pointer in the legend is pink
    // and drawn again 3 px wide on top.
    void UiTree::drawChart(render::UiDrawList& list, const ChartState& state, Box abs) const {
        drawBevel(list, abs, 0.75F, 0.4F);
        const auto text = [&](FontId font, const std::string& line, int x, int y, TextAlign align, int width,
                              std::uint32_t color = kWhite) {
            TextOptions options;
            options.align = align;
            options.boxWidth = width;
            options.defaultColor = color;
            drawText(list, font, line, x, y, options, width);
        };
        if (state.lines.empty()) {
            text(FontId::Grey, state.noData, abs.x, abs.y + abs.height / 2 - 6, TextAlign::Center, abs.width);
            return;
        }
        const int left = abs.x + kChartPlotLeft;
        const int top = abs.y;
        const int width = abs.width - kChartLegendWidth - kChartPlotLeft;
        const int height = abs.height - kChartPlotBottom;
        text(FontId::Outline, state.yTitle, left + 5, top + 5, TextAlign::Left, width);
        std::uint64_t peak = 0;
        std::size_t samples = 0;
        for (std::size_t i = 0; i < state.lines.size(); ++i) {
            const ChartLine& line = state.lines[i];
            if (!state.isHidden(i) && !line.values.empty()) {
                peak = std::max<std::uint64_t>(peak, *std::ranges::max_element(line.values));
            }
            samples = std::max(samples, line.values.size());
        }
        // The scale tops out 10 % above the peak, at least one unit above it.
        const std::uint64_t scaleTop = std::max((peak * 11 + 5) / 10, peak + 1);
        // Round steps 1, 5, 10, 50, 100, ... up to the first that gives fewer than 10 of them.
        std::uint64_t valueStep = 1;
        for (bool five = true; scaleTop / valueStep >= 10; five = !five) {
            valueStep *= five ? 5 : 2;
        }
        // Time steps 30 s, 1, 5, 10, 15, 30 min, 1 h, then doubling, up to the first that gives fewer than 7.
        const std::uint32_t span = std::max<std::uint32_t>(state.maxSeconds - state.minSeconds, 1);
        constexpr std::uint32_t kTimeSteps[] = {30, 60, 300, 600, 900, 1800, 3600};
        std::uint32_t timeStep = kTimeSteps[std::size(kTimeSteps) - 1];
        bool found = false;
        for (const std::uint32_t candidate : kTimeSteps) {
            if (span / candidate < 7) {
                timeStep = candidate;
                found = true;
                break;
            }
        }
        while (!found && span / timeStep >= 7) {
            timeStep *= 2;
        }
        const UiColor white = colorOf(kWhite);
        const UiColor gridH{0.376F, 0.376F, 0.376F, 1.0F};
        const UiColor gridV{0.376F, 0.376F, 0.376F, 0.376F};
        // glLineStipple(2, 0xCCCC): 4 pixels on, 4 off.
        const auto dashes = [&](int x0, int y0, int length, bool horizontal, const UiColor& color) {
            for (int at = 0; at < length; at += 8) {
                const int dash = std::min(4, length - at);
                list.fillRect(horizontal ? render::UiRect{x0 + at, y0, dash, 1, color}
                                         : render::UiRect{x0, y0 + at, 1, dash, color});
            }
        };
        for (std::uint64_t value = 0; value <= scaleTop; value += valueStep) {
            const int y = top + height - static_cast<int>(height * value / scaleTop);
            dashes(left, y, width, true, gridH);
            text(FontId::Grey, std::to_string(value), abs.x, y - 6, TextAlign::Right, kChartPlotLeft - 5);
        }
        // A tick, its time label and the dashed line up the plot; the peacetime end is drawn in gold.
        const auto timeMark = [&](std::uint32_t seconds, bool peace) {
            const int x = left + static_cast<int>(static_cast<std::uint64_t>(width) *
                                                  (seconds - state.minSeconds) / span);
            const UiColor lineColor = peace ? colorOf(0xFF0080B0U) : gridV;
            const std::uint32_t labelColor = peace ? 0xFF00B0FFU : kWhite;
            dashes(x, top, height, false, lineColor);
            list.fillRect({x, top + height - 2, 2, 5, peace ? lineColor : white});
            char time[16];
            std::snprintf(time, sizeof time, "%u:%02u:%02u", seconds / 3600, seconds / 60 % 60, seconds % 60);
            text(FontId::Game, time, x - 30, top + height + 4, TextAlign::Center, 60, labelColor);
            if (peace) {
                text(FontId::Game, state.peaceText, x - 3 - 60, top + height + 4, TextAlign::Right, 60,
                     labelColor);
            }
        };
        if (state.maxSeconds > state.minSeconds) {
            if (state.peaceSeconds != 0 && state.peaceSeconds >= state.minSeconds &&
                state.peaceSeconds <= state.maxSeconds) {
                for (std::uint32_t back = 0; back <= (state.peaceSeconds - state.minSeconds) / timeStep;
                     ++back) {
                    timeMark(state.peaceSeconds - back * timeStep, back == 0);
                }
                for (std::uint32_t ahead = 1; ahead <= (state.maxSeconds - state.peaceSeconds) / timeStep;
                     ++ahead) {
                    timeMark(state.peaceSeconds + ahead * timeStep, false);
                }
            } else {
                for (std::uint32_t seconds = (state.minSeconds + timeStep - 1) / timeStep * timeStep;
                     seconds <= state.maxSeconds; seconds += timeStep) {
                    timeMark(seconds, false);
                }
            }
        }
        const int legendX = left + width + 5;
        const int legendHeight = static_cast<int>(state.lines.size()) * kChartLegendRow + 6;
        const UiColor legendBack{0.188F, 0.188F, 0.188F, 0.125F};
        const UiColor legendEdge{0.5F, 0.5F, 0.5F, 1.0F};
        list.fillRect({legendX, top, kChartLegendWidth, legendHeight, legendBack});
        list.fillRect({legendX, top, kChartLegendWidth, 1, legendEdge});
        list.fillRect({legendX, top + legendHeight - 1, kChartLegendWidth, 1, legendEdge});
        list.fillRect({legendX, top, 1, legendHeight, legendEdge});
        list.fillRect({legendX + kChartLegendWidth - 1, top, 1, legendHeight, legendEdge});

        const UiFont& marks = m_assets.fonts[static_cast<std::size_t>(FontId::Grey)];
        const int checkSize =
            (marks.font != nullptr ? measureText(*marks.font, marks.atlasSet, "v").height : 0) + 1;
        constexpr std::uint32_t kPink = 0xFFFF00FFU;
        constexpr std::uint32_t kDarkPink = 0xFFAA00AAU;
        const auto lineColor = [&](const ChartLine& line) {
            UiColor color = colorOf(line.color);
            // A line is never darker than brightness 0.3 (HSB value), so it stays readable on the plot.
            const float brightest = std::max({color.r, color.g, color.b});
            if (brightest < 0.3F) {
                const float lift = brightest > 0.0F ? 0.3F / brightest : 0.0F;
                color.r = brightest > 0.0F ? color.r * lift : 0.3F;
                color.g = brightest > 0.0F ? color.g * lift : 0.3F;
                color.b = brightest > 0.0F ? color.b * lift : 0.3F;
            }
            // One too close to the highlight colour would vanish when highlighted.
            const UiColor pink = colorOf(kPink);
            const float distance =
                std::sqrt((color.r - pink.r) * (color.r - pink.r) + (color.g - pink.g) * (color.g - pink.g) +
                          (color.b - pink.b) * (color.b - pink.b));
            return distance < 0.1F ? colorOf(kDarkPink) : color;
        };
        const auto plot = [&](const ChartLine& line, const UiColor& color, int thickness) {
            const auto at = [&](std::size_t index) {
                const std::size_t steps = std::max<std::size_t>(samples, 2) - 1;
                return render::UiPoint{
                    left + static_cast<int>(width * index / steps),
                    top + height -
                        static_cast<int>(height * static_cast<std::uint64_t>(line.values[index]) / scaleTop)};
            };
            // A GL wide line is `thickness` px thick across its minor axis: a steep segment is that many px
            // wide, not tall (and so about 1 px thick), and the segments join without gaps.
            for (std::size_t i = 1; i < line.values.size(); ++i) {
                const render::UiPoint from = at(i - 1);
                const render::UiPoint to = at(i);
                const bool flat = std::abs(to.x - from.x) >= std::abs(to.y - from.y);
                const int dx = flat ? 0 : thickness;
                const int dy = flat ? thickness : 0;
                list.quad({{from, to, {to.x + dx, to.y + dy}, {from.x + dx, from.y + dy}}, color});
            }
        };
        const int boxX = left + width + 10;
        int legendY = top + 8;
        for (std::size_t i = 0; i < state.lines.size(); ++i) {
            const ChartLine& line = state.lines[i];
            const bool highlighted = state.hoverLine == static_cast<int>(i);
            const UiColor base = lineColor(line);
            const UiColor color = highlighted ? colorOf(kPink) : base;
            const auto channel = [](float v) { return static_cast<std::uint32_t>(v * 255.0F + 0.5F); };
            const std::uint32_t textColor =
                highlighted ? kPink
                            : channel(base.r) | channel(base.g) << 8 | channel(base.b) << 16 | 0xFF000000U;
            if (!state.isHidden(i)) {
                plot(line, color, 2);
            }
            drawBevel(list, {boxX, legendY, checkSize - 4, checkSize - 4}, 1.0F, 0.3F);
            const UiColor outline{0.627F, 0.627F, 0.627F, 0.5F};
            list.fillRect({boxX, legendY, checkSize - 4, 1, outline});
            list.fillRect({boxX, legendY + checkSize - 5, checkSize - 4, 1, outline});
            list.fillRect({boxX, legendY, 1, checkSize - 4, outline});
            list.fillRect({boxX + checkSize - 5, legendY, 1, checkSize - 4, outline});
            if (!state.isHidden(i)) {
                text(FontId::Grey, "v", boxX + (checkSize - 4) / 2 - 20, legendY - 1, TextAlign::Center, 40,
                     textColor);
            }
            text(FontId::Game, line.name, boxX + checkSize, legendY, TextAlign::Left,
                 kChartLegendWidth - 10 - checkSize, textColor);
            legendY += kChartLegendRow;
        }
        // The highlighted line goes on top of the others, thicker, to show where it passes under them.
        if (state.hoverLine >= 0 && state.hoverLine < static_cast<int>(state.lines.size()) &&
            !state.isHidden(static_cast<std::size_t>(state.hoverLine))) {
            plot(state.lines[static_cast<std::size_t>(state.hoverLine)], colorOf(kPink), 3);
        }
        list.fillRect({left, top, width, 1, white});
        list.fillRect({left, top + height, width + 1, 1, white});
        list.fillRect({left, top, 1, height, white});
        list.fillRect({left + width, top, 1, height, white});
    }
    void UiTree::setDrawOrigin(ControlId id) const {
        while (m_controls[id].parent != kNoControl) {
            id = m_controls[id].parent;
        }
        const Control& root = m_controls[id];
        m_drawOriginX = root.screenStone ? 0 : root.box.x;
        m_drawOriginY = root.screenStone ? 0 : root.box.y;
    }

    void UiTree::drawControl(render::UiDrawList& list, ControlId id) const {
        const Control& c = m_controls[id];
        const Box abs = absoluteBox(id);
        setDrawOrigin(id);
        const bool over = m_hovered == id && c.enabled;
        switch (c.kind) {
        case ControlKind::Panel:
            break;
        case ControlKind::Image:
            drawImage(list, c, abs, over && c.interactive && !c.noHoverLift);
            break;
        case ControlKind::Button:
            if (c.flat) {
                // TKMButtonFlat reads only its Down field, never the mouse-pressed state.
                drawFlatButton(list, c, abs, over, c.down);
            } else {
                drawButton(list, c, abs, over, c.down || (over && m_pressed == id));
            }
            break;
        case ControlKind::Bevel:
            drawBevel(list, abs, c.edgeAlpha, c.backAlpha);
            break;
        case ControlKind::Label: {
            TextOptions options;
            options.align = c.align;
            options.boxWidth = abs.width;
            options.wrap = c.wrap;
            options.defaultColor = c.enabled ? c.textColor : kLabelDisabled;
            options.maxLines = c.maxLines;
            int y = abs.y;
            const UiFont& source = m_assets.fonts[static_cast<std::size_t>(c.font)];
            if (c.middle && source.font != nullptr) {
                y += (abs.height - layoutText(*source.font, source.atlasSet, c.text, options).height) / 2;
            }
            drawText(list, c.font, c.text, abs.x, y, options,
                     abs.width); // clipped to the control's width
            if (c.strike && source.font != nullptr && options.defaultColor != 0) {
                const TextLayout layout = layoutText(*source.font, source.atlasSet, c.text, options);
                if (!layout.lines.empty()) {
                    // TKMLabel's strike: a 3 px bar with a black rim through the middle of the first line.
                    const int left = abs.x + layout.lines.front().x;
                    const int top = y + layout.lines.front().y + source.font->lineHeight() / 2 - 2;
                    list.fillRect({left, top, layout.lines.front().width, 3, colorOf(0xFF000000U)});
                    list.fillRect({left + 1, top + 1, layout.lines.front().width - 2, 1,
                                   colorOf(options.defaultColor)});
                }
            }
            break;
        }
        case ControlKind::PercentBar:
            drawPercentBar(list, abs, c.percent);
            drawBarCaption(list, c, abs);
            break;
        case ControlKind::ImageStack:
            drawImageStack(list, c, abs);
            break;
        case ControlKind::TrackBar:
            drawTrackBar(list, c, abs);
            break;
        case ControlKind::ColumnList:
            drawColumnList(list, m_lists.at(id), c.font, abs, id == m_keyList, 0.5F);
            break;
        case ControlKind::Radio:
            drawRadio(list, c, m_radios.at(id), abs);
            break;
        case ControlKind::Checkbox:
            drawCheckbox(list, c, abs);
            break;
        case ControlKind::Dropdown:
            drawDropdown(list, c, m_drops.at(id), abs);
            break;
        case ControlKind::Chart:
            drawChart(list, m_charts.at(id), abs);
            break;
        case ControlKind::Memo:
            drawMemo(list, id, abs);
            break;
        case ControlKind::Minimap:
            list.image({abs.x, abs.y, abs.width, abs.height});
            for (const Box& edge : m_minimapEdges.at(id)) {
                list.fillRect({abs.x + edge.x, abs.y + edge.y, edge.width, edge.height, UiColor{}});
            }
            break;
        case ControlKind::Edit:
            drawEdit(list, c, m_edits.at(id), m_focusEdit == id, abs);
            break;
        case ControlKind::PopUpMenu:
            break; // drawn after the tree, while open
        case ControlKind::DropColumns:
            drawDropColumns(list, c, m_dropCols.at(id), m_openDrop == id, abs);
            break;
        case ControlKind::Frame: {
            const UiColor color = colorOf(c.frameColor);
            const int w = c.frameWidth;
            list.fillRect({abs.x, abs.y, abs.width, w, color});
            list.fillRect({abs.x, abs.y + abs.height - w, abs.width, w, color});
            list.fillRect({abs.x, abs.y + w, w, abs.height - 2 * w, color});
            list.fillRect({abs.x + abs.width - w, abs.y + w, w, abs.height - 2 * w, color});
            break;
        }
        }
    }

    std::string_view UiTree::hintText() const noexcept {
        if (!m_hintsEnabled || m_hovered == kNoControl || !shown(m_hovered)) {
            return {};
        }
        const Control& c = m_controls[m_hovered];
        if (const auto radio = m_radios.find(m_hovered);
            c.kind == ControlKind::Radio && radio != m_radios.end()) {
            const RadioState& state = radio->second;
            const int count = static_cast<int>(state.items.size());
            const Box abs = absoluteBox(m_hovered);
            if (count > 0 && abs.height >= count) {
                const auto row = static_cast<std::size_t>(radioRowAt(m_pointerY - abs.y, count, abs.height));
                if (row < state.hints.size() && !state.hints[row].empty()) {
                    return state.hints[row];
                }
            }
        }
        return c.hint;
    }

    std::optional<Box> clippedCellHint(const ColumnListState& state, Box list, int row, std::size_t column,
                                       int textWidth) {
        const int listWidth = list.width - (state.hasScrollBar(list.height) ? kScrollBarWidth : 0);
        if (textWidth <= 0 || column >= state.columns.size() ||
            textWidth <= state.columnWidth(column, listWidth) - 4) {
            return std::nullopt;
        }
        const int top =
            list.y + (state.showHeader ? state.headerHeight : 0) + (row - state.topRow) * state.rowHeight - 1;
        return Box{list.x + state.columns[column].offset, top, textWidth + 8, state.rowHeight + 1};
    }

    // Remake's hkTextNotFit: the cell's text drawn whole on a dark-brown bevel, once the pointer has rested
    // on the list. The text sits where the clipped text of the cell does.
    void UiTree::drawCellHint(render::UiDrawList& list) const {
        if (m_hovered == kNoControl || m_controls[m_hovered].kind != ControlKind::ColumnList ||
            m_nowMs - m_hoverSinceMs < kCellHintDelayMs || !shown(m_hovered) || !m_hintsEnabled) {
            return;
        }
        const ColumnListState& state = m_lists.at(m_hovered);
        const Control& c = m_controls[m_hovered];
        const Box abs = absoluteBox(m_hovered);
        const UiFont& source = m_assets.fonts[static_cast<std::size_t>(c.font)];
        if (!state.hintWhenShort || source.font == nullptr) {
            return;
        }
        const bool bar = state.hasScrollBar(abs.height);
        const int row = state.rowAt(m_pointerY - abs.y);
        const int column = state.columnAt(m_pointerX - abs.x);
        if (row < 0 || column < 0 || (bar && m_pointerX >= abs.x + abs.width - kScrollBarWidth)) {
            return;
        }
        const ListRow& listRow = state.rows()[static_cast<std::size_t>(row)];
        const auto col = static_cast<std::size_t>(column);
        if (col >= listRow.cells.size()) {
            return;
        }
        const std::string& text = listRow.cells[col];
        const int textWidth = measureText(*source.font, source.atlasSet, text).width;
        const std::optional<Box> box = clippedCellHint(state, abs, row, col, textWidth);
        if (!box) {
            return;
        }
        constexpr std::uint32_t kHintBack = 0xFF254857U;
        drawBevelOn(list, *box, 0.75F, colorOf(kHintBack));
        TextOptions options;
        options.defaultColor = listRow.cellEnabled(col) ? listRow.cellColor(col) : kLabelDisabled;
        const int rowY = box->y + 1;
        drawText(list, c.font, text, box->x + 4, centredTextY(c.font, text, rowY, state.rowHeight) + 2,
                 options);
    }

    void UiTree::draw(render::UiDrawList& list, int windowHeight) const {
        const bool underModal = modalActive();
        for (const ControlId id : m_order) {
            if (shown(id) && !(underModal && inModal(id))) {
                drawControl(list, id);
            }
        }
        if (underModal) {
            for (const ControlId id : m_order) {
                if (inModal(id) && shown(id)) {
                    drawControl(list, id);
                }
            }
        }
        drawDropList(list); // above the whole tree, whatever the creation order
        drawPopUp(list);
        drawCellHint(list);
        // The hint bar: a static strip near the bottom edge, shown the moment the pointer is over a control
        // that has a hint, drawn above everything.
        const std::string_view hint = hintText();
        if (hint.empty()) {
            return;
        }
        const UiFont& source = m_assets.fonts[static_cast<std::size_t>(FontId::Outline)];
        if (source.font == nullptr) {
            return;
        }
        const TextSize size = measureText(*source.font, source.atlasSet, hint);
        const Box bar{kHintX, windowHeight - (size.height + 2) - 2, size.width + 10, size.height + 2};
        drawBevel(list, bar, 0.5F, 0.5F);
        drawText(list, FontId::Outline, hint, bar.x + 5, bar.y + 2, {});
    }

}
