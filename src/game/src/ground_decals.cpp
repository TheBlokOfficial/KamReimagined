#include "ground_decals.hpp"

#include <kr/data/house_footprint.hpp>

#include <algorithm>
#include <array>
#include <span>

namespace kr::game {

    namespace {
        // GUI.rxx numbers (1-based): markups (economy-plan-markup-geometry.md section 1) and the rope's
        // edges.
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

        // Fence kinds (economy-plan-markup-geometry.md W7-W9); a tile off the map is kOffMap, which differs
        // from all.
        enum Fence : std::uint8_t { kNone, kWood, kCorn, kWine, kOffMap };
        // GUI.rxx numbers of the north/south edge; the west/east edge is the next one.
        constexpr std::array<std::uint32_t, 4> kFenceHorizontal = {0, 463, 461, 462};
        constexpr std::array<std::uint32_t, 4> kFenceVertical = {0, 467, 465, 466};

        Fence fenceAt(std::span<const sim::FieldEntry> fields, const sim::TerrainView& terrain, int x,
                      int y) {
            if (x < 0 || x >= terrain.width || y < 0 || y >= terrain.height) {
                return kOffMap;
            }
            const auto tile = static_cast<std::uint32_t>(y * terrain.width + x);
            const auto field = std::ranges::lower_bound(fields, tile, {}, &sim::FieldEntry::tile);
            if (field != fields.end() && field->tile == tile) {
                return field->kind == sim::FieldKind::Corn ? kCorn : kWine;
            }
            const auto lock = static_cast<sim::TileLock>(
                terrain.locks[static_cast<std::size_t>(y) * static_cast<std::size_t>(terrain.width) +
                              static_cast<std::size_t>(x)]);
            return lock == sim::TileLock::Fenced || lock == sim::TileLock::Digged ? kWood : kNone;
        }

        // An empty `explored` (no fog data) counts every tile as explored; off the map is not.
        bool isExplored(std::span<const std::uint8_t> explored, const sim::TerrainView& terrain, int x,
                        int y) {
            if (x < 0 || x >= terrain.width || y < 0 || y >= terrain.height) {
                return false;
            }
            return explored.empty() ||
                   explored[static_cast<std::size_t>(y) * static_cast<std::size_t>(terrain.width) +
                            static_cast<std::size_t>(x)] != 0;
        }

