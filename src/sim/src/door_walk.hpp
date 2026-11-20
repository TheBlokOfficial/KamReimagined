#pragma once

#include "footprint_pos.hpp"

#include <kr/data/house_footprint.hpp>
#include <kr/sim/world.hpp>

#include <cstdint>

// The caller side of going in and out of a house; the step itself is World::enterHouse and World::leaveHouse.

namespace kr::sim {

    // The tile below a house's entrance, the only one a unit steps in from (enterHouse).
    [[nodiscard]] inline TilePos doorOf(const World& world, const House& house) noexcept {
        return toTilePos(data::tileBelowEntrance(world.houseTypes().types[house.type], house.x, house.y));
    }

    enum class DoorStep : std::uint8_t {
        Entering, // on the door tile, the step in has started
        Held,     // on the door tile, the entrance is held: retried next tick
        Walking,  // a walk to the door tile has started
        NoRoute,  // no walk to the door tile
    };

    // One tick of a unit's way into `house`. It writes only what enterHouse or walkUnitTo write, so each
    // caller keeps its own phase, thought and give-up writes after it, in the order they had.
    [[nodiscard]] inline DoorStep stepToDoor(World& world, EntityId<Unit> id, EntityId<House> house,
                                             RouteMode mode) {
        const TilePos door = doorOf(world, *world.houses().get(house));
        if (world.units().get(id)->tile == door) {
            return world.enterHouse(id, house) ? DoorStep::Entering : DoorStep::Held;
        }
        return world.walkUnitTo(id, RouteGoal{.target = door}, mode) ? DoorStep::Walking : DoorStep::NoRoute;
    }

    // A task that starts outside steps a unit still inside out first, retried each tick while the way out is
    // held. True while the unit was inside: the caller does nothing else this tick.
    [[nodiscard]] inline bool leaveIfInside(World& world, EntityId<Unit> id, const Unit& unit) {
        if (!unit.insideHouse) {
            return false;
        }
        static_cast<void>(world.leaveHouse(id));
        return true;
    }

}
