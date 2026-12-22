#pragma once

#include <kr/render/terrain_renderer.hpp>
#include <kr/render/world_sprite_layer.hpp>
#include <kr/sim/build_query.hpp>
#include <kr/sim/command.hpp>
#include <kr/sim/world.hpp>
#include <kr/ui/build_panel.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace kr::game {

    // What the build cursor draws on one tile (economy-g2-build-ui.md W1, W2); the renderer maps the kinds to
    // a cyan wire quad and GUI 481, 479, 482, 480.
    // Doomed marks nothing itself: what stands on its tile is drawn in red.
    enum class CursorMarkKind : std::uint8_t { OkQuad, Entrance, Block, BlockEntrance, BlockMine, Doomed };

    struct CursorMark {
        sim::TilePos tile;
        CursorMarkKind kind = CursorMarkKind::OkQuad;

        friend bool operator==(const CursorMark&, const CursorMark&) = default;
    };

    // The marks the cursor on `tile` shows in `mode` for `hand`, with `inputs` (the queued plans,
    // PendingPlans); `eraseDrag` is a road, field or wine drag that is in erase mode (a removable plan is
    // marked Block there). House: the sim's marker query for the house whose entrance is on `tile`; the other
    // modes: one mark on `tile`. Empty for None and an unknown house.
    [[nodiscard]] std::vector<CursorMark>
    cursorOverlay(const sim::World& world, const sim::BuildQueryInputs& inputs, std::uint8_t hand,
                  ui::BuildMode mode, std::uint8_t houseType, sim::TilePos tile, bool eraseDrag);

    // Adds the marks that are sprites to `sprites`, on top of everything, each on its tile's centre; marks
    // off the map are skipped. `scratch` is overwritten, so that a caller reuses its memory every frame.
    void addCursorMarks(const sim::TerrainView& terrain, std::span<const CursorMark> marks,
                        render::WorldSpriteLayer& sprites, std::vector<render::SpriteInstance>& scratch);

    // Draws the marks that are cyan wire quads over the drawn world; `scratch` as above.
    void drawCursorQuads(render::TerrainRenderer& terrain, const render::TerrainCamera& camera,
                         render::Viewport view, std::span<const CursorMark> marks,
                         std::vector<sim::TilePos>& scratch);

    // The house anchor, as the sim's House uses it, for a house of `type` whose entrance is on `tile`;
    // nullopt for an unknown type.
    [[nodiscard]] std::optional<sim::TilePos> houseAnchor(const sim::World& world, std::uint8_t type,
                                                          sim::TilePos tile);

    // The plan kind a road, field or wine mode paints; nullopt for the other modes.
    [[nodiscard]] std::optional<sim::PlanKind> planKindOf(ui::BuildMode mode) noexcept;

    // True when `hand` has a plan of `kind` on `tile`, or a plan of any kind when `kind` is empty.
    [[nodiscard]] bool hasOwnPlan(const sim::BuildQueryInputs& inputs, std::uint8_t hand, sim::TilePos tile,
                                  std::optional<sim::PlanKind> kind);

    // The three command builders below check `inputs` (PendingPlans) so a plan already queued counts.
    // Place command for a click in house mode; nullopt when the footprint is not valid (play cantPlace).
    [[nodiscard]] std::optional<sim::Command> placeHouseCommand(const sim::World& world,
                                                                const sim::BuildQueryInputs& inputs,
                                                                std::uint8_t hand, std::uint8_t type,
                                                                sim::TilePos tile);

    // The command one tile of a road, field or wine drag sends: add when `erase` is false and the tile can
    // take the plan, remove when `erase` is true and it holds the hand's plan of that kind; else nullopt.
    [[nodiscard]] std::optional<sim::Command> fieldDragCommand(const sim::World& world,
                                                               const sim::BuildQueryInputs& inputs,
                                                               std::uint8_t hand, sim::PlanKind kind,
                                                               sim::TilePos tile, bool erase);

    // The command one tile of an erase-mode drag sends: remove the hand's house plan or field plan there
    // (never a house); nullopt when there is none.
    [[nodiscard]] std::optional<sim::Command> eraseDragCommand(const sim::BuildQueryInputs& inputs,
                                                               std::uint8_t hand, sim::TilePos tile);

}
