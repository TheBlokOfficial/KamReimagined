#include "brush_objects.hpp"

#include "brush_height.hpp"
#include "brush_kind.hpp"

#include <kr/core/random.hpp>
#include <kr/mapdoc/brush.hpp>
#include <kr/sim/passability.hpp>

#include <algorithm>
#include <array>
#include <optional>
#include <span>
#include <type_traits>

namespace kr::mapdoc {

    namespace {

        bool roadAt(const sim::Terrain& terrain, std::int32_t x, std::int32_t y) {
            const sim::TileOverlay overlay = terrain.overlayAt(x, y);
            return overlay == sim::TileOverlay::Dig4 || overlay == sim::TileOverlay::Road;
        }

        // The objects of one species, youngest first.
        struct Stages {
            std::array<std::uint8_t, 4> objects{};
            std::size_t count = 1;

            // A species with fewer stages gives its oldest one.
            [[nodiscard]] std::uint8_t at(TreeStage stage) const {
                const std::size_t index =
                    stage == TreeStage::Full ? count - 1 : static_cast<std::size_t>(stage);
                return objects[std::min(index, count - 1)];
            }
        };

        Stages stagesOf(const sim::TreeRules& trees, std::uint8_t sapling) {
            Stages stages{.objects = {sapling}};
            for (int age = trees.plantAge() + 1; age <= trees.fullAge(); ++age) {
                const std::uint8_t last = stages.objects[stages.count - 1];
                const std::uint8_t object = trees.grownObject(last, static_cast<std::uint8_t>(age));
                if (object != last && stages.count < stages.objects.size()) {
                    stages.objects[stages.count++] = object;
                }
            }
            return stages;
        }

        // The object of a tree at `stage` for `pos`, or kNoObject where no tree may stand. Without `picked`,
        // the species suits the ground, and ground that suits none takes no tree.
        std::uint8_t treeFor(const Stroke& stroke, const sim::World& display, sim::TilePos pos,
                             TreeStage stage, std::optional<std::uint8_t> picked,
                             core::RandomStream& random) {
            if (!treeFits(stroke, display, pos)) {
                return sim::Terrain::kNoObject;
            }
            const sim::Terrain& terrain = stroke.data().map.terrain;
            const sim::TreeRules& trees = stroke.rules().sim.treeRules;
            const auto [x, y] = pos;
            if (!picked) {
                const sim::TreeType type =
                    trees.treeTypeOf({static_cast<std::uint8_t>(terrain.kindAt(x, y)),
                                      static_cast<std::uint8_t>(terrain.kindAt(x + 1, y)),
                                      static_cast<std::uint8_t>(terrain.kindAt(x + 1, y + 1)),
                                      static_cast<std::uint8_t>(terrain.kindAt(x, y + 1))});
                if (type == sim::kNoTreeType) {
                    return sim::Terrain::kNoObject;
                }
                picked = trees.pickSapling(type, random);
            }
            const Stages stages = stagesOf(trees, *picked);
            if (stage == TreeStage::Mixed) {
                return stages.objects[random.below(static_cast<std::uint32_t>(stages.count))];
            }
            return stages.at(stage);
        }

        void setObject(Stroke& stroke, sim::TilePos pos, std::uint8_t object) {
            stroke.setObject(pos.x, pos.y, object);
        }

        // Whether `object` may be put on `pos` of a tile that has no house: a blocking one would trap a
        // unit or close a road.
        bool mayStand(const Stroke& stroke, const sim::World& display, sim::TilePos pos,
                      std::uint8_t object) {
            const sim::PassabilityRules& rules = display.passabilityRules();
            return !(rules.allBlocked(object) || rules.diagonalBlocked(object)) ||
                   (display.unitAt(pos).empty() && !roadAt(stroke.data().map.terrain, pos.x, pos.y));
        }

        // Whether a scattered object may take the tile: nothing on it that it would cover or bury.
        bool bare(const Stroke& stroke, const sim::World& display, sim::TilePos pos) {
            const TileState state = stroke.tile(pos.x, pos.y);
            return state.object == sim::Terrain::kNoObject && state.deposit == sim::kDepositNone &&
                   stroke.data().map.terrain.overlayAt(pos.x, pos.y) == sim::TileOverlay::None &&
                   display.houseAt(pos).empty();
        }

        // One of the placeable ids of `objects`, each entry equally likely; kNoObject when there is none.
        std::uint8_t drawObject(const Stroke& stroke, std::span<const std::uint8_t> objects,
                                core::RandomStream& random) {
            const data::MapElements& elements = stroke.rules().sim.mapElements;
            const auto placeable = [&](std::uint8_t id) { return data::isPlaceableObject(elements, id); };
            const auto count = static_cast<std::uint32_t>(std::ranges::count_if(objects, placeable));
            if (count == 0) {
                return sim::Terrain::kNoObject;
            }
            std::uint32_t left = random.below(count);
            for (const std::uint8_t id : objects) {
                if (placeable(id) && left-- == 0) {
                    return id;
                }
            }
            return sim::Terrain::kNoObject;
        }

