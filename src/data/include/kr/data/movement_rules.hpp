#pragma once

#include <kr/data/json.hpp>
#include <kr/data/unit_dat.hpp>

#include <cstdint>
#include <filesystem>
#include <span>
#include <string_view>
#include <vector>

namespace kr::data {

    // Unit movement rules (assets_src/units/movement.json, ADR-0009 pkt 10): KaM Remake's walking constants.
    //
    // File format: one object per section named like the structs below, every key required, unknown keys
    // rejected; the file itself is the example. The ranges the reader enforces are next to each field; they
    // keep every derived value (step ticks, path costs, weights) far from overflow.

    // Ticks of a step from the unit.dat Speed S (a unit moves S/divisor of a tile per tick).
    struct SpeedRules {
        std::uint16_t divisor = 0;         // 1..1000
        std::uint16_t diagonalPercent = 0; // 100..200: a diagonal step is this % of a straight one
        std::uint16_t stormPercent = 0;    // 100..400: storm attack speed, % of the normal speed
    };

    // A* costs (pathfinding.md). The octile heuristic needs straight <= diagonal <= 2 * straight.
    struct PathCostRules {
        std::uint16_t straight = 0; // 1..1000
        std::uint16_t diagonal = 0;
        std::uint16_t unit = 0;    // 0..10000: a tile with a standing unit
        std::uint16_t locked = 0;  // 0..10000: a tile with a busy (locked) worker
        std::uint16_t offRoad = 0; // 0..10000: leaving the road when avoiding
    };

    // A solution tried for the first time at wait count `after`, then every `every` ticks (5, 13, 21, ...).
    struct RepeatingThreshold {
        std::uint16_t after = 0; // 0..1000
        std::uint16_t every = 0; // 1..1000
    };

    // Wait counts (ticks blocked) at which the interaction solutions start (unit-walk.md §Q2). 0..1000.
    struct InteractionRules {
        std::uint16_t exchange = 0;
        std::uint16_t push = 0;
        std::uint16_t pushed = 0; // a pushed unit picks another tile
        RepeatingThreshold dodge;
        RepeatingThreshold avoid;
        RepeatingThreshold sideStep;
        std::uint16_t waiting = 0; // the unit reports Waiting and may force an exchange
    };

    // GetOutOfTheWay tile weights, scaled by 1000 so they stay integers (0.3 per jam point is 300).
    struct OutOfTheWayRules {
        std::int32_t free = 0;     // 0..1000000: the tile is free
        std::int32_t pushable = 0; // 0..1000000: its unit can be pushed
        std::int32_t jam = 0;      // 0..1000000: subtracted per JamMeter point
        std::int32_t random = 0;   // 0..1000000: upper bound (exclusive) of the random term
        std::uint8_t badExchangeJam =
            0; // JamMeter points added when only an exchange with the pusher is left
    };

    struct JamRules {
        std::uint8_t perPush = 0; // 0..255: added on both tiles per push
        std::uint8_t decay = 0;   // 0..255: removed per period
        std::uint16_t period = 0; // 1..10000 ticks
        std::uint8_t max = 0;     // 1..255
    };

    struct WalkRules {
        std::uint8_t followNodesDivisor =
            0; // 1..255: re-path to a moving target every max(dist / this, 1) nodes
        std::uint16_t attackHouseRetry = 0; // 1..10000 ticks between re-paths of a warrior attacking a house
        std::uint16_t closestTileDepth = 0; // 1..4096 spiral tiles searched for the closest walkable tile
    };

    struct GroupRules {
        std::uint8_t orderDoneEvery = 0;        // 1..255 ticks between order-done checks
        std::uint8_t fightCheckEvery = 0;       // 1..255
        std::uint16_t pushbackPerMember100 = 0; // 0..10000: formation correction limit factor x100 (2.5)
        std::uint16_t pushbackExponent100 = 0;  // 100..200: exponent x100 of the member count (1.07)
        std::uint16_t turnStay = 0;             // 1..10000 ticks of Stay after the turn at the target
        std::uint8_t exactAssignmentMax = 0;    // 0..64 members solved exactly; above, greedily
        std::uint8_t greedySwapPasses = 0;      // 0..255
    };

