#pragma once

#include "map_tool.hpp"

#include <kr/sim/world.hpp>
#include <kr/ui/build_panel.hpp>

#include <cstdint>
#include <optional>
#include <vector>

namespace kr::game {

    // What the Houses page puts on the map for the active player. The left button places the chosen house,
    // one a press, or lays road, fields or vineyards along the drag, and with the erase mode erases whatever
    // stands along it. A right click lets go of the mode.
    class BuildTool final : public MapTool {
    public:
        [[nodiscard]] ui::BuildMode mode() const noexcept { return m_mode; }
        // The house type of the House mode.
        [[nodiscard]] std::uint8_t house() const noexcept { return m_house; }
        void setMode(ui::BuildMode mode) noexcept { m_mode = mode; }
        void setHouse(std::uint8_t type) noexcept {
            m_mode = ui::BuildMode::House;
            m_house = type;
        }
        // The growth stage sown, from 0, of the field or the wine mode.
        [[nodiscard]] std::uint8_t stage(sim::FieldKind kind) const noexcept {
            return kind == sim::FieldKind::Corn ? m_cornStage : m_wineStage;
        }
        // Moves that stage by `steps`, wrapping within the `count` stages of the kind.
        void stepStage(sim::FieldKind kind, int steps, std::size_t count) noexcept;

        [[nodiscard]] bool usesLeftButton() const noexcept override { return m_mode != ui::BuildMode::None; }
        [[nodiscard]] bool usesRightButton() const noexcept override { return false; }
        void rightClick() override { m_mode = ui::BuildMode::None; }
        void press(EditorSession& session, sim::TilePos tile, platform::MouseButton button) override;
        void drag(EditorSession& session, sim::TilePos tile, std::int32_t elapsedMs) override;
        void leave() override { m_last.reset(); }
        void release(EditorSession&) override {}
        void cursorMarks(const EditorSession& session, sim::TilePos tile, bool stroking,
                         std::vector<CursorMark>& out) const override;

    private:
        ui::BuildMode m_mode = ui::BuildMode::None;
        std::uint8_t m_house = 0;
        std::uint8_t m_cornStage = 0;
        std::uint8_t m_wineStage = 0;
        // The running stroke's: keys may change the mode while the button is held.
        ui::BuildMode m_stroke = ui::BuildMode::None;
        std::optional<sim::TilePos> m_last;
        bool m_houseTried = false;
    };

}
