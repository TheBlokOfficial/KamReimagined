#include "build_cursor.hpp"

#include <kr/data/house_footprint.hpp>
#include <kr/game/unit_sprites.hpp>

#include <limits>

namespace kr::game {

    namespace {

        // GUI.rxx sprite number (1-based) of each mark that is a sprite, 0 for the cyan quad.
        constexpr std::int32_t guiNumberOf(CursorMarkKind kind) noexcept {
            switch (kind) {
            case CursorMarkKind::Entrance:
                return 481;
            case CursorMarkKind::Block:
                return 479;
            case CursorMarkKind::BlockEntrance:
                return 482;
            case CursorMarkKind::BlockMine:
                return 480;
            case CursorMarkKind::OkQuad:
            case CursorMarkKind::Doomed:
                break;
            }
            return 0;
        }

        CursorMarkKind markKind(sim::MarkerKind kind) noexcept {
            switch (kind) {
            case sim::MarkerKind::Outline:
                return CursorMarkKind::OkQuad;
            case sim::MarkerKind::Entrance:
                return CursorMarkKind::Entrance;
            case sim::MarkerKind::Block:
                return CursorMarkKind::Block;
            case sim::MarkerKind::BlockEntrance:
                return CursorMarkKind::BlockEntrance;
            case sim::MarkerKind::BlockMine:
                return CursorMarkKind::BlockMine;
            }
            return CursorMarkKind::Block;
        }

        bool ownHouseAt(const sim::World& world, std::uint8_t hand, sim::TilePos tile) {
            const sim::House* house = world.houses().get(sim::houseAt(world, tile));
            return house != nullptr && house->owner == hand;
        }

    }

    // A mark sits on the tile centre, lifted by the terrain height there. As in the original it hangs by its
    // pivot from the bottom edge, so the top is the lifted centre minus pivot and height. It goes above
    // everything (sort key at the top).
    void addCursorMarks(const sim::TerrainView& terrain, std::span<const CursorMark> marks,
                        render::WorldSpriteLayer& sprites, std::vector<render::SpriteInstance>& scratch) {
        constexpr std::int32_t kTile = render::kSpritePixelsPerTile;
        constexpr std::int32_t kCentre5 = kTile * render::kSortKeyScale / 2;
        const std::span<const render::SpriteGeometry> geometry = sprites.geometry(render::WorldArchive::Gui);
        const std::uint32_t base = sprites.archiveBase(render::WorldArchive::Gui);
        scratch.clear();
        for (const CursorMark& mark : marks) {
            const std::int32_t number = guiNumberOf(mark.kind);
            if (number <= 0 || static_cast<std::size_t>(number) > geometry.size() || mark.tile.x < 0 ||
                mark.tile.x >= terrain.width || mark.tile.y < 0 || mark.tile.y >= terrain.height) {
                continue;
            }
            const render::SpriteGeometry& sprite = geometry[static_cast<std::size_t>(number - 1)];
            if (sprite.width == 0) {
                continue;
            }
            const std::int32_t anchorY =
                liftedPixelY(terrain, mark.tile.x * kTile * render::kSortKeyScale + kCentre5,
                             mark.tile.y * kTile * render::kSortKeyScale + kCentre5);
            scratch.push_back({.x = mark.tile.x * kTile + kTile / 2 + sprite.pivotX,
                               .y = anchorY - sprite.pivotY - sprite.height,
                               .sprite = base + static_cast<std::uint32_t>(number - 1),
                               .sortKey = std::numeric_limits<std::int32_t>::max()});
        }
        sprites.addSprites(scratch);
    }

    void drawCursorQuads(render::TerrainRenderer& terrain, const render::TerrainCamera& camera,
                         render::Viewport view, std::span<const CursorMark> marks,
                         std::vector<sim::TilePos>& scratch) {
        scratch.clear();
        for (const CursorMark& mark : marks) {
            if (mark.kind == CursorMarkKind::OkQuad) {
                scratch.push_back(mark.tile);
            }
        }
        terrain.drawTileOutlines(camera, view, scratch, {0.0F, 1.0F, 1.0F, 1.0F});
    }

