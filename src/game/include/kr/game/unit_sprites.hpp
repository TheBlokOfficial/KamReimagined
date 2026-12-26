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

#include <algorithm>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <vector>

namespace kr::game {

    // The world's units, group flags, animals and houses as KaM Remake adds them to its render list
    // (ADR-0008 pkt 5, docs/research/kam-remake/unit-render.md §1-§6), ready for render::WorldSpriteLayer.

    // KaM Remake draws a unit (a flag: its bearer) whose position lies in the view widened by 2 tiles.
    inline constexpr std::int32_t kUnitClipMargin = 2;

    // Which units, flags and houses a frame draws.
    struct WorldDrawFilter {
        // Units standing on these tiles, and the flags they bear, are drawn whole in red.
        std::span<const sim::TilePos> redTiles{};
        // Vertex heights (as TerrainView::heights, of the world's size) that lift the units and flags in
        // place of the world's; empty: the world's.
        std::span<const std::uint8_t> heights{};
        // Tiles whose units and flags (by their bearer) are drawn; houses are clipped by the layer itself.
        render::TileRect unitClip{0, 0, std::numeric_limits<std::int32_t>::max(),
                                  std::numeric_limits<std::int32_t>::max()};
        // Per tile (TerrainView::tileIndex), non-zero where the viewing player sees it; empty: everything is
        // visible. The fog of war plugs in here (ADR-0029), so entities carry no
        // visibility flags. Applies to units, flags and houses alike.
        std::span<const std::uint8_t> visibleTiles;
        // The viewing player, whose own houses are always drawn live, also on grey ground (fog-of-war.md,
        // Sight sources); empty: none.
        std::optional<std::uint8_t> ownHand;
        // The viewing player's last-seen records of other hands' houses (sim::FogState::seenHouses), drawn
        // where no vertex of the view extent (data::forEachViewVertex) is lit; a lit one draws the live
        // house.
        std::span<const sim::SeenHouse> seenHouses{};
    };

    // The group whose flag draws with team colour index `team` (render::selectedFlagTeam) instead of its
    // owner's; the empty id selects nothing.
    struct SelectedFlag {
        sim::EntityId<sim::Group> group;
        std::uint8_t team = 0;
    };

