#include "brush_kind.hpp"

#include "brush_objects.hpp"

#include <kr/core/isqrt.hpp>

#include <algorithm>
#include <cstdlib>

namespace kr::mapdoc {

    namespace {

        // Whether ground of `kind` is where ore of `resource` lies.
        bool isGroundOf(sim::TerrainKind kind, data::DepositResource resource) {
            switch (resource) {
            case data::DepositResource::Stone:
                return kind == sim::TerrainKind::Stone;
            case data::DepositResource::Coal:
                return kind == sim::TerrainKind::Coal;
            case data::DepositResource::Iron:
                return kind == sim::TerrainKind::Iron || kind == sim::TerrainKind::IronMount;
            case data::DepositResource::Gold:
                return kind == sim::TerrainKind::Gold || kind == sim::TerrainKind::GoldMount;
            }
            return false;
        }

        void removeDeposits(Stroke& stroke, const KindBrush& brush, sim::TilePos vertex) {
            const sim::Terrain& terrain = stroke.data().map.terrain;
            for (std::int32_t y = vertex.y - 1; y <= vertex.y; ++y) {
                for (std::int32_t x = vertex.x - 1; x <= vertex.x; ++x) {
                    if (!terrain.containsTile(x, y) || !maskAllowsTile(stroke, brush, {x, y})) {
                        continue;
                    }
                    TileState state = stroke.tile(x, y);
                    const auto deposit = sim::decodeDeposit(state.deposit);
                    if (deposit && !isGroundOf(brush.kind, deposit->resource)) {
                        state.deposit = sim::kDepositNone;
                        forgetLook(state);
                        stroke.setTile(x, y, state);
                    }
                }
            }
        }

        void paintVertex(Stroke& stroke, const KindBrush& brush, sim::TilePos vertex) {
            if (brush.mask && stroke.kindBefore(vertex.x, vertex.y) != *brush.mask) {
                return;
            }
            const sim::Terrain& terrain = stroke.data().map.terrain;
            const sim::TerrainKind before = terrain.kindAt(vertex.x, vertex.y);
            stroke.setKind(vertex.x, vertex.y, brush.kind);
            if (terrain.kindAt(vertex.x, vertex.y) != before) {
                removeDeposits(stroke, brush, vertex);
            }
        }

        // Whether no corner of `tile` has a kind drawn under `kind`. Kinds of one order are told apart by
        // their number, as the transitions are drawn.
        bool lowestOn(const Stroke& stroke, sim::TilePos tile, sim::TerrainKind kind) {
            const sim::Terrain& terrain = stroke.data().map.terrain;
            const auto& kinds = stroke.rules().sim.terrainKinds.kinds;
            const auto rank = [&kinds](sim::TerrainKind of) {
                const auto number = static_cast<std::size_t>(of);
                return std::pair(number < kinds.size() ? kinds[number].base.order : std::int16_t{0}, number);
            };
            bool found = false;
            for (std::int32_t dy = 0; dy <= 1; ++dy) {
                for (std::int32_t dx = 0; dx <= 1; ++dx) {
                    const sim::TerrainKind corner = terrain.kindAt(tile.x + dx, tile.y + dy);
                    if (rank(corner) < rank(kind)) {
                        return false;
                    }
                    found = found || corner == kind;
                }
            }
            return found;
        }

        // The tiles around a vertex the mask lets the stroke paint, where the brush's ground is what a
        // transition is drawn over: a river's banks turn with its water and keep their turn when land is
        // painted beside them.
        void applyStyle(Stroke& stroke, const KindBrush& brush, sim::TilePos vertex) {
            if (brush.mask && stroke.kindBefore(vertex.x, vertex.y) != *brush.mask) {
                return;
            }
            const sim::Terrain& terrain = stroke.data().map.terrain;
            for (std::int32_t y = vertex.y - 1; y <= vertex.y; ++y) {
                for (std::int32_t x = vertex.x - 1; x <= vertex.x; ++x) {
                    if (terrain.containsTile(x, y) && lowestOn(stroke, {x, y}, brush.kind)) {
                        TileState state = stroke.tile(x, y);
                        state.style = brush.style;
                        stroke.setTile(x, y, state);
                    }
                }
            }
        }

        // Whether painting the kind lays ore to mine; the bare gold and iron mountain kinds hold none.
        bool isOre(sim::TerrainKind kind) {
            return kind == sim::TerrainKind::Stone || kind == sim::TerrainKind::Coal ||
                   kind == sim::TerrainKind::Iron || kind == sim::TerrainKind::Gold;
        }

        // The amount for a tile of a brush of size above 0: `amount` in the middle, less on the rings
        // further out the steeper the slope. Rings are counted over the whole brush, so the map's edge
        // does not move them.
        std::uint8_t gradedAmount(BrushArea area, sim::TilePos centre, sim::TilePos tile, std::int32_t amount,
                                  std::int32_t slope) {
            const std::int32_t side = std::clamp(area.size, 1, kMaxBrushSize);
            const std::int32_t offset = side % 2 == 0 ? 1 : 0;
            // From the middle of the area to the tile's, in half tiles, as brushTiles() measures it.
            const std::int32_t u = std::abs(2 * (tile.x - centre.x) + offset);
            const std::int32_t v = std::abs(2 * (tile.y - centre.y) + offset);
            const std::int32_t distance =
                area.shape == Shape::Square
                    ? std::max(u, v)
                    : static_cast<std::int32_t>(core::isqrt(static_cast<std::uint64_t>(u * u + v * v)));
            const std::int32_t ring = (distance - offset) / 2;
            const std::int32_t rings = (side - 1) / 2 + 1;
            // Bands of equal width from `amount` to 1; a brush with fewer rings than that steps by 1.
            const std::int32_t steepest = ring * amount / std::max(rings, amount);
            const std::int32_t most = kMaxDepositSlope;
            const std::int32_t fall = (2 * steepest * std::clamp(slope, 0, most) + most) / (2 * most);
            return static_cast<std::uint8_t>(amount - fall);
        }

