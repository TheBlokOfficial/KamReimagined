#include <kr/sim/combat_detect.hpp>
#include <kr/sim/combat_fight.hpp>
#include <kr/sim/combat_policy.hpp>
#include <kr/sim/occupancy.hpp>
#include <kr/sim/unit_kind.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <variant>
#include <vector>

// The FightAction, melee (ADR-0011 pkt 5, combat.md E5) and ranged (pkt 6, E7); research combat-fight.md
// §2-§6.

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

        void releaseVertex(VertexOccupancy& vertices, FightAction& fight) noexcept {
            if (fight.vertexKind != 0) {
                vertices.release(fight.vertex, static_cast<VertexOccupancy::Diagonal>(fight.vertexKind - 1));
                fight.vertex = {};
                fight.vertexKind = 0;
            }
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
        // KaM Remake DoSetAttackingUnit: the group's help keeps a member on the enemy it fought.
        if (auto* order = std::get_if<MemberOrderTask>(&unit.task)) {
            order->attackingUnit = enemyId;
            // combat.md E14: a warrior ends a house attack (the group gives it again); after a civilian the
            // attack resumes with its march, due at once. Shooters ignore enemies during the attack.
            if (order->current == MemberOrder::AttackHouse && !isRangedUnit(*this, unit)) {
                if (isWarrior(*this, *victim)) {
                    order->endHouseAttack();
                } else {
                    order->houseAttackPhase = 0;
                    order->houseAttackTick =
                        m_tick - std::min<std::uint32_t>(m_tick, m_unitDefinitions.walk.attackHouseRetry);
                }
            }
        }
        unit.direction = directionTowards(positionF(unit), positionF(*victim), unit.direction);
        releaseFightVertex(unit);
        unit.action = FightAction{.opponent = enemyId};
        unit.animStep = 0;
        // ADR-0011 pkt 6: a shooter back in a fight within a cycle of its last shot reloads on from where
        // that shot left it, so leaving and entering fights does not shoot faster.
        if (unit.lastShotTick != 0 && isRangedUnit(*this, unit)) {
            const data::RangedUnitRules* rules = rangedRulesOf(*this, unit);
            const std::uint32_t cycle = fightCycle(*this, unit);
            const std::uint32_t sinceShot = m_tick - unit.lastShotTick;
            if (rules != nullptr && sinceShot < cycle) {
                unit.animStep = (rules->firingStep + sinceShot) % cycle;
            }
        }
        // A vertex in use along the other diagonal ends the fight in its first update instead.
        static_cast<void>(
            holdFightVertex(unit.next, std::get<FightAction>(unit.action), victim->logicalTile()));
        // The attacker is busy by now, so the victim's answer does not call it back.
        if (enemyId != m_updating) {
            checkForEnemy(enemyId, *victim, combat);
        }
    }

    bool World::holdFightVertex(TilePos from, FightAction& fight, TilePos target) noexcept {
        const bool diagonal = inMeleeReach(from, target) && from.x != target.x && from.y != target.y;
        const TilePos vertex = diagonal ? VertexOccupancy::vertexOf(from, target) : TilePos{};
        const VertexOccupancy::Diagonal way = VertexOccupancy::diagonalOf(from, target);
        const auto kind = static_cast<std::uint8_t>(diagonal ? static_cast<std::uint8_t>(way) + 1 : 0);
        if (fight.vertexKind == kind && (kind == 0 || fight.vertex == vertex)) {
            return true;
        }
        if (kind != 0 && !m_vertexOccupancy.canHold(vertex, way)) {
            return false;
        }
        releaseVertex(m_vertexOccupancy, fight);
        if (kind != 0) {
            m_vertexOccupancy.hold(vertex, way);
            fight.vertex = vertex;
            fight.vertexKind = kind;
        }
        return true;
    }

    void World::releaseFightVertex(Unit& unit) noexcept {
        if (auto* fight = std::get_if<FightAction>(&unit.action)) {
            releaseVertex(m_vertexOccupancy, *fight);
        }
    }

    void World::endFight(Unit& unit) noexcept {
        releaseFightVertex(unit);
        // Research §2, the end of a fight: a member's shooter turns back to its order's facing, which also
        // lets it search again (rangedMaySearch); an order with no facing (S9) leaves it facing as it is.
        if (const auto* order = std::get_if<MemberOrderTask>(&unit.task);
            order != nullptr && !order->faceAny && isRangedUnit(*this, unit)) {
            unit.direction = order->faceDir;
        }
        // Unlocked, like KaM Remake's SetActionStay, so the unit may engage again at its next check.
        unit.action = StayAction{.ticksLeft = m_unitDefinitions.combat.fight.afterFightStay, .locked = false};
        stand(unit);
    }

    void World::updateFight(EntityId<Unit> id, Unit& unit, FightAction& fight, core::RandomStream& combat) {
        const bool ranged = isRangedUnit(*this, unit);
        const data::MeleeRules& melee = m_unitDefinitions.combat.melee;
        const auto index = static_cast<std::size_t>(unit.type);
        const auto cycleLength = [&] { return fightCycle(*this, unit); };

        // Research §5 conditions 1-6; the fighter stands on its node, so next is its position. A ranged
        // enemy is never a neighbour, so condition 6 holds for it at once.
        const auto engaged = [&](EntityId<Unit> opponentId, const Unit* opponent) {
            if (opponent == nullptr || !m_units.isAlive(opponentId) || isDeadOrDying(*opponent) ||
                !isVisible(*opponent) || !isEnemy(*this, unit.owner, opponent->owner)) {
                return false;
            }
            if (ranged) {
                return withinRangedRange(*this, unit, opponent->logicalTile()) &&
                       m_fog.isVisible(unit.owner, opponent->next);
            }
            return inMeleeReach(unit.next, opponent->logicalTile()) &&
                   m_terrainState.passability().canStepDiagonal(unit.next, opponent->logicalTile());
        };
        const Unit* opponent = m_units.get(fight.opponent);
        if (!engaged(fight.opponent, opponent)) {
            // Unlocked for the search only, or findEnemy would pass over the busy fighter.
            fight.locked = false;
            const std::optional<EntityId<Unit>> enemy = findEnemy(*this, id, combat);
            if (!enemy) {
                endFight(unit);
                return;
            }
            notePickedFight(unit, *enemy);
            fight.locked = true;
            fight.opponent = *enemy;
            fight.delay = FightAction::kNoDelay;
            opponent = m_units.get(*enemy);
            if (ranged) {
                // Research §4: the shooter turns at once and aims anew from its next step 0; the cycle runs
                // on.
                unit.direction = directionTowards(positionF(unit), positionF(*opponent), unit.direction);
            } else if (unit.animStep % cycleLength() <= melee.strikeStep) {
                // A strike not dealt yet starts over against the new enemy; after it the cycle ends as it
                // was.
                unit.animStep = 0;
            }
        }
        const std::uint32_t step = unit.animStep % cycleLength();
        // Only between strikes, so the swing does not turn halfway.
        if (step == 0) {
            unit.direction = directionTowards(positionF(unit), positionF(*opponent), unit.direction);
        }
        if (ranged) {
            updateRangedFight(id, unit, fight, step, combat);
            return;
        }
        // An incompatible vertex ends the fight without a search (research §9).
        if (!holdFightVertex(unit.next, fight, opponent->logicalTile())) {
            endFight(unit);
            return;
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
        if (step == 1) {
            // Remake tells the attacker's hand too when it fights a warrior (KM_UnitActionFight.pas:284).
            const bool warrior = isWarrior(*this, *opponent);
            const bool attackerWarrior = isWarrior(*this, unit);
            m_events.emplace_back(HandAttacked{.owner = opponent->owner,
                                               .kind = warrior ? AlertKind::Troops : AlertKind::Citizens,
                                               .tile = opponent->logicalTile()});
            m_events.emplace_back(UnitAttacked{.victim = fight.opponent,
                                               .attacker = id,
                                               .victimHand = opponent->owner,
                                               .attackerHand = unit.owner,
                                               .victimWarrior = warrior,
                                               .attackerWarrior = attackerWarrior});
            if (warrior) {
                m_events.emplace_back(
                    HandAttacked{.owner = unit.owner, .kind = AlertKind::Troops, .tile = unit.next});
                m_events.emplace_back(UnitAttacked{.victim = id,
                                                   .attacker = fight.opponent,
                                                   .victimHand = unit.owner,
                                                   .attackerHand = opponent->owner,
                                                   .victimWarrior = attackerWarrior,
                                                   .attackerWarrior = true,
                                                   .reciprocal = true});
            }
        }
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

    void World::updateRangedFight(EntityId<Unit> id, Unit& unit, FightAction& fight, std::uint32_t step,
                                  core::RandomStream& combat) {
        const data::RangedUnitRules* rules = rangedRulesOf(*this, unit);
        // No melee strike at its range either.
        if (rules == nullptr) {
            endFight(unit);
            return;
        }
        // One draw per cycle: a zero draw stays 0 until the shot, so a later step 0 of the same cycle does
        // not draw again (research §3.2). The aiming ticks hold frame 0.
        if (step == 0 && fight.delay == FightAction::kNoDelay) {
            fight.delay = static_cast<std::int8_t>(rules->aimMin + draw(combat, rules->aimRandom));
        }
        if (fight.delay > 0) {
            --fight.delay;
            return;
        }
        if (step == rules->aimSoundStep) {
            m_events.emplace_back(RangedAim{.unit = id, .type = unit.type});
        }
        if (step == rules->firingStep) {
            // A shot that cannot fly (no intercept, a full pool) still ends the cycle's aim (ADR-0011 pkt 1).
            static_cast<void>(fireProjectile(id, fight.opponent, rules->projectile));
            fight.delay = FightAction::kNoDelay;
            unit.lastShotTick = m_tick;
        }
        ++unit.animStep;
    }

}
