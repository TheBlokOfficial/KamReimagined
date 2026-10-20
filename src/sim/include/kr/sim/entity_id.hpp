#pragma once

#include <cstdint>

namespace kr::sim {

    // The only identifier of an entity (ADR-0002, point 6): its Pool slot plus the slot's generation at
    // creation. Used in commands, saves, replays and scripts. A slot reused after the entity is freed gets a
    // new generation, so an old id stops resolving instead of silently naming the newcomer. Generation 0 is
    // never issued: EntityId{} is the empty id.
    template <class T> struct EntityId {
        std::uint32_t slot = 0;
        std::uint32_t generation = 0;

        [[nodiscard]] constexpr bool empty() const noexcept { return generation == 0; }

        friend constexpr bool operator==(const EntityId&, const EntityId&) noexcept = default;

        // The empty id has exactly one encoding, so equal ids always hash and save alike.
        template <class Ar, class Self> static void visit(Ar& ar, Self& self) {
            ar.value(self.slot);
            ar.value(self.generation);
            ar.check(self.generation != 0 || self.slot == 0);
        }
    };

}
