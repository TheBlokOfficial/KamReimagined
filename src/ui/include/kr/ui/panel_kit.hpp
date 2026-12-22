#pragma once

#include <kr/data/localized_texts.hpp>
#include <kr/ui/widgets.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace kr::ui {

    // Building blocks shared by the panel classes: a page is a hidden panel the owner places and shows.

    // The frame every tab page of the side panel (build, ratios, statistics, menu) shares, so the four
    // read alike: the page size, the y of the first row of content and the height of a full-width button.
    inline constexpr int kSidePageWidth = 180;
    inline constexpr int kSidePageHeight = 332;
    inline constexpr int kSidePageTop = 20;
    inline constexpr int kSidePageButtonHeight = 30;
    // The row-of-icon-buttons pattern (build grid, ratios tabs): five fill the page width exactly, from x 0.
    inline constexpr int kSidePageIconSize = 32;
    inline constexpr int kSidePageIconStepX = 37;
    inline constexpr int kSidePageIconStepY = 36; // six rows of the build grid end at the page height
    // Text rows and the spacing between things. A label is kSidePageLabelHeight tall; its own content (the
    // value under it) follows after kSidePageLabelPad, and every other neighbour (a button, the next block,
    // the row after the title) keeps kSidePageGap, so no label sits glued to what is above or below it.
    inline constexpr int kSidePageLabelHeight = 16;
    inline constexpr int kSidePageLabelPad = 2;
    inline constexpr int kSidePageGap = 6;
    // The title line of a page, centred over the full width, directly under the content top.
    inline constexpr int kSidePageTitleHeight = kSidePageLabelHeight;
    // A full-width button's row step, and the y just under a label with its own content.
    inline constexpr int kSidePageButtonStep = kSidePageButtonHeight + kSidePageGap;
    inline constexpr int kSidePageLabelStep = kSidePageLabelHeight + kSidePageLabelPad;

    // A page with a `parent` is placed relative to it and hidden while it is; without one it is a root.
    [[nodiscard]] inline ControlId addPage(UiTree& tree, Box box, ControlId parent = kNoControl) {
        const ControlId page = tree.addPanel(box, parent);
        tree.control(page).visible = false;
        return page;
    }

    // A page of the game's side panel: its buttons take the stone by window position, as Remake's do. That
    // is read from the root, so a page under a `parent` needs a root made by this function too.
    [[nodiscard]] inline ControlId addSidePage(UiTree& tree, Box box, ControlId parent = kNoControl) {
        const ControlId page = addPage(tree, box, parent);
        tree.control(page).screenStone = true;
        return page;
    }

    inline void placePage(UiTree& tree, ControlId page, int x, int y) {
        Box& box = tree.control(page).box;
        box.x = x;
        box.y = y;
    }

    // Lays a tiled image over a `width` x `height` area. Remake centres one tile on the area's centre and
    // repeats from there (TKMImage tiling), so the pattern starts at that phase rather than at the corner:
    // begin one tile left/above the first visible tile start and widen the box to compensate.
    inline void placeCentredTiling(UiTree& tree, ControlId image, int width, int height) {
        const SpriteSize tile = tree.assets().spriteSize(tree.control(image).sprite);
        const int startX = tile.width > 0 ? (width / 2 - tile.width / 2) % tile.width - tile.width : 0;
        const int startY = tile.height > 0 ? (height / 2 - tile.height / 2) % tile.height - tile.height : 0;
        tree.control(image).box = {startX, startY, width - startX, height - startY};
    }

    // Returns shown, so apply() can write `if (!showPage(...)) return;`.
    [[nodiscard]] inline bool showPage(UiTree& tree, ControlId page, bool shown) {
        tree.control(page).visible = shown;
        return shown;
    }

    struct GridSpec {
        int left;
        int top;
        int stepX;
        int stepY;
        int width;
        int height;
        int columns;
    };

    [[nodiscard]] constexpr Box gridBox(const GridSpec& grid, std::size_t i) noexcept {
        const int column = static_cast<int>(i) % grid.columns;
        const int row = static_cast<int>(i) / grid.columns;
        return {grid.left + column * grid.stepX, grid.top + row * grid.stepY, grid.width, grid.height};
    }

    // No anchors: the sprite is drawn at its own size, centred in the box, never stretched.
    inline ControlId addIcon(UiTree& tree, Box box, ControlId parent) {
        const ControlId icon = tree.addImage(box, render::kNoUiSprite, parent);
        tree.control(icon).anchors = {false, false, false, false};
        return icon;
    }

    inline constexpr std::uint32_t kPlayerFlagHintText = 1113; // TX_PLAYER_FLAG_HINT, "Owner: %s"

    // A text that names its key itself (split's "Separate troop (%s) ... (Ctrl + %s)") gets the key in
    // place of every %s; any other gets the ` ('<key>')` suffix.
    [[nodiscard]] inline std::string hintWithKey(std::string text, char key) {
        constexpr std::string_view kSlot = "%s";
        bool named = false;
        for (std::size_t at = text.find(kSlot); at != std::string::npos; at = text.find(kSlot, at + 1)) {
            text.replace(at, kSlot.size(), 1, key);
            named = true;
        }
        if (!named) {
            text += std::string(" ('") + key + "')";
        }
        return text;
    }

    [[nodiscard]] inline std::string ownerHint(const data::LocalizedTexts& texts,
                                               const std::string& ownerName) {
        std::string text = texts.text(kPlayerFlagHintText);
        if (const std::size_t at = text.find("%s"); at != std::string::npos) {
            text.replace(at, 2, ownerName);
        }
        return text;
    }

}