        bool groundSuits(const Stroke& stroke, const sim::World& display, const ScatterBrush& brush,
                         sim::TilePos pos) {
            const sim::Terrain& terrain = stroke.data().map.terrain;
            if (brush.ground == data::ObjectGround::Kinds) {
                const auto kind = static_cast<std::uint8_t>(terrain.kindAt(pos.x, pos.y));
                return std::ranges::find(brush.kinds, kind) != brush.kinds.end();
            }
            const sim::TileSurroundings surroundings =
                sim::tileSurroundings(terrain, pos.x, pos.y, sim::HeightScale::Terrain);
            const sim::PassabilityRules& rules = display.passabilityRules();
            if (brush.ground == data::ObjectGround::Roadable) {
                return sim::tileRoadable(surroundings, rules);
            }
            return (sim::computePassability(surroundings, rules) &
                    sim::passabilityBit(sim::Passability::Walk)) != 0;
        }

        // Whether a picked object is strewn on `pos`: walkable ground, or ground it is part of the mix of,
        // which lets water plants onto water.
        bool groundSuitsPicked(const Stroke& stroke, const sim::World& display, const ScatterBrush& brush,
                               sim::TilePos pos) {
            const sim::Terrain& terrain = stroke.data().map.terrain;
            if (brush.mixed != nullptr) {
                const auto kind = static_cast<std::uint8_t>(terrain.kindAt(pos.x, pos.y));
                const std::vector<std::uint8_t>& mix = brush.mixed->byKind[kind];
                if (std::ranges::find(mix, *brush.object) != mix.end()) {
                    return true;
                }
            }
            const sim::TileSurroundings surroundings =
                sim::tileSurroundings(terrain, pos.x, pos.y, sim::HeightScale::Terrain);
            return (sim::computePassability(surroundings, display.passabilityRules()) &
                    sim::passabilityBit(sim::Passability::Walk)) != 0;
        }

        // `single`: the brush is one tile wide, so what was picked goes there whatever the density.
        void paintTile(Stroke& stroke, const sim::World& display, const ScatterBrush& brush, sim::TilePos pos,
                       bool erase, bool single) {
            if (erase) {
                setObject(stroke, pos, sim::Terrain::kNoObject);
                return;
            }
            const sim::Terrain& terrain = stroke.data().map.terrain;
            core::RandomStream random(
                {.seed = brush.seed, .subject = static_cast<std::uint32_t>(terrain.tileIndex(pos.x, pos.y))});
            const bool certain = single && brush.object;
            if ((random.below(100) >= brush.densityPercent && !certain) || !bare(stroke, display, pos)) {
                return;
            }
            std::uint8_t object = sim::Terrain::kNoObject;
            if (brush.object) {
                if (certain || groundSuitsPicked(stroke, display, brush, pos)) {
                    object = *brush.object;
                }
            } else if (brush.mixed != nullptr) {
                object = drawObject(
                    stroke, brush.mixed->byKind[static_cast<std::uint8_t>(terrain.kindAt(pos.x, pos.y))],
                    random);
            } else if (groundSuits(stroke, display, brush, pos)) {
                object = drawObject(stroke, brush.objects, random);
            }
            if (object != sim::Terrain::kNoObject && mayStand(stroke, display, pos, object)) {
                setObject(stroke, pos, object);
            }
        }

        void paintTile(Stroke& stroke, const sim::World& display, const TreeBrush& brush, sim::TilePos pos,
                       bool erase, bool single) {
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
            if (random.below(100) >= brush.densityPercent && !(single && brush.sapling)) {
                return;
            }
            const std::uint8_t object = treeFor(stroke, display, pos, brush.stage, brush.sapling, random);
            if (object != sim::Terrain::kNoObject) {
                setObject(stroke, pos, object);
            }
        }

        void paintTile(Stroke& stroke, const sim::World& display, const ObjectBrush& brush, sim::TilePos pos,
                       bool erase, bool /*single*/) {
            const std::uint8_t object = erase ? sim::Terrain::kNoObject : brush.object;
            if (object != sim::Terrain::kNoObject &&
                (!display.houseAt(pos).empty() || !mayStand(stroke, display, pos, object))) {
                return;
            }
            setObject(stroke, pos, object);
        }

    }

    std::uint8_t treeStageObject(const sim::TreeRules& trees, std::uint8_t sapling, TreeStage stage) {
        return stagesOf(trees, sapling).at(stage);
    }