        // One lookup per tile of the visible rect plus a one-tile margin for the neighbours.
        void appendFences(std::span<const sim::FieldEntry> fields, const sim::TerrainView& terrain,
                          std::span<const std::uint8_t> explored, const render::TileRect& visible,
                          std::uint32_t base, std::size_t guiCount, std::vector<render::GroundDecal>& out) {
            const int width = visible.x1 - visible.x0 + 2;
            const int height = visible.y1 - visible.y0 + 2;
            if (width <= 2 || height <= 2) {
                return;
            }
            std::vector<Fence> kinds(static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
            for (int row = 0; row < height; ++row) {
                for (int column = 0; column < width; ++column) {
                    kinds[static_cast<std::size_t>(row * width + column)] =
                        fenceAt(fields, terrain, visible.x0 + column - 1, visible.y0 + row - 1);
                }
            }
            for (int y = visible.y0; y < visible.y1; ++y) {
                for (int x = visible.x0; x < visible.x1; ++x) {
                    const auto at = [&](int dx, int dy) {
                        return kinds[static_cast<std::size_t>((y - visible.y0 + 1 + dy) * width +
                                                              (x - visible.x0 + 1 + dx))];
                    };
                    const Fence kind = at(0, 0);
                    if (kind == kNone || kind == kOffMap || !isExplored(explored, terrain, x, y)) {
                        continue;
                    }
                    const auto edge = [&](int dx, int dy, render::DecalShape shape, std::uint32_t number) {
                        if (at(dx, dy) != kind && number <= guiCount) {
                            out.push_back({x, y, shape, base + number - 1});
                        }
                    };
                    edge(0, -1, render::DecalShape::EdgeNorth, kFenceHorizontal[kind]);
                    edge(0, 1, render::DecalShape::EdgeSouth, kFenceHorizontal[kind]);
                    edge(-1, 0, render::DecalShape::EdgeWest, kFenceVertical[kind]);
                    edge(1, 0, render::DecalShape::EdgeEast, kFenceVertical[kind]);
                }
            }
        }

        void appendRope(const data::HouseTypeDefinition& type, int x, int y, const sim::TerrainView& terrain,
                        std::span<const std::uint8_t> explored, std::uint32_t base, std::size_t guiCount,
                        std::vector<render::GroundDecal>& out) {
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
                if (number > guiCount || !isExplored(explored, terrain, tileX, tileY)) {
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

    void appendGroundDecals(const sim::World& world, const sim::TerrainView& terrain,
                            std::span<const sim::FieldEntry> fields, std::uint8_t hand,
                            const render::TileRect& visible, std::uint32_t guiBase, std::size_t guiCount,
                            const PendingPlans& pending, std::span<const std::uint8_t> explored,
                            std::vector<render::GroundDecal>& out) {
        const auto& types = world.houseTypes().types;
        // Fences first: they lie under the plans (W10), and the draw follows list order.
        appendFences(fields, terrain, explored, visible, guiBase, guiCount, out);
        const auto inView = [&](sim::TilePos tile) {
            return tile.x >= visible.x0 && tile.x < visible.x1 && tile.y >= visible.y0 && tile.y < visible.y1;
        };
        const auto isChanged = [&](sim::TilePos tile) {
            return std::any_of(
                pending.fieldChanges().begin(), pending.fieldChanges().end(),
                [&](const FieldPlanChange& change) { return change.hand == hand && change.tile == tile; });
        };
        world.fieldPlans().forEachAlive([&](sim::EntityId<sim::FieldPlan>, const sim::FieldPlan& plan) {
            const std::uint32_t number = markupNumber(plan.kind);
            // A queued command decides the tile's plan, so the world's one is skipped here.
            if (plan.hand != hand || number == 0 || number > guiCount || !inView(plan.tile) ||
                !isExplored(explored, terrain, plan.tile.x, plan.tile.y) || isChanged(plan.tile)) {
                return;
            }
            out.push_back({plan.tile.x, plan.tile.y, render::DecalShape::Markup, guiBase + number - 1});
        });
        for (const FieldPlanChange& change : pending.fieldChanges()) {
            const std::uint32_t number = change.kind ? markupNumber(*change.kind) : 0;
            if (change.hand == hand && number != 0 && number <= guiCount && inView(change.tile) &&
                isExplored(explored, terrain, change.tile.x, change.tile.y)) {
                out.push_back(
                    {change.tile.x, change.tile.y, render::DecalShape::Markup, guiBase + number - 1});
            }
        }
        // A house plan: the world's, unless a queued removal takes it, and the queued new ones (ghosts).
        const auto ropeOf = [&](const sim::HousePlan& plan) {
            if (plan.hand != hand || plan.type >= types.size()) {
                return;
            }
            const data::FootprintRect bounds = data::footprintBounds(types[plan.type], plan.x, plan.y);
            if (bounds.right < visible.x0 || bounds.left >= visible.x1 || bounds.bottom < visible.y0 ||
                bounds.top >= visible.y1) {
                return;
            }
            appendRope(types[plan.type], plan.x, plan.y, terrain, explored, guiBase, guiCount, out);
        };
        world.housePlans().forEachAlive([&](sim::EntityId<sim::HousePlan>, const sim::HousePlan& plan) {
            if (std::ranges::find(pending.removedHouses(), plan) == pending.removedHouses().end()) {
                ropeOf(plan);
            }
        });
        for (const sim::HousePlan& plan : pending.addedHouses()) {
            ropeOf(plan);
        }
    }

}