    std::optional<sim::TilePos> houseAnchor(const sim::World& world, std::uint8_t type, sim::TilePos tile) {
        const auto& types = world.houseTypes().types;
        if (type >= types.size()) {
            return std::nullopt;
        }
        const data::FootprintTile anchor = data::anchorOfEntrance(types[type], tile.x, tile.y);
        return sim::TilePos{anchor.x, anchor.y};
    }

    std::optional<sim::PlanKind> planKindOf(ui::BuildMode mode) noexcept {
        switch (mode) {
        case ui::BuildMode::Road:
            return sim::PlanKind::Road;
        case ui::BuildMode::Field:
            return sim::PlanKind::Corn;
        case ui::BuildMode::Wine:
            return sim::PlanKind::Wine;
        default:
            return std::nullopt;
        }
    }

    bool hasOwnPlan(const sim::BuildQueryInputs& inputs, std::uint8_t hand, sim::TilePos tile,
                    std::optional<sim::PlanKind> kind) {
        for (const sim::PlanOnTile& plan : sim::planAt(inputs, tile)) {
            if (plan.hand == hand && (!kind || plan.kind == *kind)) {
                return true;
            }
        }
        return false;
    }

    std::vector<CursorMark> cursorOverlay(const sim::World& world, const sim::BuildQueryInputs& inputs,
                                          std::uint8_t hand, ui::BuildMode mode, std::uint8_t houseType,
                                          sim::TilePos tile, bool eraseDrag) {
        std::vector<CursorMark> marks;
        if (mode == ui::BuildMode::House) {
            const auto anchor = houseAnchor(world, houseType, tile);
            if (!anchor) {
                return marks;
            }
            const sim::HousePlanCheck check =
                sim::checkHousePlan(world, inputs, hand, houseType, anchor->x, anchor->y);
            for (const sim::PlacementMarker& marker : check.markers()) {
                marks.push_back({marker.tile, markKind(marker.kind)});
            }
        } else if (mode == ui::BuildMode::Erase) {
            const bool removable =
                hasOwnPlan(inputs, hand, tile, std::nullopt) || ownHouseAt(world, hand, tile);
            marks.push_back({tile, removable ? CursorMarkKind::OkQuad : CursorMarkKind::Block});
        } else if (const auto kind = planKindOf(mode)) {
            const bool ok = !eraseDrag && sim::canPlanField(world, inputs, hand, tile, *kind);
            marks.push_back({tile, ok ? CursorMarkKind::OkQuad : CursorMarkKind::Block});
        }
        return marks;
    }

    std::optional<sim::Command> placeHouseCommand(const sim::World& world,
                                                  const sim::BuildQueryInputs& inputs, std::uint8_t hand,
                                                  std::uint8_t type, sim::TilePos tile) {
        const auto anchor = houseAnchor(world, type, tile);
        if (!anchor) {
            return std::nullopt;
        }
        if (!sim::checkHousePlan(world, inputs, hand, type, anchor->x, anchor->y).valid) {
            return std::nullopt;
        }
        return sim::PlaceHousePlan{type, anchor->x, anchor->y};
    }

    std::optional<sim::Command> fieldDragCommand(const sim::World& world, const sim::BuildQueryInputs& inputs,
                                                 std::uint8_t hand, sim::PlanKind kind, sim::TilePos tile,
                                                 bool erase) {
        if (erase) {
            if (hasOwnPlan(inputs, hand, tile, kind)) {
                return sim::RemoveFieldPlan{tile};
            }
        } else if (sim::canPlanField(world, inputs, hand, tile, kind)) {
            return sim::AddFieldPlan{kind, tile};
        }
        return std::nullopt;
    }

    std::optional<sim::Command> eraseDragCommand(const sim::BuildQueryInputs& inputs, std::uint8_t hand,
                                                 sim::TilePos tile) {
        for (const sim::PlanOnTile& plan : sim::planAt(inputs, tile)) {
            if (plan.hand != hand) {
                continue;
            }
            if (plan.kind == sim::PlanKind::House) {
                return sim::RemoveHousePlan{tile};
            }
            return sim::RemoveFieldPlan{tile};
        }
        return std::nullopt;
    }

}