    struct AnimalRules {
        std::uint16_t initialStay = 0; // 1..10000 locked Stay ticks after creation
        std::uint8_t turnRange = 0;    // 1..255: turn chance on the k-th step is min(k, this) / this
        std::uint8_t sideWeight = 0;   // 0..255: weight of a +-45 degree turn
        std::uint8_t otherWeight = 0;  // 0..255: weight of every other direction; side + other > 0
        std::uint16_t stuckTicks = 0;  // 1..60000: blocked longer than this, the animal dies
    };

    // The alternative movement mode (ADR-0012 pkt 4, deviation #25): its numbers and one switch per element,
    // so a measurement can leave an element out and a regression can switch it off without a build. The
    // simulation reads it only through sim::World::groupRules().
    struct AlternativeRules {
        std::uint8_t orderDoneEvery = 0;         // 1..255 ticks between order-done checks
        std::uint16_t laneOffPenalty = 0;        // 0..10000: path cost of entering a tile off the lane
        std::uint8_t laneWidth = 0;              // 0..255 tiles (Chebyshev) around the lane without it
        std::uint16_t leaderSwapAfter = 0;       // 0..1000: wait count before a member swaps with its leader
        std::uint8_t rowDepartGap = 0;           // 1..255 ticks between the departures of two rows
        std::uint8_t leaderExtraCorrections = 0; // 0..255 corrections of the leader past the limit
        bool swapStanding = false;               // pkt 7: swap with a standing member instead of pushing
        bool shieldLeader = false;               // pkt 8: own members do not push the leader on its slot
        bool rowDepart = false;                  // pkt 9: rows depart one by one on a turn
        bool lanes = false;                      // pkt 10: members follow lanes along the leader's route
        bool inexactTargets = false;             // pkt 6: a tile of its own for each unreachable slot
        bool leaderFinish = false;               // pkt 11: the leader ends the order on its target
    };

    // The flow movement mode (ADR-0013 pkt 3, deviation #26). The simulation reads it only through
    // sim::World::groupRules().
    struct FlowRules {
        std::uint8_t orderDoneEvery = 0;     // 1..255 ticks between order-done checks
        std::uint8_t corridorHalfWidth = 0;  // 0..255 tiles (Chebyshev) of the corridor around the route
        std::uint8_t formationMargin = 0;    // 0..255 tiles around the target formation (arrival zone)
        std::uint16_t noReturnTicks = 0;     // 0..10000: a member does not step back onto a tile this soon
        std::uint16_t strangerWaitTicks = 0; // 1..10000 ticks blocked by a stranger before a detour
        std::uint16_t detourCommitTicks = 0; // 1..10000 ticks a detour stays in force
        std::uint16_t detourNodeLimit = 0;   // 1..65535 nodes a detour's Dijkstra search may expand
        std::uint16_t stallTicks = 0;        // 1..60000 ticks without progress that end an order
    };

    struct MovementRules {
        SpeedRules speed;
        PathCostRules pathCost;
        InteractionRules interaction;
        OutOfTheWayRules outOfTheWay;
        JamRules jam;
        WalkRules walk;
        GroupRules group;
        AnimalRules animal;
        AlternativeRules alternative;
        FlowRules flow;
    };

    struct MovementRulesResult {
        MovementRules rules; // meaningful only when ok()
        JsonError error;

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    [[nodiscard]] MovementRulesResult parseMovementRules(std::string_view json);

    // Reads `path` from disk and parses it; the error's `file` is set to the path.
    [[nodiscard]] MovementRulesResult readMovementRules(const std::filesystem::path& path);

    // Ticks a step takes (stepTotal, ADR-0009 pkt 1). All zero: the unit cannot step (Speed <= 0).
    struct StepTicks {
        std::uint16_t straight = 0;
        std::uint16_t diagonal = 0;
        std::uint16_t stormStraight = 0;
        std::uint16_t stormDiagonal = 0;

        friend bool operator==(const StepTicks&, const StepTicks&) = default;
    };

    // KaM Remake's Round(1/v) and Round(1.41/v) with v = S/divisor (storm: v * 1.5), in integers, rounded
    // half to even like Delphi's Round. A positive speed gives at least 1 tick.
    [[nodiscard]] StepTicks stepTicksOf(const SpeedRules& rules, std::int16_t speed) noexcept;

    // stepTicksOf for each entry of `stats` (one per unit type, as in sim::UnitDefinitions).
    [[nodiscard]] std::vector<StepTicks> stepTicksTable(const SpeedRules& rules,
                                                        std::span<const UnitStats> stats);

}
