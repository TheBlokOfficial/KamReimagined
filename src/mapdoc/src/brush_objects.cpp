#include "brush_height.hpp"
#include "brush_kind.hpp"

#include <kr/core/random.hpp>
#include <kr/mapdoc/brush.hpp>
#include <kr/sim/passability.hpp>

#include <algorithm>
#include <array>
#include <type_traits>

namespace kr::mapdoc {

    namespace {

        bool roadAt(const sim::Terrain& terrain, std::int32_t x, std::int32_t y) {
            const sim::TileOverlay overlay = terrain.overlayAt(x, y);
            return overlay == sim::TileOverlay::Dig4 || overlay == sim::TileOverlay::Road;
        }

        // The object of a full-grown tree for `pos`, or kNoObject where no tree may stand.
        std::uint8_t treeFor(const Stroke& stroke, const sim::World& display, sim::TilePos pos,
                             core::RandomStream& random) {
            const sim::Terrain& terrain = stroke.data().map.terrain;
            const sim::TreeRules& trees = stroke.rules().sim.treeRules;
            const auto [x, y] = pos;
            const TileState state = stroke.tile(x, y);
            if (state.object != sim::Terrain::kNoObject ||
                terrain.overlayAt(x, y) != sim::TileOverlay::None || state.deposit != sim::kDepositNone ||
                !display.houseAt(pos).empty() || !display.unitAt(pos).empty()) {
                return sim::Terrain::kNoObject;
            }
            for (std::int32_t dy = -1; dy <= 1; ++dy) {
                for (std::int32_t dx = -1; dx <= 1; ++dx) {
                    const std::int32_t nx = x + dx;
                    const std::int32_t ny = y + dy;
                    if (!terrain.containsTile(nx, ny)) {
                        continue;
                    }
                    if ((dx != 0 || dy != 0) && trees.dontPlantNear(terrain.objectAt(nx, ny))) {
                        return sim::Terrain::kNoObject;
                    }
                    // A tree here would block a road or a house entrance to the west or north.
                    if (dx <= 0 && dy <= 0 &&
                        (roadAt(terrain, nx, ny) ||
                         display.terrain().lockAt(nx, ny) != sim::TileLock::None)) {
                        return sim::Terrain::kNoObject;
                    }
                }
            }
            const sim::TileSurroundings surroundings =
                sim::tileSurroundings(terrain, x, y, sim::HeightScale::Terrain);
            const sim::PassabilityRules& rules = display.passabilityRules();
            const sim::PassabilityMask walk = sim::passabilityBit(sim::Passability::Walk);
            if ((sim::computePassability(surroundings, rules) & walk) == 0 ||
                !sim::tileIsSoil(surroundings, rules)) {
                return sim::Terrain::kNoObject;
            }
            const sim::TreeType type =
                trees.treeTypeOf({static_cast<std::uint8_t>(terrain.kindAt(x, y)),
                                  static_cast<std::uint8_t>(terrain.kindAt(x + 1, y)),
                                  static_cast<std::uint8_t>(terrain.kindAt(x + 1, y + 1)),
                                  static_cast<std::uint8_t>(terrain.kindAt(x, y + 1))});
            if (type == sim::kNoTreeType) {
                return sim::Terrain::kNoObject;
            }
            std::uint8_t object = trees.pickSapling(type, random);
            for (int age = trees.plantAge() + 1; age <= trees.fullAge(); ++age) {
                object = trees.grownObject(object, static_cast<std::uint8_t>(age));
            }
            return object;
        }

        void setObject(Stroke& stroke, sim::TilePos pos, std::uint8_t object) {
            TileState state = stroke.tile(pos.x, pos.y);
            state.object = object;
            stroke.setTile(pos.x, pos.y, state);
        }

