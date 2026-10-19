#include <kr/render/terrain_picking.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace kr::render {

    namespace {

        // Highest lift of a vertex: a tile row reaches this far above its flat position.
        constexpr std::int64_t kMaxLift = std::int64_t{sim::Terrain::kMaxHeight} * kPickUnitsPerHeight;

        constexpr std::int64_t floorDiv(std::int64_t value, std::int64_t divisor) noexcept {
            const std::int64_t quotient = value / divisor;
            return (value % divisor != 0 && value < 0) ? quotient - 1 : quotient;
        }

        constexpr std::int64_t ceilDiv(std::int64_t value, std::int64_t divisor) noexcept {
            return -floorDiv(-value, divisor);
        }

        PickPoint corner(const sim::TerrainView& terrain, std::int32_t x, std::int32_t y) noexcept {
            return projectVertex(x, y, terrain.heights[terrain.vertexIndex(x, y)]);
        }

        constexpr std::int64_t cross(PickPoint from, PickPoint to, PickPoint point) noexcept {
            return (to.x - from.x) * (point.y - from.y) - (to.y - from.y) * (point.x - from.x);
        }

        // Inclusive of the edges and independent of the winding: steep slopes can flip a drawn triangle, and
        // the shader draws both faces.
        constexpr bool triangleContains(PickPoint a, PickPoint b, PickPoint c, PickPoint point) noexcept {
            const std::int64_t ab = cross(a, b, point);
            const std::int64_t bc = cross(b, c, point);
            const std::int64_t ca = cross(c, a, point);
            const bool anyNegative = ab < 0 || bc < 0 || ca < 0;
            const bool anyPositive = ab > 0 || bc > 0 || ca > 0;
            return !(anyNegative && anyPositive);
        }

        constexpr std::int64_t squaredDistance(PickPoint a, PickPoint b) noexcept {
            const std::int64_t dx = a.x - b.x;
            const std::int64_t dy = a.y - b.y;
            return dx * dx + dy * dy;
        }

        std::optional<TerrainPick> pickTile(const sim::TerrainView& terrain, std::int32_t tileX,
                                            std::int32_t tileY, PickPoint point) noexcept {
            // Corner order: top-left, top-right, bottom-left, bottom-right; it also breaks distance ties.
            const std::array<PickPoint, 4> corners{
                corner(terrain, tileX, tileY),
                corner(terrain, tileX + 1, tileY),
                corner(terrain, tileX, tileY + 1),
                corner(terrain, tileX + 1, tileY + 1),
            };
            // Split along the NW-SE diagonal, like the shader's kCorners.
            if (!triangleContains(corners[0], corners[1], corners[3], point) &&
                !triangleContains(corners[0], corners[3], corners[2], point)) {
                return std::nullopt;
            }
            std::size_t nearest = 0;
            for (std::size_t i = 1; i < corners.size(); ++i) {
                if (squaredDistance(corners[i], point) < squaredDistance(corners[nearest], point)) {
                    nearest = i;
                }
            }
            return TerrainPick{tileX, tileY, tileX + static_cast<std::int32_t>(nearest % 2),
                               tileY + static_cast<std::int32_t>(nearest / 2)};
        }

    }

    PickPoint screenToPickPoint(const TerrainCamera& camera, Viewport viewport, ScreenPoint screen) noexcept {
        if (!(camera.pixelsPerTile > 0.0F)) {
            return {};
        }
        const ScreenPoint origin = terrainOrigin(camera, viewport);
        // The same float texel scale the shaders get, so pick and picture share one transform.
        const double scale =
            static_cast<double>(kPickUnitsPerTexel) / static_cast<double>(camera.texelScale());
        return {std::llround((static_cast<double>(screen.x) - static_cast<double>(origin.x)) * scale),
                std::llround((static_cast<double>(screen.y) - static_cast<double>(origin.y)) * scale)};
    }

    std::optional<TerrainPick> pickTerrain(const sim::TerrainView& terrain, PickPoint point) noexcept {
        if (terrain.width <= 0 || terrain.height <= 0) {
            return std::nullopt;
        }
        // Heights move vertices only vertically, so the column is fixed by x; on a column border the right
        // tile is drawn later and is tried first.
        const std::int64_t column = floorDiv(point.x, kPickUnitsPerTile);
        const bool onBorder = point.x == column * kPickUnitsPerTile;
        // A row covers flat y from its top minus the highest lift down to its bottom; tried bottom-up, since
        // a lower row is drawn later and occludes the rows behind it.
        const std::int64_t lowestRow =
            std::min<std::int64_t>(floorDiv(point.y + kMaxLift, kPickUnitsPerTile), terrain.height - 1);
        const std::int64_t highestRow = std::max<std::int64_t>(ceilDiv(point.y, kPickUnitsPerTile) - 1, 0);
        for (std::int64_t row = lowestRow; row >= highestRow; --row) {
            for (std::int64_t tileX = column; tileX >= column - (onBorder ? 1 : 0); --tileX) {
                if (tileX < 0 || tileX >= terrain.width) {
                    continue;
                }
                if (auto pick = pickTile(terrain, static_cast<std::int32_t>(tileX),
                                         static_cast<std::int32_t>(row), point)) {
                    return pick;
                }
            }
        }
        return std::nullopt;
    }

    std::optional<TerrainPick> pickTerrain(const sim::TerrainView& terrain, const TerrainCamera& camera,
                                           Viewport viewport, ScreenPoint screen) noexcept {
        if (!(camera.pixelsPerTile > 0.0F)) {
            return std::nullopt;
        }
        return pickTerrain(terrain, screenToPickPoint(camera, viewport, screen));
    }

}
