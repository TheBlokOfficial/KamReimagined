#include "ground_decals.hpp"

#include <kr/data/house_footprint.hpp>

#include <array>

namespace kr::game {

    namespace {
        // GUI.rxx numbers (1-based): markups (plan-markup-geometry.md section 1) and the rope's edges.
        constexpr std::uint32_t kRoadMarkup = 105;
        constexpr std::uint32_t kCornMarkup = 107;
        constexpr std::uint32_t kWineMarkup = 108;
        constexpr std::uint32_t kRopeHorizontal = 105;
        constexpr std::uint32_t kRopeVertical = 117;

        std::uint32_t markupNumber(sim::PlanKind kind) {
            switch (kind) {
            case sim::PlanKind::Road:
                return kRoadMarkup;
            case sim::PlanKind::Corn:
                return kCornMarkup;
            case sim::PlanKind::Wine:
                return kWineMarkup;
            case sim::PlanKind::House:
                break;
            }
            return 0;
        }

        void appendRope(const data::HouseTypeDefinition& type, int x, int y, const sim::TerrainView& terrain,
                        std::uint32_t base, std::size_t guiCount, std::vector<render::GroundDecal>& out) {
            constexpr int kSize = static_cast<int>(data::kHousePlanSize);
            const int originX = x - static_cast<int>(data::kHousePlanPositionColumn);
            const int originY = y - static_cast<int>(data::kHousePlanPositionRow);
            std::array<std::array<bool, kSize>, kSize> filled{};
            data::forEachFootprintTile(type, x, y, [&](data::FootprintTile tile, data::HousePlanTile) {
                filled[static_cast<std::size_t>(tile.y - originY)]
                      [static_cast<std::size_t>(tile.x - originX)] = true;
            });
            const auto edge = [&](int tileX, int tileY, int dx, int dy, render::DecalShape shape,
                                  std::uint32_t number) {
                const int column = tileX - originX + dx;
                const int row = tileY - originY + dy;
                const bool inside = column >= 0 && column < kSize && row >= 0 && row < kSize;
                if (inside && filled[static_cast<std::size_t>(row)][static_cast<std::size_t>(column)]) {
                    return;
                }
                if (number > guiCount || tileX < 0 || tileX >= terrain.width || tileY < 0 ||
                    tileY >= terrain.height) {
                    return;
                }
                out.push_back({tileX, tileY, shape, base + number - 1});
            };
            data::forEachFootprintTile(type, x, y, [&](data::FootprintTile tile, data::HousePlanTile) {
                edge(tile.x, tile.y, 0, -1, render::DecalShape::EdgeNorth, kRopeHorizontal);
                edge(tile.x, tile.y, 0, 1, render::DecalShape::EdgeSouth, kRopeHorizontal);
                edge(tile.x, tile.y, -1, 0, render::DecalShape::EdgeWest, kRopeVertical);
                edge(tile.x, tile.y, 1, 0, render::DecalShape::EdgeEast, kRopeVertical);
            });
        }
    }

    void appendGroundDecals(const sim::World& world, std::uint8_t hand, const render::TileRect& visible,
                            std::uint32_t guiBase, std::size_t guiCount,
                            std::vector<render::GroundDecal>& out) {
        world.fieldPlans().forEachAlive([&](sim::EntityId<sim::FieldPlan>, const sim::FieldPlan& plan) {
            const std::uint32_t number = markupNumber(plan.kind);
            if (plan.hand != hand || number == 0 || number > guiCount || plan.tile.x < visible.x0 ||
                plan.tile.x >= visible.x1 || plan.tile.y < visible.y0 || plan.tile.y >= visible.y1) {
                return;
            }
            out.push_back({plan.tile.x, plan.tile.y, render::DecalShape::Markup, guiBase + number - 1});
        });
        const auto& types = world.houseTypes().types;
        const sim::TerrainView terrain = world.terrainView();
        world.housePlans().forEachAlive([&](sim::EntityId<sim::HousePlan>, const sim::HousePlan& plan) {
            if (plan.hand != hand || plan.type >= types.size()) {
                return;
            }
            const data::FootprintRect bounds = data::footprintBounds(types[plan.type], plan.x, plan.y);
            if (bounds.right < visible.x0 || bounds.left >= visible.x1 || bounds.bottom < visible.y0 ||
                bounds.top >= visible.y1) {
                return;
            }
            appendRope(types[plan.type], plan.x, plan.y, terrain, guiBase, guiCount, out);
        });
    }

}