        void paintTile(Stroke& stroke, const sim::World& display, const TreeBrush& brush, sim::TilePos pos,
                       bool erase) {
            const sim::Terrain& terrain = stroke.data().map.terrain;
            if (erase) {
                const sim::TreeRules& trees = stroke.rules().sim.treeRules;
                const std::uint8_t object = terrain.objectAt(pos.x, pos.y);
                if (trees.startAge(object) != 0 || trees.isStump(object)) {
                    setObject(stroke, pos, sim::Terrain::kNoObject);
                }
                return;
            }
            core::RandomStream random(
                {.seed = brush.seed, .subject = static_cast<std::uint32_t>(terrain.tileIndex(pos.x, pos.y))});
            if (random.below(100) >= brush.densityPercent) {
                return;
            }
            const std::uint8_t object = treeFor(stroke, display, pos, random);
            if (object != sim::Terrain::kNoObject) {
                setObject(stroke, pos, object);
            }
        }

        void paintTile(Stroke& stroke, const sim::World& display, const ObjectBrush& brush, sim::TilePos pos,
                       bool erase) {
            const std::uint8_t object = erase ? sim::Terrain::kNoObject : brush.object;
            if (object != sim::Terrain::kNoObject) {
                if (!display.houseAt(pos).empty()) {
                    return;
                }
                const sim::PassabilityRules& rules = display.passabilityRules();
                if ((rules.allBlocked(object) || rules.diagonalBlocked(object)) &&
                    (!display.unitAt(pos).empty() || roadAt(stroke.data().map.terrain, pos.x, pos.y))) {
                    return;
                }
            }
            setObject(stroke, pos, object);
        }

    }

    std::vector<sim::TilePos> brushTiles(const sim::TerrainView& terrain, BrushArea area,
                                         sim::TilePos centre) {
        const std::int32_t side = std::clamp(area.size, 1, kMaxBrushSize);
        const std::int32_t before = side / 2;
        // The middle of an even side is a vertex, so the middles of its tiles lie half a tile off it.
        const std::int32_t offset = side % 2 == 0 ? 1 : 0;
        std::vector<sim::TilePos> tiles;
        for (std::int32_t dy = -before; dy < side - before; ++dy) {
            for (std::int32_t dx = -before; dx < side - before; ++dx) {
                const std::int32_t x = centre.x + dx;
                const std::int32_t y = centre.y + dy;
                // From the middle of the area to the tile's, in half tiles, to stay in integers.
                const std::int32_t u = 2 * dx + offset;
                const std::int32_t v = 2 * dy + offset;
                if ((area.shape == Shape::Circle && u * u + v * v >= side * side) || x < 0 || y < 0 ||
                    x >= terrain.width || y >= terrain.height) {
                    continue;
                }
                tiles.push_back({x, y});
            }
        }
        return tiles;
    }

    void paint(Stroke& stroke, const sim::World& display, const Brush& brush, BrushArea area,
               sim::TilePos centre, std::int32_t elapsedMs, bool erase) {
        std::visit(
            [&](const auto& which) {
                if constexpr (std::is_same_v<std::decay_t<decltype(which)>, KindBrush>) {
                    if (!erase) {
                        paintKind(stroke, display, which, area, centre);
                    }
                } else if constexpr (std::is_same_v<std::decay_t<decltype(which)>, HeightBrush>) {
                    paintHeight(stroke, display, which, area, centre, elapsedMs, erase);
                } else {
                    for (const sim::TilePos pos :
                         brushTiles(stroke.data().map.terrain.view(), area, centre)) {
                        // A field's object belongs to its growth stage.
                        if (!display.fieldAt(pos)) {
                            paintTile(stroke, display, which, pos, erase);
                        }
                    }
                }
            },
            brush);
    }

    void previewPaint(EditorDocument& document, const sim::World& display, const KindBrush& brush,
                      BrushArea area, sim::TilePos centre,
                      const std::function<void(const sim::TerrainView&, const sim::TerrainDirty&)>& show) {
        Stroke& stroke = document.beginStroke();
        paint(stroke, display, brush, area, centre, 0, false);
        const Change change = stroke.takeChange();
        show(document.data().map.terrain.view(), change.terrain);
        static_cast<void>(document.cancelStroke());
    }

}
