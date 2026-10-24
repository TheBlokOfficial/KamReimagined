#pragma once

#include <kr/data/json.hpp>
#include <kr/data/unit_types.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string_view>
#include <vector>

namespace kr::data {

    // Combat rules (assets_src/units/combat.json, ADR-0011 pkt 17): KaM Remake's fight constants.
    //
    // File format: one object per section named like the structs below, every key required, unknown keys
    // rejected; the file itself is the example. Distances are x100 tiles, fractions x10000. Unit types are
    // referenced by their units.json key and must be warriors. The ranges the reader enforces are next to
    // each field.

    struct DetectRules {
        std::uint8_t enemyCheckEvery = 0;    // 1..60 ticks
        std::uint16_t passingByRange100 = 0; // 0..2000
    };

    // Step values (strikeStep, pauseSteps) are steps of the Work animation loop, so they stay below 32.
    struct MeleeRules {
        std::uint8_t strikeStep = 0;          // 0..31
        std::vector<std::uint8_t> pauseSteps; // 1..16 entries, 0..31, strictly ascending
        std::uint8_t pauseRandom = 0;         // 1..10
        std::uint16_t hitRoll = 0;            // 1..1000: a strike hits when damage% >= below(hitRoll)
        std::uint8_t damagePerHit = 0;        // 1..10
        std::array<std::uint8_t, 5> directionMultipliers{}; // 1..20, by the angle between the fighters
        std::uint16_t searchRange100 = 0; // 0..2000 for each range; minRange100 <= the other four
        std::uint16_t diagonalSearchRange100 = 0;
        std::uint16_t keepRange100 = 0;
        std::uint16_t minRange100 = 0;
        std::uint16_t stormSearchRange100 = 0;
    };

    enum class ProjectileKind : std::uint8_t { Arrow, Bolt, SlingRock };
    inline constexpr std::size_t kProjectileKindCount = 3;
    inline constexpr std::size_t kProjectileStartDirections = 9; // dirNA, N, NE, E, SE, S, SW, W, NW

    struct RangedUnitRules {
        std::uint8_t unitType = 0;     // UnitTypeDefinition::id
        std::uint8_t aimMin = 0;       // 0..100: aim ticks = aimMin + below(aimRandom)
        std::uint8_t aimRandom = 0;    // 1..100; aimMin + aimRandom - 1 <= 15
        std::uint8_t firingStep = 0;   // 0..31
        std::uint8_t aimSoundStep = 0; // 0..31
        ProjectileKind projectile = ProjectileKind::Arrow;
    };

    struct RangedRules {
        std::uint16_t minRange100 = 0; // 0..2000, min <= max
        std::uint16_t maxRange100 = 0;
        std::vector<RangedUnitRules> types;
    };

    // Where a shot starts, in tiles x10000 from the shooter's position, by the shooter's direction.
    struct ProjectileStartOffset {
        std::int32_t x1e4 = 0; // -50000..50000
        std::int32_t y1e4 = 0;
    };

    struct ProjectileTypeRules {
        std::uint16_t speed1e4 = 0;       // 1000..20000, above speedJitter1e4 (so the speed stays positive)
        std::uint16_t speedJitter1e4 = 0; // 0..50000 for the fields below
        std::uint16_t arcBase1e4 = 0;
        std::uint16_t arcRandom1e4 = 0;
        std::uint16_t jitter1e4 = 0;
        std::uint16_t houseJitter1e4 = 0;
        std::uint16_t predictJitter100 = 0;
        std::array<ProjectileStartOffset, kProjectileStartDirections> startOffset{};
    };

    // Added to a defender's defence, x10000, per projectile; only the listed unit types carry a shield.
    struct ShieldRules {
        std::vector<std::uint8_t> unitTypes;
        std::array<std::uint16_t, kProjectileKindCount> factor1e4{}; // 0..50000
    };

    struct ProjectileRules {
        bool friendlyFire = false;
        std::uint16_t predictDiagonal100 = 0;                          // 1..200
        std::uint8_t hitSoundLead = 0;                                 // 0..60 ticks
        std::uint16_t maxHitRadius100 = 0;                             // 0..2000
        std::uint16_t heightScale1e4 = 0;                              // 0..50000
        std::array<ProjectileTypeRules, kProjectileKindCount> types{}; // by ProjectileKind
        ShieldRules shield;
    };

    struct HitPointRules {
        std::uint16_t restorePace = 0; // 0..10000
    };

    struct FightRules { // 1..1000
        std::uint16_t afterFightStay = 0;
        std::uint16_t rangedNoTargetStay = 0;
        std::uint16_t followDistanceDivisor = 0;
        std::uint16_t followOctileMinor100 = 0;
    };

    struct HouseAttackRules { // 1..1000
        std::uint16_t meleeDamage = 0;
        std::uint16_t swingTicks = 0;
        std::uint16_t recoverTicks = 0;
        std::uint16_t recoverStartStep = 0;
        std::uint16_t meleeReach100 = 0;
        std::uint16_t meleeCheck100 = 0;
        std::uint16_t rangedTooCloseStay = 0;
        std::uint16_t projectileDamage = 0;
        std::uint16_t healthPerResource = 0; // maxHealth of a house = (wood + stone cost) * this
    };

    struct StormRules {
        std::uint8_t staminaMin = 0;                        // 1..255
        std::uint8_t staminaRandom = 0;                     // 1..255
        std::uint8_t rowDelay = 0;                          // 0..100
        std::array<bool, kUnitGroupTypeCount> groupTypes{}; // by UnitGroupType: who may storm

        [[nodiscard]] bool allows(UnitGroupType group) const noexcept {
            return groupTypes[static_cast<std::size_t>(group)];
        }
    };

    struct CombatRules {
        DetectRules detect;
        MeleeRules melee;
        RangedRules ranged;
        ProjectileRules projectiles;
        HitPointRules hitPoints;
        FightRules fight;
        HouseAttackRules houseAttack;
        StormRules storm;
    };

    struct CombatRulesResult {
        CombatRules rules; // meaningful only when ok()
        JsonError error;

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    // `units` resolves the unit type keys of the file.
    [[nodiscard]] CombatRulesResult parseCombatRules(std::string_view json, const UnitTypeTable& units);

    // Reads `path` from disk and parses it; the error's `file` is set to the path.
    [[nodiscard]] CombatRulesResult readCombatRules(const std::filesystem::path& path,
                                                    const UnitTypeTable& units);

}
