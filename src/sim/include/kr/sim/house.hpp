#pragma once

#include <cstdint>

namespace kr::sim {

    // KaM Remake MAX_HANDS: players 0..26 can own anything.
    inline constexpr std::uint8_t kMaxPlayers = 27;

    // A finished house (ADR-0007 point 2). `type` is the id of data::HouseTypeDefinition. (x, y) is KaM
    // Remake's house position in 0-based tiles: plan tile [kHousePlanPositionRow][kHousePlanPositionColumn]
    // (data/house_types.hpp); footprint and entrance follow from the type's plan. Workers and wares join
    // later.
    struct House {
        std::uint8_t type = 0;
        std::uint8_t owner = 0; // player index, below kMaxPlayers
        std::int32_t x = 0;
        std::int32_t y = 0;
        // Hit points lost (ADR-0011 pkt 8, 13); the type's maxHealth is data, so destruction is not checked
        // here.
        std::int32_t damage = 0;

        friend bool operator==(const House&, const House&) = default;

        // Archive description (core/archive.hpp). Type, owner and tile locks are checked by World.
        template <class Ar, class Self> static void visit(Ar& ar, Self& self) {
            ar.value(self.type);
            ar.value(self.owner);
            ar.value(self.x);
            ar.value(self.y);
            ar.value(self.damage);
            ar.check(self.damage >= 0);
        }
    };

}
