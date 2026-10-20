#pragma once

#include <kr/core/fixed.hpp>
#include <kr/data/unit_dat.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/render/sprite_renderer.hpp>
#include <kr/render/world_sprite_layer.hpp>
#include <kr/sim/direction.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/unit.hpp>
#include <kr/sim/world.hpp>

#include <cstdint>
#include <functional>
#include <span>
#include <vector>

namespace kr::game {

    // The world's units, group flags, animals and houses as KaM Remake adds them to its render list
    // (ADR-0008 pkt 5, docs/research/kam-remake/unit-render.md §1-§6), ready for render::WorldSpriteLayer.

    // Whether the viewing player sees a tile. The fog of war filter plugs in here (roadmap, "Kierunki
    // produktu"); entities carry no visibility flags. Empty: everything is visible.
    using TileVisibility = std::function<bool(sim::TilePos)>;

    // The Units archive of the world sprite layer.
    struct UnitSpriteArchive {
        std::span<const render::SpriteGeometry> sprites; // WorldSpriteLayer::geometry(WorldArchive::Units)
        std::uint32_t archiveBase = 0;                   // WorldSpriteLayer::archiveBase(WorldArchive::Units)
    };

    // A run of WorldDrawList::sprites or WorldDrawList::houses, handed to the layer in one call.
    struct WorldDrawBatch {
        enum class Kind : std::uint8_t { Sprites, Houses };

        Kind kind = Kind::Sprites;
        std::uint32_t begin = 0;
        std::uint32_t end = 0;

        friend bool operator==(const WorldDrawBatch&, const WorldDrawBatch&) = default;
    };

    // One frame's draw list. Reused between frames, so building it again allocates nothing once it has
    // grown.
    struct WorldDrawList {
        std::vector<render::SpriteInstance> sprites; // units and flags, global slots, unsorted
        std::vector<render::HouseDrawItem> houses;
        // KaM Remake's order of addition, which decides ties of the one stable sort: per player 0..n-1 its
        // units (pool slot order), flags (group slot order) and houses (slot order); animals last.
        std::vector<WorldDrawBatch> batches;
        std::vector<std::uint64_t> scratch; // owner << 32 | slot, reused by buildWorldDrawList
    };

    // Rebuilds `out` from `world` after its last tick. Units are drawn from the snapshot, moved `alpha`
    // (0..1) of the way from previous to current where the snapshot allows it; animStep, direction and the
    // action always come from current. `unitDat` holds the animation loops of every type's datRecord.
    //
    // Unit: frame Step[animStep mod Count] of its action (fish: the action of its fishCount stage) and
    // direction, anchored at the feet (tile x + 0.5, y + 0.6) lifted by the bilinear terrain height there;
    // sort key at the bottom of the action's still frame, without the lift. Team colour owner + 1, none
    // for animals (sim::kNatureOwner). Group flag: WalkArm of the bearer (members[0]) at frame
    // Group::flagFrame(tick), placed with the flag offsets of the bearer's group type; its key is the
    // bearer's minus 0.01 tile for SE, S, SW, W (behind the bearer) and plus 0.01 otherwise. Steps of -1,
    // empty loops and empty sprites draw nothing. Units, flags (by their bearer) and houses on tiles
    // `visible` rejects are left out.
    void buildWorldDrawList(const sim::World& world, const data::UnitDatFile& unitDat,
                            const UnitSpriteArchive& archive, core::Fixed alpha,
                            const TileVisibility& visible, WorldDrawList& out);

    // Adds `list` to `layer` (render::WorldSpriteLayer or a test double) between its beginFrame and
    // finishFrame, batch by batch.
    template <class Layer> void addWorldDrawList(const WorldDrawList& list, Layer& layer) {
        for (const WorldDrawBatch& batch : list.batches) {
            const std::size_t count = batch.end - batch.begin;
            if (batch.kind == WorldDrawBatch::Kind::Sprites) {
                layer.addSprites(
                    std::span<const render::SpriteInstance>(list.sprites).subspan(batch.begin, count));
            } else {
                layer.addHouses(
                    std::span<const render::HouseDrawItem>(list.houses).subspan(batch.begin, count));
            }
        }
    }

    // The animation a unit of `type` shows for `action`: the stage of its fishCount for the fish type
    // (key "fish"), `action` for every other type.
    [[nodiscard]] data::UnitAction drawnAction(const data::UnitTypeTable& types, sim::UnitType type,
                                               data::UnitAction action, std::uint8_t fishCount);

    // Screen y in sprite pixels of the point (x5, y5), given in 1/kSortKeyScale sprite pixels from map
    // vertex (0, 0): y5 / 5 minus the terrain lift there (the bilinear mix of the four corner heights of the
    // tile holding the point, clamped to the map), rounded half up, like KaM Remake's RenderFlatToHeight and
    // RoundToTilePixel.
    [[nodiscard]] std::int32_t liftedPixelY(const sim::TerrainView& view, std::int32_t x5, std::int32_t y5);

}
