#pragma once

#include <kr/content/map_document.hpp>
#include <kr/mapdoc/stroke.hpp>
#include <kr/sim/world.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

// Placing and erasing citizens, warrior groups and animals. `display` is DisplayWorld::world() of the
// edited document, brought up to date with the changes its strokes handed out and settled after terrain
// changes. A unit stands on a tile of the map that its type can walk or swim on, and that holds no other
// unit and no house. A function that returns false has written nothing.
namespace kr::mapdoc {

    inline constexpr std::int32_t kMaxPlacedGroupSize = 200;
    inline constexpr std::int32_t kMaxPlacedGroupColumns = 25;
    inline constexpr std::int32_t kMaxFishAmount = 255;

    // Whether a unit of `type`, of any kind, may stand on `tile`. For a warrior group this is the test of
    // its leader, so of the group.
    [[nodiscard]] bool canPlaceUnit(const content::MapDocument& document, const sim::World& display,
                                    sim::UnitType type, sim::TilePos tile);

    // The condition a placed citizen and the members of a placed group start with.
    [[nodiscard]] std::int32_t citizenStartCondition(const data::UnitRules& rules) noexcept;
    [[nodiscard]] std::int32_t groupStartCondition(const data::UnitRules& rules) noexcept;

    // Puts the members of group `index` into formation again around its leader, who stays: `count` of
    // them, `columns` to a row (no more than there are members), facing `direction`, placed as
    // placeGroup() places. More than it has may give fewer than asked for, where there is no room. False,
    // writing nothing, for no such group, a value planGroup() refuses, when members it has would find no
    // place, or when nothing would change. The march order stays.
    bool reshapeGroup(Stroke& stroke, const sim::World& display, std::size_t index, sim::Direction direction,
                      std::int32_t columns, std::int32_t count);

    // Places a citizen of `player`, facing south. False also for another kind of unit or no such player.
    bool placeCitizen(Stroke& stroke, const sim::World& display, std::uint8_t player, sim::UnitType type,
                      sim::TilePos tile);

    // Places an animal, which belongs to no player. A shoal takes `fishAmount`, 1..kMaxFishAmount, and is
    // refused outside that range; other animals ignore it. False also for another kind of unit.
    bool placeAnimal(Stroke& stroke, const sim::World& display, sim::UnitType type, sim::TilePos tile,
                     std::int32_t fishAmount = 0);

    // One member of a group that would be placed.
    struct GroupSlot {
        sim::TilePos tile; // its place in the formation
        // Where it would stand: `tile` when that is free, else the nearest free tile the leader can walk to
        // from there; none when there is none near, and the member is left out.
        std::optional<sim::TilePos> stands;
        std::size_t member = 0; // its number in the group, the leader's is 0

        [[nodiscard]] bool free() const noexcept { return stands == tile; }
    };

    // The members of a group of `count` warriors of `type`, `columns` to a row, facing `direction`, with its
    // leader on `origin`; the leader comes first. Members whose formation tile is off the map are not
    // listed. Empty when the group cannot be placed: not a warrior type, `count` outside
    // 1..kMaxPlacedGroupSize, `columns` outside 1..kMaxPlacedGroupColumns or no place for the leader.
    [[nodiscard]] std::vector<GroupSlot> planGroup(const content::MapDocument& document,
                                                   const sim::World& display, sim::UnitType type,
                                                   sim::TilePos origin, sim::Direction direction,
                                                   std::int32_t count, std::int32_t columns);

    // Places for `player` the members planGroup() gives a place, which may be fewer than `count`. False
    // where it lists none, or there is no such player.
    bool placeGroup(Stroke& stroke, const sim::World& display, std::uint8_t player, sim::UnitType type,
                    sim::TilePos origin, sim::Direction direction, std::int32_t count, std::int32_t columns);

    // The men of group `index` in formation, facing `direction`, with the leader on `leader`; the tiles the
    // group holds count as free. Each slot names its man; men whose formation tile is off the map are not
    // listed. Empty when there is no such group or the leader cannot stand there.
    [[nodiscard]] std::vector<GroupSlot> planGroupMove(const content::MapDocument& document,
                                                       const sim::World& display, std::size_t index,
                                                       sim::TilePos leader, sim::Direction direction);

    // Forms group `index` up with its leader on `leader`, facing `direction`. Command, owner, columns, each
    // member's type and condition and the march order stay. False, writing nothing, when any man would find
    // no place, or for the leader's present tile and direction (the men are not formed up again).
    bool moveGroup(Stroke& stroke, const sim::World& display, std::size_t index, sim::TilePos leader,
                   sim::Direction direction);

    // Whether the citizen or animal `index` may stand on `tile`; its own tile counts as free.
    [[nodiscard]] bool canMoveUnit(const content::MapDocument& document, const sim::World& display,
                                   std::size_t index, sim::TilePos tile);

    // Puts the citizen or animal `index` on `tile`, facing `direction`. False, writing nothing, where
    // canMoveUnit() says no or nothing would change.
    bool moveUnit(Stroke& stroke, const sim::World& display, std::size_t index, sim::TilePos tile,
                  sim::Direction direction);

    enum class UnitTargetKind : std::uint8_t { Nothing, Unit, Group };

    struct UnitTarget {
        UnitTargetKind kind = UnitTargetKind::Nothing;
        std::size_t index = 0; // in the document's list of units or of groups
    };

    // The citizen or animal on `tile`, or the group with a member there.
    [[nodiscard]] UnitTarget unitTargetAt(const content::MapDocument& document, sim::TilePos tile);
    // Erases that, a group with all its members and its march order. False when there is none.
    bool eraseUnitAt(Stroke& stroke, sim::TilePos tile);

}
