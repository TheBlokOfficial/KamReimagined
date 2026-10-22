#pragma once

#include "map_view.hpp"

#include <kr/data/unit_dat.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/game/application.hpp>
#include <kr/game/fixed_step_loop.hpp>
#include <kr/game/unit_sprites.hpp>
#include <kr/render/terrain_picking.hpp>
#include <kr/render/terrain_renderer.hpp>
#include <kr/render/world_sprite_layer.hpp>
#include <kr/sim/command.hpp>
#include <kr/sim/world.hpp>

#include <cstdint>
#include <functional>
#include <optional>

namespace kr::game {

    // One running match: the simulated world, its fixed-step tick loop and the renderers that draw it. It
    // knows nothing of the window or of how input arrives; commands come in through advance().
    class GameSession {
    public:
        // The command the player's input yields for one tick, if any.
        using TickCommandSource = std::function<std::optional<sim::Command>()>;

        GameSession(render::TerrainRenderer terrainRenderer, std::optional<render::WorldSpriteLayer> sprites,
                    const ApplicationOptions& options, sim::World world, render::SavedTerrainLook look,
                    data::UnitTypeTable unitTypes, data::UnitDatFile unitDat);

        // Runs the ticks that `elapsedNs` of real time adds up to, asking `commandForTick` before each. True
        // when one of them changed the terrain's heights.
        [[nodiscard]] bool advance(std::int64_t elapsedNs, const TickCommandSource& commandForTick);

        // Draws the world into `map` of the framebuffer, with `hover` highlighted. Sets the GL viewport to
        // the map rect, so whatever is drawn after it (the UI) must set its own.
        void draw(const MapRect& map, const render::TerrainCamera& camera,
                  const std::optional<render::TerrainPick>& hover);

        [[nodiscard]] const sim::World& world() const noexcept { return m_world; }

    private:
        // True when the tick changed the terrain's heights.
        [[nodiscard]] bool simulateTick(const TickCommandSource& commandForTick);

        void drawWorldSprites(render::Viewport view, const render::TerrainCamera& camera, std::uint32_t tick);

        bool m_smoothUnits;
        FixedStepLoop m_loop;
        // How far the frame is from the last tick to the next, moving units with --smooth-units; the terrain
        // is static between ticks.
        float m_alpha = 0.0F;
        sim::World m_world;
        // Unit types (units.json, with the render section) and unit.dat (stat patches applied), for
        // drawing units; empty when either file is missing.
        data::UnitTypeTable m_unitTypes;
        data::UnitDatFile m_unitDat;
        render::TerrainRenderer m_terrainRenderer;
        std::optional<render::WorldSpriteLayer> m_sprites; // empty: object, house and unit files missing
        WorldDrawList m_drawList;                          // reused every frame
    };

}