    // The tiles whose units can show in the view: mapObjectClip (which already reaches down for the
    // highest terrain) widened by kUnitClipMargin on every side, clipped to the map.
    [[nodiscard]] render::TileRect unitClip(const render::TerrainCamera& camera, render::Viewport viewport,
                                            std::int32_t mapWidth, std::int32_t mapHeight);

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
        // Per entry of `sprites`: the unit it draws, the empty id for a flag. What a hit-test maps a hit
        // sprite back to.
        std::vector<sim::EntityId<sim::Unit>> spriteUnits;
        std::vector<render::HouseDrawItem> houses;
        // KaM Remake's order of addition, which decides ties of the one stable sort: per player 0..n-1 its
        // units (pool slot order), flags (group slot order) and houses (slot order); animals last.
        std::vector<WorldDrawBatch> batches;
        std::vector<std::uint64_t> scratch; // owner << 32 | slot, reused by buildWorldDrawList
    };

    // Rebuilds `out` from `world` after its last tick. `animTick` is the presentation clock in ticks that
    // chooses the frame of everything that loops (group flags, house idle and work animations, inn eaters,
    // thought bubbles): world.tickCount() in a match, never behind it.
    //
    // Units are drawn from the snapshot, moved `alpha`
    // (0..1) of the way from previous to current where the snapshot allows it; animStep, direction and the
    // action always come from current. `unitDat` holds the animation loops of every type's datRecord.
    //
    // Unit: frame Step[animStep mod Count] of its action (fish: the action of its fishCount stage) and
    // direction, anchored at the feet (tile x + 0.5, y + 0.6) lifted by the bilinear terrain height there;
    // sort key at the bottom of the action's still frame, without the lift. Team colour owner + 1, none
    // for animals (sim::kNatureOwner). Group flag: WalkArm of the bearer (members[0]) at frame
    // Group::flagFrame(animTick), placed with the flag offsets of the bearer's group type; its key is the
    // bearer's minus 0.01 tile for SE, S, SW, W (behind the bearer) and plus 0.01 otherwise. Steps of -1,
    // empty loops and empty sprites draw nothing, and so does what `filter` leaves out. The flag of
    // `selected.group` takes team colour `selected.team`.
    void buildWorldDrawList(const sim::World& world, const data::UnitDatFile& unitDat,
                            const UnitSpriteArchive& archive, core::Fixed alpha, std::uint32_t animTick,
                            const WorldDrawFilter& filter, WorldDrawList& out,
                            const SelectedFlag& selected = {});

    // Adds `list` to `layer` (render::WorldSpriteLayer or a test double) between its beginFrame and
    // finishFrame, batch by batch. `frameSprites`, when given, is cleared and filled with the frame index
    // (what addSprites returns, counted from the first map object) -> index into list.sprites, -1 for the
    // frame indices of map objects and houses; frame indices past its end hold no sprite.
    template <class Layer>
    void addWorldDrawList(const WorldDrawList& list, Layer& layer,
                          std::vector<std::int32_t>* frameSprites = nullptr) {
        if (frameSprites != nullptr) {
            frameSprites->clear();
        }
        for (const WorldDrawBatch& batch : list.batches) {
            const std::size_t count = batch.end - batch.begin;
            if (batch.kind == WorldDrawBatch::Kind::Sprites) {
                const std::size_t base = layer.addSprites(
                    std::span<const render::SpriteInstance>(list.sprites).subspan(batch.begin, count));
                if (frameSprites != nullptr) {
                    frameSprites->resize(std::max(frameSprites->size(), base + count), -1);
                    for (std::size_t i = 0; i < count; ++i) {
                        (*frameSprites)[base + i] = static_cast<std::int32_t>(batch.begin + i);
                    }
                }
            } else {
                layer.addHouses(
                    std::span<const render::HouseDrawItem>(list.houses).subspan(batch.begin, count));
            }
        }
    }

    // Where and how a unit is drawn this frame; the feet in 1/kSortKeyScale sprite pixels from vertex (0, 0).
    struct UnitPose {
        std::int32_t footX5 = 0;
        std::int32_t footY5 = 0;
        data::UnitDirection direction = data::UnitDirection::N;
        data::UnitAction action = data::UnitAction::Walk;
        std::uint32_t animStep = 0;
        bool exchanging = false; // the snapshot has the unit swapping tiles: the sideways slide applies

        friend bool operator==(const UnitPose&, const UnitPose&) = default;
    };

    // Sideways offset of a unit swapping tiles, in 1/kSortKeyScale sprite pixels.
    struct SlideOffset {
        std::int32_t x5 = 0;
        std::int32_t y5 = 0;
    };

    // KaM Remake's slide of a unit stepping from `tile` to the neighbour `next` that is `progress5` (1/5
    // sprite pixels, 0..one tile, clamped) along the step's longer axis: table[Round(progress * 40 *
    // sqrt(d))] pixels (d = 1 straight, 2 diagonal) perpendicular to the step, on the unit's left on
    // screen (y grows down; unit-walk.md Q1). Zero when tile == next.
    [[nodiscard]] SlideOffset exchangeSlide(const data::SlideTable& table, sim::TilePos tile,
                                            sim::TilePos next, std::int32_t progress5);

    // The slide of a unit drawn at `pose` on the step from `tile` to `next`: exchangeSlide with the progress
    // taken from the pose's feet; zero unless `pose.exchanging`.
    [[nodiscard]] SlideOffset poseSlide(const data::SlideTable& table, sim::TilePos tile, sim::TilePos next,
                                        const UnitPose& pose);

    // The pose of unit `id` from the snapshot: its position `alpha` of the way from previous to current
    // (floored to 1/5 px) when both hold this generation and current lacks kNoInterpolate, else current as
    // is; the unit's own state when current does not hold it yet.
    [[nodiscard]] UnitPose unitPose(const sim::UnitSnapshotView& snapshot, sim::EntityId<sim::Unit> id,
                                    const sim::Unit& unit, core::Fixed alpha);

    // The alpha units are drawn at in a frame `frameAlpha` of the way to the next tick: `frameAlpha` with
    // --smooth-units, else 1 (current as is), so like KaM Remake a unit's position changes once per tick
    // together with its animation frame and the feet do not slide.
    [[nodiscard]] constexpr core::Fixed unitAlpha(core::Fixed frameAlpha, bool smoothUnits) noexcept {
        return smoothUnits ? frameAlpha : core::Fixed::fromInt(1);
    }

    // The animation a unit of `type` shows for `action`: the stage of its fishCount for the fish type
    // (UnitRules::fishType), `action` for every other type.
    [[nodiscard]] data::UnitAction drawnAction(const data::UnitTypeTable& types, sim::UnitType type,
                                               data::UnitAction action, std::uint8_t fishCount);

    // A unit that does nothing, for a picture of one that is not in a world.
    struct StandingUnit {
        sim::UnitType type{};
        sim::TilePos tile{};
        sim::Direction direction = sim::Direction::S;
        std::uint8_t team = 0;      // of render::spriteWithTeam; 0: no team colour
        std::uint8_t fishCount = 0; // picks the look of a shoal
        bool flag = false;          // with the flag of a warrior group's leader
    };

    // Appends the sprites of `unit` as the world draws one standing on its tile, with `sortKey` of each
    // being the y of its feet in 1/kSortKeyScale sprite pixels. Appends nothing for a type outside `types`
    // or without pictures.
    void addStandingUnit(const data::UnitTypeTable& types, const data::UnitDatFile& unitDat,
                         const UnitSpriteArchive& archive, const sim::TerrainView& terrain,
                         const StandingUnit& unit, std::vector<render::SpriteInstance>& out);

    // Screen y in sprite pixels of the point (x5, y5), given in 1/kSortKeyScale sprite pixels from map
    // vertex (0, 0): y5 / 5 minus the terrain lift there (the bilinear mix of the four corner heights of the
    // tile holding the point, clamped to the map), rounded half up, like KaM Remake's RenderFlatToHeight and
    // RoundToTilePixel.
    [[nodiscard]] std::int32_t liftedPixelY(const sim::TerrainView& view, std::int32_t x5, std::int32_t y5);

}
