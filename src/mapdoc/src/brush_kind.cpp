#include "brush_kind.hpp"

#include "brush_objects.hpp"

#include <kr/core/isqrt.hpp>
#include <kr/sim/passability.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdlib>

namespace kr::mapdoc {

    namespace {

        // Whether writing `kind` at `vertex` takes from the road or field on `tile` the ground it needs.
        // Something that already stands on wrong ground does not hold the brush back.
        bool spoils(const sim::Terrain& terrain, const sim::World& display, sim::TilePos tile,
                    sim::TilePos vertex, sim::TerrainKind kind) {
            const sim::TileOverlay overlay = terrain.overlayAt(tile.x, tile.y);
            const bool road = overlay == sim::TileOverlay::Dig4 || overlay == sim::TileOverlay::Road;
            if (!road && !display.fieldAt(tile)) {
                return false;
            }
            const auto fits = road ? sim::tileRoadable : sim::tileIsSoil;
            const sim::PassabilityRules& rules = display.passabilityRules();
            sim::TileSurroundings ground =
                sim::tileSurroundings(terrain, tile.x, tile.y, sim::HeightScale::Terrain);
            if (!fits(ground, rules)) {
                return false;
            }
            // Corners go clockwise from the top left.
            const std::int32_t dx = vertex.x - tile.x;
            const std::int32_t dy = vertex.y - tile.y;
            ground.cornerKinds[static_cast<std::size_t>(dy == 0 ? dx : 3 - dx)] =
                static_cast<std::uint8_t>(kind);
            ground.base.reset(); // a kind write clears the base override
            return !fits(ground, rules);
        }

        bool mayWrite(const sim::Terrain& terrain, const sim::World& display, sim::TilePos vertex,
                      sim::TerrainKind kind) {
            for (std::int32_t y = vertex.y - 1; y <= vertex.y; ++y) {
                for (std::int32_t x = vertex.x - 1; x <= vertex.x; ++x) {
                    if (terrain.containsTile(x, y) && (!display.houseAt({x, y}).empty() ||
                                                       spoils(terrain, display, {x, y}, vertex, kind))) {
                        return false;
                    }
                }
            }
            return true;
        }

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

        void removeDeposits(Stroke& stroke, sim::TilePos vertex, sim::TerrainKind kind) {
            const sim::Terrain& terrain = stroke.data().map.terrain;
            for (std::int32_t y = vertex.y - 1; y <= vertex.y; ++y) {
                for (std::int32_t x = vertex.x - 1; x <= vertex.x; ++x) {
                    if (!terrain.containsTile(x, y)) {
                        continue;
                    }
                    TileState state = stroke.tile(x, y);
                    const auto deposit = sim::decodeDeposit(state.deposit);
                    if (deposit && !isGroundOf(kind, deposit->resource)) {
                        state.deposit = sim::kDepositNone;
                        forgetLook(state);
                        stroke.setTile(x, y, state);
                    }
                }
            }
        }

        void paintVertex(Stroke& stroke, const sim::World& display, sim::TilePos vertex,
                         sim::TerrainKind kind) {
            const sim::Terrain& terrain = stroke.data().map.terrain;
            if (!mayWrite(terrain, display, vertex, kind)) {
                return;
            }
            const sim::TerrainKind before = terrain.kindAt(vertex.x, vertex.y);
            stroke.setKind(vertex.x, vertex.y, kind);
            if (terrain.kindAt(vertex.x, vertex.y) != before) {
                removeDeposits(stroke, vertex, kind);
            }
        }

        // Whether painting the kind lays ore to mine; the bare gold and iron mountain kinds hold none.
        bool isOre(sim::TerrainKind kind) {
            return kind == sim::TerrainKind::Stone || kind == sim::TerrainKind::Coal ||
                   kind == sim::TerrainKind::Iron || kind == sim::TerrainKind::Gold;
        }

        // The amount for a tile of a brush of size above 0: `amount` in the middle, less on the rings
        // further out. Rings are counted over the whole brush, so the map's edge does not move them.
        std::uint8_t gradedAmount(BrushArea area, sim::TilePos centre, sim::TilePos tile,
                                  std::int32_t amount) {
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
            return static_cast<std::uint8_t>(amount - ring * amount / std::max(rings, amount));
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
        void settleDeposit(Stroke& stroke, const sim::World& display, sim::TilePos pos, sim::TerrainKind kind,
                           std::uint8_t amount, std::uint8_t full) {
            const sim::Terrain& terrain = stroke.data().map.terrain;
            if (!terrain.containsTile(pos.x, pos.y) || !display.houseAt(pos).empty() ||
                terrain.kindAt(pos.x, pos.y) != kind || terrain.kindAt(pos.x + 1, pos.y) != kind ||
                terrain.kindAt(pos.x, pos.y + 1) != kind || terrain.kindAt(pos.x + 1, pos.y + 1) != kind) {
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
        for (const sim::TilePos vertex : brushVertices(stroke.data().map.terrain.view(), area, centre)) {
            paintVertex(stroke, display, vertex, brush.kind);
        }
        const std::uint8_t full = std::clamp(brush.amount, kMinDepositAmount, kMaxDepositAmount);
        if (area.size > 0) {
            for (const sim::TilePos tile : brushTiles(stroke.data().map.terrain.view(), area, centre)) {
                settleDeposit(stroke, display, tile, brush.kind, gradedAmount(area, centre, tile, full),
                              full);
            }
            scatterPainted(stroke, display, brush, area, centre);
            return;
        }
        // One vertex covers no tile; it may complete any of the four around it.
        for (std::int32_t y = centre.y - 1; y <= centre.y; ++y) {
            for (std::int32_t x = centre.x - 1; x <= centre.x; ++x) {
                settleDeposit(stroke, display, {x, y}, brush.kind, full, full);
            }
        }
    }

}
