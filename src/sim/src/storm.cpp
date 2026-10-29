#include <kr/core/random.hpp>
#include <kr/sim/combat_detect.hpp>
#include <kr/sim/world.hpp>

#include <cstdint>
#include <optional>

// A member's storm run (ADR-0011 pkt 14, combat.md E15), part of the unit phase (unit_walk.cpp).

namespace kr::sim {

    void World::updateStorm(EntityId<Unit> id, Unit& unit, StormAction& storm, core::RandomStream& combat) {
        if (storm.delayLeft > 0) {
            --storm.delayLeft; // waits for its row, standing
            return;
        }
        if (unit.isStepping()) {
            return; // decisions are taken on nodes only
        }
        // The lock keeps checkForEnemy away, so the run looks for its own enemy on every tile it enters, at
        // the storm's range in any direction, so it does not run past one on a diagonal (S18).
        if (storm.tilesRun > 0) {
            if (const std::optional<EntityId<Unit>> enemy = findStormEnemy(*this, id, combat)) {
                notePickedFight(unit, *enemy);
                fightEnemy(id, unit, *enemy, combat);
                return;
            }
        }
        const data::StepTicks ticks = m_unitDefinitions.stepTicksOf(unit.type);
        // Tiles 0..stamina-2 at the storm's pace; the last one walked, the unit worn out.
        const bool running = storm.tilesRun + 1 < storm.stamina;
        const bool diagonal = isDiagonal(unit.direction);
        const std::uint16_t total = running ? (diagonal ? ticks.stormDiagonal : ticks.stormStraight)
                                            : (diagonal ? ticks.diagonal : ticks.straight);
        if (storm.tilesRun >= storm.stamina || total == 0 || !canStepTo(unit, unit.direction)) {
            unit.action = StayAction{};
            stand(unit);
            return;
        }
        startStep(id, unit, unit.direction, total);
        ++storm.tilesRun;
    }

}
