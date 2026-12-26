#pragma once

#include <cstdint>

namespace kr::sim {

    // RngKey::domain values (ADR-0002, point 5). Saves and replays store streams only implicitly through
    // these numbers, so values are APPEND-ONLY: never reorder, renumber or reuse one. New domains go at the
    // end.
    enum class RngDomain : std::uint16_t {
        MapInit = 0,  // nonce = 0, fixed map seed
        MapGen = 1,   // random map generator; nonce = the number of the element that draws, salt = its part
        Animal = 2,   // Steer of an animal (ADR-0009 pkt 5); subject = unit slot, nonce = tick
        UnitMove = 3, // getOutOfTheWay, side steps (ADR-0009 pkt 5); subject = unit slot, nonce = tick
        // Combat (ADR-0011 pkt 2); nonce = tick, one stream per entity update.
        Combat = 4,      // subject = unit slot
        GroupCombat = 5, // subject = group slot
        Projectile = 6,  // subject = projectile slot
        // Economy (ADR-0015 pkt 6); nonce = tick.
        Work = 7,      // a worker's task and its house exit; subject = unit slot
        Logistics = 8, // the logistics pass
        // Terrain (economy-g3-production.md F5); stateless, nonce = 0.
        Terrain = 9, // a mission field's age within its stage; subject = tile index, salt = 0
        // economy-g4-people.md C2: a created unit's start condition; subject = unit slot, salt = 0, nonce =
        // tick.
        StartCondition = 10,
        // economy-g4-people.md I5: the first inn slot a visitor tries; subject = unit slot, salt = 0, nonce =
        // tick.
        InnSlot = 11,
        // ADR-0020 F3: a food bid's preference; salt = offer house slot * kWareCount + ware (wraps), subject
        // = warrior slot, nonce = tick.
        FoodPreference = 12,
        // economy-g4-people.md I8: the extra ticks of the hungry walk-out's last stay; subject = unit slot,
        // salt = 0, nonce = tick.
        HungryWalk = 13,
        // enemy-ai.md "Randomness": an AI controller's draws through PlayerView::aiRandom; subject = barracks
        // house slot (type pick) or the hand (town building), salt = the pick, nonce = tick.
        Ai = 14,
    };

    // RngKey::salt values within RngDomain::Work (economy-g1-production.md C7); append-only like the domains.
    enum class WorkSalt : std::uint16_t {
        SaplingSpecies = 0, // T5: the species a woodcutter plants
        ChopOrPlant = 1,    // T3: whether a woodcutter fells or plants
        PlanTarget = 2,     // T4: the tree or the planting spot
        Replan = 3,         // C5: another target for a plan whose target was lost
        DoorSide = 4,       // GoInOut Q1 row 8: the side tile out of a house when both are free, 0 = left
        ExitTile = 5,       // economy-g2-construction.md S9: the builder's tile off the dug site
        Push = 6,           // S22: the tile a bystander on a freshly Digged tile steps to
        HitSpot = 7,        // S12: the spot a builder hits a site from
        Rubble = 8,         // S21: the rubble objects of a ruin; subject = house slot
        Beast = 9,          // B2: the beast slot that ages; subject = house slot
    };

    // RngKey::salt values within RngDomain::Logistics (economy-g1-logistics.md L12); append-only like the
    // domains, and below 16, as the pass keys and the distribution draw pack a qualifier above them
    // (logistics_cost.hpp).
    enum class LogisticsSalt : std::uint16_t {
        Pass = 0,          // L15: the noise of a pair in the assignment pass
        BetterTarget = 1,  // L19: the new noise of a demand re-rated at pickup
        NewTarget = 2,     // L20: the noise of a new target for an abandoned delivery
        IdleThought = 3,   // L23: the `?` of a free carrier's Stay(60); subject = unit slot
        PassBuilder = 4,   // G2 L4: Pass for a builder's demand; subject = source slot << 16 | unit slot
        NewTargetUnit = 5, // ADR-0020 F5: NewTarget for a warrior's demand; subject = carrier << 16 | warrior
        Distribution = 6,  // G5 R5: the distribution-value noise, subject and nonce of the bid it adds to
    };

}