        data::DepositResource resourceOf(sim::TerrainKind kind) {
            switch (kind) {
            case sim::TerrainKind::Coal:
                return data::DepositResource::Coal;
            case sim::TerrainKind::Iron:
            case sim::TerrainKind::IronMount:
                return data::DepositResource::Iron;
            case sim::TerrainKind::Gold:
            case sim::TerrainKind::GoldMount:
                return data::DepositResource::Gold;
            default:
                return data::DepositResource::Stone;
            }
        }

        // Makes the deposit of a tile whose corners are all `kind` agree with it, unless a house stands
        // there. A map object stays, with the ore under it. `amount` is what the tile gets and `full` what
        // the brush lays in its middle: only that overwrites ore downwards, so that the rim of a brush
        // dragged beside a rich vein does not cut into it.
        void settleDeposit(Stroke& stroke, const sim::World& display, const KindBrush& brush,
                           sim::TilePos pos, std::uint8_t amount, std::uint8_t full) {
            const sim::Terrain& terrain = stroke.data().map.terrain;
            const sim::TerrainKind kind = brush.kind;
            if (!terrain.containsTile(pos.x, pos.y) || !maskAllowsTile(stroke, brush, pos) ||
                !display.houseAt(pos).empty() || terrain.kindAt(pos.x, pos.y) != kind ||
                terrain.kindAt(pos.x + 1, pos.y) != kind || terrain.kindAt(pos.x, pos.y + 1) != kind ||
                terrain.kindAt(pos.x + 1, pos.y + 1) != kind) {
                return;
            }
            TileState state = stroke.tile(pos.x, pos.y);
            const auto deposit = sim::decodeDeposit(state.deposit);
            std::uint8_t laid = state.deposit;
            if (isOre(kind)) {
                if (amount < full && deposit && !deposit->exhausted &&
                    deposit->resource == resourceOf(kind) && deposit->stage >= amount) {
                    return;
                }
                laid = sim::encodeDeposit({resourceOf(kind), amount, false});
            } else if (deposit &&
                       (kind == sim::TerrainKind::IronMount || kind == sim::TerrainKind::GoldMount)) {
                // Exhausted rather than removed: the tile shows that its ore is worked out.
                laid = sim::encodeDeposit({resourceOf(kind), 0, true});
            }
            if (laid == state.deposit) {
                return; // an unchanged tile keeps its saved picture
            }
            state.deposit = laid;
            forgetLook(state);
            stroke.setTile(pos.x, pos.y, state);
        }

    }

    bool maskAllowsTile(const Stroke& stroke, const KindBrush& brush, sim::TilePos tile) {
        if (!brush.mask) {
            return true;
        }
        for (std::int32_t dy = 0; dy <= 1; ++dy) {
            for (std::int32_t dx = 0; dx <= 1; ++dx) {
                if (stroke.kindBefore(tile.x + dx, tile.y + dy) != *brush.mask) {
                    return false;
                }
            }
        }
        return true;
    }

    std::vector<sim::TilePos> brushVertices(const sim::TerrainView& terrain, BrushArea area,
                                            sim::TilePos centre) {
        std::vector<sim::TilePos> vertices;
        if (area.size <= 0) {
            if (centre.x >= 0 && centre.x <= terrain.width && centre.y >= 0 && centre.y <= terrain.height) {
                vertices.push_back(centre);
            }
            return vertices;
        }
        for (const sim::TilePos tile : brushTiles(terrain, area, centre)) {
            for (std::int32_t dy = 0; dy <= 1; ++dy) {
                for (std::int32_t dx = 0; dx <= 1; ++dx) {
                    vertices.push_back({tile.x + dx, tile.y + dy});
                }
            }
        }
        const auto rowMajor = [](sim::TilePos a, sim::TilePos b) {
            return a.y != b.y ? a.y < b.y : a.x < b.x;
        };
        std::ranges::sort(vertices, rowMajor);
        const auto repeated = std::ranges::unique(vertices);
        vertices.erase(repeated.begin(), repeated.end());
        return vertices;
    }

    void paintKind(Stroke& stroke, const sim::World& display, const KindBrush& brush, BrushArea area,
                   sim::TilePos centre) {
        const std::vector<sim::TilePos> vertices =
            brushVertices(stroke.data().map.terrain.view(), area, centre);
        for (const sim::TilePos vertex : vertices) {
            paintVertex(stroke, brush, vertex);
        }
        // Only once every vertex has its new kind, which decides whose style a tile takes.
        for (const sim::TilePos vertex : vertices) {
            applyStyle(stroke, brush, vertex);
        }
        const std::uint8_t full = std::clamp(brush.amount, kMinDepositAmount, kMaxDepositAmount);
        if (area.size > 0) {
            for (const sim::TilePos tile : brushTiles(stroke.data().map.terrain.view(), area, centre)) {
                settleDeposit(stroke, display, brush, tile,
                              gradedAmount(area, centre, tile, full, brush.slope), full);
            }
            scatterPainted(stroke, display, brush, area, centre);
            return;
        }
        // One vertex covers no tile; it may complete any of the four around it.
        for (std::int32_t y = centre.y - 1; y <= centre.y; ++y) {
            for (std::int32_t x = centre.x - 1; x <= centre.x; ++x) {
                settleDeposit(stroke, display, brush, {x, y}, full, full);
            }
        }
    }

}
