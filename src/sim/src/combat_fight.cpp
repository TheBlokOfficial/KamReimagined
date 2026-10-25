#include <kr/sim/combat_fight.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <variant>
#include <vector>

// The melee FightAction (ADR-0011 pkt 5, combat.md E5, research combat-fight.md §2-§6).

namespace kr::sim {

    namespace {

        // Euclidean 0.5..1.42 tiles between whole tiles: an orthogonal or diagonal neighbour.
        bool inMeleeReach(TilePos from, TilePos to) noexcept {
            const std::int32_t dx = to.x - from.x;
            const std::int32_t dy = to.y - from.y;
            const std::int32_t squared = dx * dx + dy * dy;
            return squared >= 1 && squared <= 2;
        }

        bool isPauseStep(const data::MeleeRules& melee, std::uint32_t step) noexcept {
            return std::ranges::find(melee.pauseSteps, step) != melee.pauseSteps.end();
        }

        // A zero bound (no data) draws as 1, so the stream still advances by one draw.
        std::int32_t draw(core::RandomStream& random, std::int32_t bound) noexcept {
            return random.below(std::max(bound, 1));
        }

    }

    std::int32_t meleeDamage(const data::UnitStats& attacker, const data::UnitStats& target,
                             bool targetMounted, Direction attackerDirection, Direction targetDirection,
                             const data::MeleeRules& rules) noexcept {
        const std::int32_t base = std::int32_t{attacker.attack} + (targetMounted ? attacker.attackHorse : 0);
        // KaM Remake's GetDirModifier on directions 1..8; 0..7 keep the same circular distance.
        const std::int32_t facingAway = (static_cast<std::int32_t>(targetDirection) + 4) % kDirectionCount;
        std::int32_t modifier = std::abs(static_cast<std::int32_t>(attackerDirection) - facingAway);
        if (modifier > kDirectionCount / 2) {
            modifier = kDirectionCount - modifier;
        }
        return base * rules.directionMultipliers[static_cast<std::size_t>(modifier)] /
               std::max<std::int32_t>(target.defence, 1);
    }

    Direction directionTowards(PositionF from, PositionF to, Direction unchanged) noexcept {
        const std::int64_t dx = std::int64_t{to.x.raw()} - from.x.raw();
        const std::int64_t dy = std::int64_t{to.y.raw()} - from.y.raw();
        if (dx == 0 && dy == 0) {
            return unchanged;
        }
        // minor < tan(22.5°) * major, tan(22.5°) = sqrt(2) - 1, squared on both sides; never a tie, as
        // sqrt(2) is irrational. |dx|, |dy| < 2^27 raw on any map, so nothing overflows.
        const auto straight = [](std::int64_t minor, std::int64_t major) {
            return (minor + major) * (minor + major) < 2 * major * major;
        };
        const std::int64_t ax = dx < 0 ? -dx : dx;
        const std::int64_t ay = dy < 0 ? -dy : dy;
        if (straight(ax, ay)) {
            return dy < 0 ? Direction::N : Direction::S;
        }
        if (straight(ay, ax)) {
            return dx > 0 ? Direction::E : Direction::W;
        }
        if (dx > 0) {
            return dy < 0 ? Direction::NE : Direction::SE;
        }
        return dy < 0 ? Direction::NW : Direction::SW;
    }

    void World::fightEnemy(EntityId<Unit> /*id*/, Unit& unit, EntityId<Unit> enemyId,
                           core::RandomStream& combat) {
        Unit* victim = m_units.get(enemyId);
        if (victim == nullptr) {
            return;
        }
        unit.direction = directionTowards(positionF(unit), positionF(*victim), unit.direction);
        unit.action = FightAction{.opponent = enemyId};
        unit.animStep = 0;
        // The attacker is busy by now, so the victim's answer does not call it back.
        if (enemyId != m_updating) {
            checkForEnemy(enemyId, *victim, combat);
        }
    }

    void World::updateFight(EntityId<Unit> id, Unit& unit, FightAction& fight, core::RandomStream& combat) {
        const Unit* opponent = m_units.get(fight.opponent);
        if (opponent == nullptr || !m_units.isAlive(fight.opponent) || isDeadOrDying(*opponent) ||
            !inMeleeReach(unit.next, opponent->logicalTile())) {
            unit.action = StayAction{};
            stand(unit);
            return;
        }
        const data::MeleeRules& melee = m_unitDefinitions.combat.melee;
        const auto index = static_cast<std::size_t>(unit.type);
        const std::vector<data::UnitCombatTraits>& traits = m_unitDefinitions.combatTraits;
        const std::uint32_t workCount =
            index < traits.size() ? traits[index].workCount[static_cast<std::size_t>(unit.direction)] : 0U;
        const std::uint32_t step = unit.animStep % std::max(workCount, 1U);
        // Only between strikes, so the swing does not turn halfway.
        if (step == 0) {
            unit.direction = directionTowards(positionF(unit), positionF(*opponent), unit.direction);
        }
        // One draw per visit of a pause step; the frame holds while the drawn ticks last.
        if (step != melee.strikeStep && isPauseStep(melee, step)) {
            if (fight.delay == FightAction::kNoDelay) {
                fight.delay = static_cast<std::int8_t>(draw(combat, melee.pauseRandom));
            }
            if (fight.delay > 0) {
                --fight.delay;
                return;
            }
        }
        fight.delay = FightAction::kNoDelay;
        ++unit.animStep;
        if (step != melee.strikeStep) {
            return;
        }
        // Always swung, a miss included; the hit takes the target's facing of this tick.
        const auto targetIndex = static_cast<std::size_t>(opponent->type);
        const auto& groupType = m_unitDefinitions.types.types[targetIndex].groupType;
        const std::int32_t damage = meleeDamage(
            m_unitDefinitions.stats[index], m_unitDefinitions.stats[targetIndex],
            groupType == data::UnitGroupType::Mounted, unit.direction, opponent->direction, melee);
        const bool hit = damage >= draw(combat, melee.hitRoll);
        m_events.emplace_back(MeleeStrike{.attacker = id, .hit = hit, .tile = unit.next});
        if (hit) {
            this->hit(fight.opponent, melee.damagePerHit, unit.owner);
        }
    }

}