    bool treeFits(const Stroke& stroke, const sim::World& display, sim::TilePos pos) {
        const sim::Terrain& terrain = stroke.data().map.terrain;
        const sim::TreeRules& trees = stroke.rules().sim.treeRules;
        const auto [x, y] = pos;
        const TileState state = stroke.tile(x, y);
        if (state.object != sim::Terrain::kNoObject || terrain.overlayAt(x, y) != sim::TileOverlay::None ||
            state.deposit != sim::kDepositNone || !display.houseAt(pos).empty() ||
            !display.unitAt(pos).empty()) {
            return false;
        }
        for (std::int32_t dy = -1; dy <= 1; ++dy) {
            for (std::int32_t dx = -1; dx <= 1; ++dx) {
                const std::int32_t nx = x + dx;
                const std::int32_t ny = y + dy;
                if (!terrain.containsTile(nx, ny)) {
                    continue;
                }
                if ((dx != 0 || dy != 0) && trees.dontPlantNear(terrain.objectAt(nx, ny))) {
                    return false;
                }
                // A tree here would block a road or a house entrance to the west or north.
                if (dx <= 0 && dy <= 0 &&
                    (roadAt(terrain, nx, ny) || display.terrain().lockAt(nx, ny) != sim::TileLock::None)) {
                    return false;
                }
            }
        }
        const sim::TileSurroundings surroundings =
            sim::tileSurroundings(terrain, x, y, sim::HeightScale::Terrain);
        const sim::PassabilityRules& rules = display.passabilityRules();
        const sim::PassabilityMask walk = sim::passabilityBit(sim::Passability::Walk);
        return (sim::computePassability(surroundings, rules) & walk) != 0 &&
               sim::tileIsSoil(surroundings, rules);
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
                    paintHeight(stroke, which, area, centre, elapsedMs, erase);
                } else {
                    const std::vector<sim::TilePos> tiles =
                        brushTiles(stroke.data().map.terrain.view(), area, centre);
                    if constexpr (requires { which.replace; }) {
                        // All cleared before anything is placed, so what a tile gets does not depend on
                        // what the sample replaces and a repeated sample changes nothing.
                        if (which.replace && !erase) {
                            for (const sim::TilePos pos : tiles) {
                                if (!display.fieldAt(pos)) {
                                    setObject(stroke, pos, sim::Terrain::kNoObject);
                                }
                            }
                        }
                    }
                    for (const sim::TilePos pos : tiles) {
                        // A field's object belongs to its growth stage.
                        if (!display.fieldAt(pos)) {
                            paintTile(stroke, display, which, pos, erase, area.size <= 1);
                        }
                    }
                }
            },
            brush);
    }

    void scatterPainted(Stroke& stroke, const sim::World& display, const KindBrush& brush, BrushArea area,
                        sim::TilePos centre) {
        if (!brush.scatter || brush.scatter->groups == nullptr) {
            return;
        }
        const KindScatter& scatter = *brush.scatter;
        const std::span<const std::uint8_t> mix =
            scatter.groups->byKind[static_cast<std::uint8_t>(brush.kind)];
        const sim::Terrain& terrain = stroke.data().map.terrain;
        for (const sim::TilePos pos : brushTiles(terrain.view(), area, centre)) {
            const auto [x, y] = pos;
            if (terrain.kindAt(x, y) != brush.kind || terrain.kindAt(x + 1, y) != brush.kind ||
                terrain.kindAt(x, y + 1) != brush.kind || terrain.kindAt(x + 1, y + 1) != brush.kind ||
                !maskAllowsTile(stroke, brush, pos) || display.fieldAt(pos) || !bare(stroke, display, pos)) {
                continue;
            }
            core::RandomStream random(
                {.seed = scatter.seed, .subject = static_cast<std::uint32_t>(terrain.tileIndex(x, y))});
            if (random.below(100) < scatter.densityPercent) {
                const std::uint8_t object = drawObject(stroke, mix, random);
                if (object != sim::Terrain::kNoObject) {
                    if (mayStand(stroke, display, pos, object)) {
                        setObject(stroke, pos, object);
                    }
                    continue;
                }
            }
            if (random.below(100) < scatter.densityPercent) {
                const std::uint8_t tree =
                    treeFor(stroke, display, pos, scatter.stage, scatter.sapling, random);
                if (tree != sim::Terrain::kNoObject) {
                    setObject(stroke, pos, tree);
                }
            }
        }
    }

    std::vector<std::uint8_t> mixedObjects(const data::ObjectGroups& groups,
                                           const data::MapElements& elements, const sim::TreeRules& trees) {
        std::vector<std::uint8_t> mixed;
        for (std::size_t i = 0; i < elements.size(); ++i) {
            const auto id = static_cast<std::uint8_t>(i);
            const bool grouped = std::ranges::any_of(groups.groups, [id](const data::ObjectGroup& group) {
                return std::ranges::find(group.objects, id) != group.objects.end();
            });
            const bool marker = std::ranges::find(groups.markers, id) != groups.markers.end();
            if (!grouped && !marker && data::isPlaceableObject(elements, id) && trees.startAge(id) == 0 &&
                !trees.isStump(id)) {
                mixed.push_back(id);
            }
        }
        return mixed;
    }

    void previewPaint(EditorDocument& document, const sim::World& display, const KindBrush& brush,
                      BrushArea area, sim::TilePos centre,
                      const std::function<void(const sim::TerrainView&, const sim::TerrainDirty&,
                                               std::span<const std::uint8_t> styles)>& show) {
        Stroke& stroke = document.beginStroke();
        paint(stroke, display, brush, area, centre, 0, false);
        const Change change = stroke.takeChange();
        show(document.data().map.terrain.view(), change.terrain, document.data().map.look.styles);
        static_cast<void>(document.cancelStroke());
    }

}
