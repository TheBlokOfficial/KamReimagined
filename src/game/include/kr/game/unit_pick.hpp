#pragma once

#include <kr/game/unit_sprites.hpp>
#include <kr/render/sprite_renderer.hpp>
#include <kr/render/terrain_picking.hpp>
#include <kr/sim/entity_id.hpp>
#include <kr/sim/group.hpp>
#include <kr/sim/unit.hpp>
#include <kr/sim/world.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace kr::game {

    // Picking a unit on screen and selecting its group (ADR-0010 pkt 9, docs/research/kam-remake/
    // gui-selection-orders.md Q1 and supplement B). Presentation only: nothing here touches World state.

    // A point in sprite pixels from map vertex (0, 0), y down, terrain lift applied: the space of
    // render::SpriteInstance x / y.
    struct SpritePoint {
        std::int32_t x = 0;
        std::int32_t y = 0;
    };

    inline constexpr std::int64_t kPickUnitsPerSpritePixel =
        render::kPickUnitsPerTile / render::kSpritePixelsPerTile;
    static_assert(kPickUnitsPerSpritePixel * render::kSpritePixelsPerTile == render::kPickUnitsPerTile);

    // The sprite pixel a pick point lies in.
    [[nodiscard]] SpritePoint spritePointOf(render::PickPoint point) noexcept;

    // A unit's hit rectangle in sprite pixels, half open: [left, right) x [top, bottom).
    struct UnitHitRect {
        std::int32_t left = 0;
        std::int32_t top = 0;
        std::int32_t right = 0;
        std::int32_t bottom = 0;

        [[nodiscard]] constexpr bool contains(SpritePoint point) const noexcept {
            return point.x >= left && point.x < right && point.y >= top && point.y < bottom;
        }

        friend constexpr bool operator==(const UnitHitRect&, const UnitHitRect&) = default;
    };

    // KaM Remake's SelectionRect of a unit drawn as `sprite` (geometry `geometry`, which must carry
    // bodyBounds): one tile wide around the feet, whatever the sprite's width; vertically the body without
    // its shadow (bodyBounds) shifted like the sprite, 40 to 60 px tall (shorter bodies are padded half up
    // and half down, taller ones keep their lower 60 px). Nothing without bodyBounds.
    [[nodiscard]] std::optional<UnitHitRect> unitHitRect(const render::SpriteInstance& sprite,
                                                         const render::SpriteGeometry& geometry) noexcept;

    // The unit nearest to the viewer whose rectangle holds `point`, or the empty id. Walks the last drawn
    // frame from its end (`frameOrder`, WorldSpriteLayer::lastFrameOrder()), so the nearest sprite wins and
    // ties go to the one added later. `frameSprites[frame]` is the index into list.sprites of the sprite at
    // that frame index, -1 for map objects and houses (addWorldDrawList), which never take part. Flags and
    // units for which `pickable` is false are skipped. `geometry` / `archiveBase` are the Units archive.
    template <class Pickable>
    [[nodiscard]] sim::EntityId<sim::Unit>
    pickUnit(const WorldDrawList& list, std::span<const std::int32_t> frameSprites,
             std::span<const std::uint32_t> frameOrder, std::span<const render::SpriteGeometry> geometry,
             std::uint32_t archiveBase, SpritePoint point, Pickable&& pickable) {
        for (std::size_t i = frameOrder.size(); i-- > 0;) {
            const std::uint32_t frame = frameOrder[i];
            if (frame >= frameSprites.size() || frameSprites[frame] < 0) {
                continue;
            }
            const auto index = static_cast<std::size_t>(frameSprites[frame]);
            const sim::EntityId<sim::Unit> unit = list.spriteUnits[index];
            if (unit.empty() || !pickable(unit)) {
                continue;
            }
            const render::SpriteInstance& sprite = list.sprites[index];
            const std::uint32_t slot = (sprite.sprite & render::kSpriteSlotMask) - archiveBase;
            if (slot >= geometry.size()) {
                continue;
            }
            const std::optional<UnitHitRect> rect = unitHitRect(sprite, geometry[slot]);
            if (rect && rect->contains(point)) {
                return unit;
            }
        }
        return {};
    }

    // A unit a click can hit: alive (not dying) and not an animal (ADR-0010 pkt 9).
    [[nodiscard]] bool isPickableUnit(const sim::World& world, sim::EntityId<sim::Unit> id);

    // The selected group and the member that was clicked (the panel shows him).
    struct GroupSelection {
        sim::EntityId<sim::Group> group;
        sim::EntityId<sim::Unit> member;

        friend constexpr bool operator==(const GroupSelection&, const GroupSelection&) = default;
    };

    // What a click on `unit` selects: a living warrior of `hand` that belongs to a living group. Nothing
    // for the empty id, an enemy, an animal, a civilian or a warrior without a group (no change).
    [[nodiscard]] std::optional<GroupSelection> selectionFor(const sim::World& world, std::uint8_t hand,
                                                             sim::EntityId<sim::Unit> unit);

    // What a click on `unit` links `group` to in the join mode: a warrior of `hand` in another group of the
    // same group type (melee, anti-horse, ranged, mounted); the group and the clicked member. Nothing
    // otherwise.
    [[nodiscard]] std::optional<GroupSelection> joinTargetFor(const sim::World& world, std::uint8_t hand,
                                                              sim::EntityId<sim::Group> group,
                                                              sim::EntityId<sim::Unit> unit);

    // A click on `unit` selects it alone: a living citizen (serf, worker, recruit, house worker) of `hand`.
    [[nodiscard]] bool isSelectableCitizen(const sim::World& world, std::uint8_t hand,
                                           sim::EntityId<sim::Unit> unit);

    // The selection still holds: its group is alive and has members.
    [[nodiscard]] bool selectionHolds(const sim::World& world, const GroupSelection& selection);

    // The pointer is over a unit of `hand` (any: civilians and warriors without a group too), what shows
    // the Info cursor.
    [[nodiscard]] bool isOwnUnit(const sim::World& world, std::uint8_t hand, sim::EntityId<sim::Unit> unit);

}
