#include <kr/sim/unit.hpp>
#include <kr/sim/world.hpp>

#include <variant>

// Giving up a walk (ADR-0011 pkt 13, combat.md E14): the unit finishes its step in updateUnit.

namespace kr::sim {

    bool World::abandonWalk(EntityId<Unit> id) {
        Unit* unit = m_units.get(id);
        if (unit == nullptr || !m_units.isAlive(id)) {
            return false;
        }
        // Not while pushed or exchanging, as KaM Remake's CanAbandonInternal; the step it is on stays in
        // Unit, so the tile reservation and the vertex are released by completeStep as after any step.
        const auto* walk = std::get_if<WalkAction>(&unit->action);
        if (walk == nullptr || walk->status == InteractionStatus::Pushed ||
            (walk->flags & WalkAction::kDoExchange) != 0) {
            return false;
        }
        unit->action = AbandonWalkAction{};
        return true;
    }

}
