#include "brush_kind.hpp"

#include <kr/sim/passability.hpp>

#include <algorithm>
#include <cstddef>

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

        void eraseMountain(Stroke& stroke, const sim::World& display, sim::TilePos vertex) {
            const sim::Terrain& terrain = stroke.data().map.terrain;
            if (!isMountainKind(terrain.kindAt(vertex.x, vertex.y))) {
                return;
            }
            sim::TerrainKind ground = terrain.groundAt(vertex.x, vertex.y);
            std::uint8_t height = terrain.targetAt(vertex.x, vertex.y);
            // A converted map names no ground under most mountains and repeats the mountain there.
            if (isMountainKind(ground)) {
                ground = sim::TerrainKind::Dirt;
                height = terrain.heightAt(vertex.x, vertex.y);
            }
            if (!mayWrite(terrain, display, vertex, ground)) {
                return;
            }
            // The height first, because a kind that is no mountain takes it as its target.
            stroke.setHeight(vertex.x, vertex.y, height);
            paintVertex(stroke, display, vertex, ground);
        }

    }

    std::vector<sim::TilePos> brushVertices(const sim::TerrainView& terrain, BrushArea area,
                                            sim::TilePos centre) {
        std::vector<sim::TilePos> vertices;
        if (area.radius <= 0) {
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
                   sim::TilePos centre, bool erase) {
        for (const sim::TilePos vertex : brushVertices(stroke.data().map.terrain.view(), area, centre)) {
            if (erase) {
                eraseMountain(stroke, display, vertex);
            } else {
                paintVertex(stroke, display, vertex, brush.kind);
            }
        }
    }

}
