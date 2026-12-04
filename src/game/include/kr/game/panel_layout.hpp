#pragma once

#include <kr/game/camera.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

namespace kr::game {

    // The side panel's numbers (ADR-0010 points 4 and 11; gui-gameplay-layout.md 1.1, gui-widgets.md 3.2),
    // kept in a public header so tests can pin them. One UI pixel is one framebuffer pixel (ADR-0010).

    // The side panel's width in pixels, whatever the window size (ADR-0010 point 4).
    inline constexpr std::int32_t kPanelWidth = 224;

    // GUI.rxx sprites of the panel's background.
    inline constexpr std::int32_t kSidebarTopSprite = 407;
    inline constexpr std::int32_t kSidebarSwordsSprite = 554;
    inline constexpr std::int32_t kSidebarBottomSprite = 404;
    inline constexpr std::int32_t kSidebarSwordsY = 200;

    // The minimap control, over the panel background (minimap.md Place): 176 x 176 at (10, 10).
    inline constexpr std::int32_t kMinimapX = 10;
    inline constexpr std::int32_t kMinimapY = 10;
    inline constexpr std::int32_t kMinimapSize = 176;

    // The swords 554 show when the window is at least this many pixels tall (Remake's
    // PANEL_MIN_HEIGHT).
    inline constexpr std::int32_t kSwordsMinHeight = 750;

    [[nodiscard]] constexpr bool panelShowsSwords(std::int32_t windowHeight) noexcept {
        return windowHeight >= kSwordsMinHeight;
    }

    // Y of the tab row ("Top" in the layout notes) and of the tiled bottom sprite 404: 368 under the
    // swords, 190 without them.
    [[nodiscard]] constexpr std::int32_t panelControlsTop(std::int32_t windowHeight) noexcept {
        return panelShowsSwords(windowHeight) ? 368 : 190;
    }

    // The four tab buttons (gui-gameplay-layout.md 1.3): Build, Ratios, Stats, Menu. The icon of tab i is
    // GUI.rxx 439 + i and its hint the text 102 + i; the button sits at x = 9 + 46 * i, Top + 4.
    inline constexpr std::int32_t kTabCount = 4;
    inline constexpr std::int32_t kTabIconSprite = 439;
    inline constexpr std::int32_t kTabHintText = 102;
    inline constexpr std::int32_t kTabPadX = 9;
    inline constexpr std::int32_t kTabStepX = 46;
    inline constexpr std::int32_t kTabOffsetY = 4;
    inline constexpr std::int32_t kTabWidth = 42;
    inline constexpr std::int32_t kTabHeight = 36;

    // The speed indicator (gui-gameplay-layout.md 1.3, game-speed.md 2): the clock image (GUI.rxx 556 +
    // frame), then the speed and the game-time labels, centred on x 265. Window-absolute: they sit right of
    // the panel column, over the map.
    inline constexpr std::int32_t kSpeedClockFirstSprite = 556;
    inline constexpr std::int32_t kSpeedClockX = 232;
    inline constexpr std::int32_t kSpeedClockY = 8;
    inline constexpr std::int32_t kSpeedClockWidth = 67;
    inline constexpr std::int32_t kSpeedClockHeight = 65;
    inline constexpr std::int32_t kSpeedLabelCenterX = 265;
    inline constexpr std::int32_t kSpeedLabelY = 48;
    inline constexpr std::int32_t kGameTimeLabelY = 80;
    inline constexpr std::int32_t kSpeedLabelWidth = 80; // wide enough for "72:12:34"; centred on the x above
    inline constexpr std::int32_t kSpeedLabelHeight = 20;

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
        Info,    // over a unit of the local hand
        Attack,  // over an enemy the selected group can attack
        JoinYes, // join mode, over a warrior the selected group can link to
        JoinNo,  // join mode, anywhere else on the map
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

    // One axis of the hotspot in screen pixels: max(-pivot + offset, 0).
    [[nodiscard]] constexpr std::int32_t cursorHotspot(std::int32_t pivot, std::int32_t offset) noexcept {
        return -pivot + offset > 0 ? -pivot + offset : 0;
    }

    // The scroll cursor for the edge the pointer is in; Default away from the edges.
    [[nodiscard]] CursorKind edgeScrollCursor(const EdgeScroll& edge) noexcept;

}
