#pragma once

#include <kr/sim/direction.hpp>
#include <kr/sim/entity_id.hpp>

#include <cstdint>
#include <vector>

namespace kr::sim {

    struct Unit;

    // A troop of warriors under one flag (ADR-0008 point 2). Enters the world only through
    // World::insertGroup, which keeps every member's Unit::group pointing back here.
    struct Group {
        // Bound for the saved member list; no group comes near it.
        static constexpr std::uint32_t kMaxMembers = 65535;

        std::uint8_t owner = 0; // player index, below kMaxPlayers
        Direction direction = Direction::N;
        std::uint8_t unitsPerRow = 1; // at least 1
        // tickCount() when the group was created. The flag animates from it instead of a per-tick counter.
        std::uint32_t bornTick = 0;
        std::vector<EntityId<Unit>> members; // in order; members[0] carries the flag

        friend bool operator==(const Group&, const Group&) = default;

        // Frame of the flag animation after tick `tick`: 1 in the first tick after creation, like KaM
        // Remake's fTicker.
        [[nodiscard]] std::uint32_t flagFrame(std::uint32_t tick) const noexcept { return tick - bornTick; }

        // Archive description (core/archive.hpp). Owner and members are checked by World.
        template <class Ar, class Self> static void visit(Ar& ar, Self& self) {
            ar.value(self.owner);
            ar.value(self.direction);
            ar.check(static_cast<std::int32_t>(self.direction) < kDirectionCount);
            ar.value(self.unitsPerRow);
            ar.check(self.unitsPerRow != 0);
            ar.value(self.bornTick);
            auto count = static_cast<std::uint32_t>(self.members.size());
            ar.count(count, kMaxMembers);
            if constexpr (Ar::kLoading) {
                self.members.resize(count);
            }
            for (auto& member : self.members) {
                EntityId<Unit>::visit(ar, member);
            }
        }
    };

}
