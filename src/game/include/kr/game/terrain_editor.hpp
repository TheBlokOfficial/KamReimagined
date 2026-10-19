#pragma once

#include <kr/platform/input.hpp>
#include <kr/render/terrain_picking.hpp>
#include <kr/sim/command.hpp>
#include <kr/sim/terrain_kind.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace kr::game {

    enum class EditMode : std::uint8_t { Height, Kind };

    // Kinds the editor paints, in Q/E cycling order; each has a base tile in terrain_kinds.json.
    inline constexpr std::array kPaintKinds{
        sim::TerrainKind::Grass, sim::TerrainKind::Dirt,  sim::TerrainKind::Sand, sim::TerrainKind::Stone,
        sim::TerrainKind::Snow,  sim::TerrainKind::Water, sim::TerrainKind::Coal};

    // Height change of one tick with a mouse button held: about the old 4 of 0..100, scaled by 17 / 10 to the
    // 0..255 range (ADR-0004, point 10).
    inline constexpr std::int32_t kHeightStep = 7;

    // Turns mouse and keys into terrain-edit commands. H / K select height or kind mode, Q / E cycle the
    // paint kind. In height mode the left button raises and the right button lowers the vertex picked when
    // the button went down (the terrain rising under the pointer must not move the edit away); in kind mode
    // the left button paints the paint kind on the hovered vertex. Every simulated tick with a button held
    // yields one command, and a click shorter than a tick still yields one.
    class TerrainEditor {
    public:
        // Once per frame, after input polling; `hover` is the pick under the pointer, if any.
        void onFrame(const platform::Input& input, const std::optional<render::TerrainPick>& hover) noexcept;

        // Once per simulated tick, before World::tick(): the command of that tick, if any.
        [[nodiscard]] std::optional<sim::Command> commandForTick() noexcept;

        [[nodiscard]] EditMode mode() const noexcept { return m_mode; }
        [[nodiscard]] sim::TerrainKind paintKind() const noexcept { return kPaintKinds[m_kindIndex]; }

    private:
        struct Vertex {
            std::int32_t x = 0;
            std::int32_t y = 0;
        };

        EditMode m_mode = EditMode::Height;
        std::size_t m_kindIndex = 0;
        std::optional<render::TerrainPick> m_hover;
        std::optional<Vertex> m_heldVertex; // height mode: the vertex being raised or lowered
        bool m_raiseDown = false;
        bool m_lowerDown = false;
        bool m_raiseClicked = false; // pressed since the last tick
        bool m_lowerClicked = false;
    };

    [[nodiscard]] std::string_view toString(EditMode mode) noexcept;

    // Display name of a paint kind; "?" for kinds outside kPaintKinds.
    [[nodiscard]] std::string_view paintKindName(sim::TerrainKind kind) noexcept;

}
