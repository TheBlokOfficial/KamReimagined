#include "brush_kind.hpp"

#include <kr/core/random.hpp>
#include <kr/sim/passability.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <span>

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

        // The amounts a tile of painted ore can hold, each entry equally likely: the mix the original's
        // terrain brush lays, so a painted vein is mostly middling with a few rich and poor tiles. Empty
        // for a kind that is no ore to mine; the bare gold and iron mountain kinds hold none.
        std::span<const std::uint8_t> oreStages(sim::TerrainKind kind) {
            static constexpr std::array<std::uint8_t, 4> kStone{2, 3, 4, 5};
            static constexpr std::array<std::uint8_t, 11> kCoal{1, 2, 3, 3, 3, 4, 4, 4, 4, 5, 5};
            static constexpr std::array<std::uint8_t, 13> kIron{1, 2, 3, 3, 4, 4, 4, 4, 3, 3, 5, 5, 5};
            static constexpr std::array<std::uint8_t, 12> kGold{1, 2, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5};
            switch (kind) {
            case sim::TerrainKind::Stone:
                return kStone;
            case sim::TerrainKind::Coal:
                return kCoal;
            case sim::TerrainKind::Iron:
                return kIron;
            case sim::TerrainKind::Gold:
                return kGold;
            default:
                return {};
            }
        }

        data::DepositResource resourceOf(sim::TerrainKind kind) {
            switch (kind) {
            case sim::TerrainKind::Coal:
                return data::DepositResource::Coal;
            case sim::TerrainKind::Iron:
                return data::DepositResource::Iron;
            case sim::TerrainKind::Gold:
                return data::DepositResource::Gold;
            default:
                return data::DepositResource::Stone;
            }
        }

        // Gives the tile ore when all its corners are `kind` and nothing lies or stands on it. The amount
        // follows from the tile alone, so holding the brush changes nothing and a preview shows what a
        // click leaves.
        void layDeposit(Stroke& stroke, const sim::World& display, sim::TilePos pos, sim::TerrainKind kind,
                        std::span<const std::uint8_t> stages) {
            const sim::Terrain& terrain = stroke.data().map.terrain;
            if (!terrain.containsTile(pos.x, pos.y) || !display.houseAt(pos).empty() ||
                terrain.kindAt(pos.x, pos.y) != kind || terrain.kindAt(pos.x + 1, pos.y) != kind ||
                terrain.kindAt(pos.x, pos.y + 1) != kind || terrain.kindAt(pos.x + 1, pos.y + 1) != kind) {
                return;
            }
            TileState state = stroke.tile(pos.x, pos.y);
            if (state.deposit != sim::kDepositNone || state.object != sim::Terrain::kNoObject) {
                return;
            }
            core::RandomStream random(
                {.subject = static_cast<std::uint32_t>(terrain.tileIndex(pos.x, pos.y))});
            const std::uint8_t stage = stages[random.below(static_cast<std::uint32_t>(stages.size()))];
            state.deposit = sim::encodeDeposit({resourceOf(kind), stage, false});
            stroke.setTile(pos.x, pos.y, state);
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
        const std::span<const std::uint8_t> stages = oreStages(brush.kind);
        if (erase || stages.empty()) {
            return;
        }
        if (area.radius > 0) {
            for (const sim::TilePos tile : brushTiles(stroke.data().map.terrain.view(), area, centre)) {
                layDeposit(stroke, display, tile, brush.kind, stages);
            }
            return;
        }
        // One vertex covers no tile; it may complete any of the four around it.
        for (std::int32_t y = centre.y - 1; y <= centre.y; ++y) {
            for (std::int32_t x = centre.x - 1; x <= centre.x; ++x) {
                layDeposit(stroke, display, {x, y}, brush.kind, stages);
            }
        }
    }

}
