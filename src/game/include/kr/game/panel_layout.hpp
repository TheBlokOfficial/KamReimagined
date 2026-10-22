#pragma once

#include <kr/game/camera.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

namespace kr::game {

    // The side panel's numbers (ADR-0010 points 4 and 11; gui-gameplay-layout.md 1.1, gui-widgets.md 3.2),
    // kept in a public header so tests can pin them.

    // GUI.rxx sprites of the panel's background.
    inline constexpr std::int32_t kSidebarTopSprite = 407;
    inline constexpr std::int32_t kSidebarSwordsSprite = 554;
    inline constexpr std::int32_t kSidebarBottomSprite = 404;
    inline constexpr std::int32_t kSidebarSwordsY = 200;

    // The swords 554 show when the window is at least this many logical pixels tall (Remake's
    // PANEL_MIN_HEIGHT).
    inline constexpr std::int32_t kSwordsMinHeight = 750;

    // The height of a window in logical UI pixels: floor(H / S). The swords threshold uses this one, not
    // the rounded-up height that tiles the background to the bottom edge.
    [[nodiscard]] constexpr std::int32_t logicalWindowHeight(std::int32_t framebufferHeight,
                                                             std::int32_t scale) noexcept {
        return framebufferHeight / scale;
    }

    [[nodiscard]] constexpr bool panelShowsSwords(std::int32_t logicalHeight) noexcept {
        return logicalHeight >= kSwordsMinHeight;
    }

    // Y of the tab row ("Top" in the layout notes) and of the tiled bottom sprite 404: 368 under the
    // swords, 190 without them.
    [[nodiscard]] constexpr std::int32_t panelControlsTop(std::int32_t logicalHeight) noexcept {
        return panelShowsSwords(logicalHeight) ? 368 : 190;
    }

    // System cursors drawn from GUI.rxx (gui-widgets.md 3.2) that the game uses.
    enum class CursorKind : std::uint8_t {
        Default,
        Scroll0, // up, then clockwise: up-right, right, down-right, down, down-left, left, up-left
        Scroll1,
        Scroll2,
        Scroll3,
        Scroll4,
        Scroll5,
        Scroll6,
        Scroll7,
        Drag,
        Info, // over a unit of the local hand
        Count
    };
    inline constexpr std::size_t kCursorKindCount = static_cast<std::size_t>(CursorKind::Count);

    // Sprite of GUI.rxx and the hand-measured offset that moves the hotspot.
    struct CursorSpec {
        std::int32_t sprite;
        std::int32_t offsetX;
        std::int32_t offsetY;
    };

    [[nodiscard]] const CursorSpec& cursorSpec(CursorKind kind) noexcept;

    // One axis of the hotspot in screen pixels: max(-pivot + offset, 0) * S.
    [[nodiscard]] constexpr std::int32_t cursorHotspot(std::int32_t pivot, std::int32_t offset,
                                                       std::int32_t scale) noexcept {
        return (-pivot + offset > 0 ? -pivot + offset : 0) * scale;
    }

    // The scroll cursor for the edge the pointer is in; Default away from the edges.
    [[nodiscard]] CursorKind edgeScrollCursor(const EdgeScroll& edge) noexcept;

}
