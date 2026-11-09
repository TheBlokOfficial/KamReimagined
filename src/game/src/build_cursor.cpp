#include "build_cursor.hpp"

#include <kr/data/house_footprint.hpp>

namespace kr::game {

    namespace {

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

    bool hasOwnPlan(const sim::World& world, std::uint8_t hand, sim::TilePos tile,
                    std::optional<sim::PlanKind> kind) {
        const sim::WorldBuildInputs inputs(world);
        for (const sim::PlanOnTile& plan : sim::planAt(inputs, tile)) {
            if (plan.hand == hand && (!kind || plan.kind == *kind)) {
                return true;
            }
        }
        return false;
    }

    std::vector<CursorMark> cursorOverlay(const sim::World& world, std::uint8_t hand, ui::BuildMode mode,
                                          std::uint8_t houseType, sim::TilePos tile, bool eraseDrag) {
        std::vector<CursorMark> marks;
        if (mode == ui::BuildMode::House) {
            const auto anchor = houseAnchor(world, houseType, tile);
            if (!anchor) {
                return marks;
            }
            const sim::WorldBuildInputs inputs(world);
            const sim::HousePlanCheck check =
                sim::checkHousePlan(world, inputs, hand, houseType, anchor->x, anchor->y);
            for (const sim::PlacementMarker& marker : check.markers()) {
                marks.push_back({marker.tile, markKind(marker.kind)});
            }
        } else if (mode == ui::BuildMode::Erase) {
            const bool removable =
                hasOwnPlan(world, hand, tile, std::nullopt) || ownHouseAt(world, hand, tile);
            marks.push_back({tile, removable ? CursorMarkKind::OkQuad : CursorMarkKind::Block});
        } else if (const auto kind = planKindOf(mode)) {
            if (eraseDrag) {
                if (hasOwnPlan(world, hand, tile, kind)) {
                    marks.push_back({tile, CursorMarkKind::Block});
                }
            } else if (sim::canPlanField(world, sim::WorldBuildInputs(world), hand, tile, *kind)) {
                marks.push_back({tile, CursorMarkKind::OkQuad});
            }
        }
        return marks;
    }

    std::optional<sim::Command> placeHouseCommand(const sim::World& world, std::uint8_t hand,
                                                  std::uint8_t type, sim::TilePos tile) {
        const auto anchor = houseAnchor(world, type, tile);
        if (!anchor) {
            return std::nullopt;
        }
        const sim::WorldBuildInputs inputs(world);
        if (!sim::checkHousePlan(world, inputs, hand, type, anchor->x, anchor->y).valid) {
            return std::nullopt;
        }
        return sim::PlaceHousePlan{type, anchor->x, anchor->y};
    }

    std::optional<sim::Command> fieldDragCommand(const sim::World& world, std::uint8_t hand,
                                                 sim::PlanKind kind, sim::TilePos tile, bool erase) {
        if (erase) {
            if (hasOwnPlan(world, hand, tile, kind)) {
                return sim::RemoveFieldPlan{tile};
            }
        } else if (sim::canPlanField(world, sim::WorldBuildInputs(world), hand, tile, kind)) {
            return sim::AddFieldPlan{kind, tile};
        }
        return std::nullopt;
    }

    std::optional<sim::Command> eraseDragCommand(const sim::World& world, std::uint8_t hand,
                                                 sim::TilePos tile) {
        const sim::WorldBuildInputs inputs(world);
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
