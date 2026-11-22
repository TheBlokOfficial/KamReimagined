#include <kr/game/panel_layout.hpp>

namespace kr::game {

    const CursorSpec& cursorSpec(CursorKind kind) noexcept {
        static constexpr std::array<CursorSpec, kCursorKindCount> kSpecs{{
            {1, 0, 0},     // Default
            {4, 8, 0},     // Scroll0
            {7, 17, 0},    // Scroll1
            {3, 17, 8},    // Scroll2
            {9, 17, 17},   // Scroll3
            {5, 8, 17},    // Scroll4
            {8, 0, 17},    // Scroll5
            {2, 0, 8},     // Scroll6
            {6, 0, 0},     // Scroll7
            {451, 0, 0},   // Drag
            {452, 0, 9},   // Info
            {457, 20, 10}, // Attack
            {460, 0, 18},  // JoinYes
            {450, 0, 20},  // JoinNo
        }};
        return kSpecs[static_cast<std::size_t>(kind)];
    }

    CursorKind edgeScrollCursor(const EdgeScroll& edge) noexcept {
        // Rows are up / none / down, columns left / none / right (gui-widgets.md 3.2).
        static constexpr CursorKind kByDirection[3][3] = {
            {CursorKind::Scroll7, CursorKind::Scroll0, CursorKind::Scroll1},
            {CursorKind::Scroll6, CursorKind::Default, CursorKind::Scroll2},
            {CursorKind::Scroll5, CursorKind::Scroll4, CursorKind::Scroll3}};
        const auto sign = [](float value) { return value < 0.0F ? 0 : (value > 0.0F ? 2 : 1); };
        return kByDirection[sign(edge.y)][sign(edge.x)];
    }

}
