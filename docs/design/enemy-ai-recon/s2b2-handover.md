# S2b-2 handover: AI attack-response pass

Branch `feat/ai-s2b`, after `fa43993` (S2b-1: group expectation `attacking`, scenario `attacking_order_target.json`).
No production code of S2b-2 is written yet; the previous agent stopped on its context budget after mapping.

**Done.** Nothing in `src/ai`. Mapping below is current at `fa43993`.

**Where it goes.** `src/ai/src/classic_controller.cpp:62-67`, `ClassicController::update`: add a private
`respondToAttacks(view, sink)` (declare in `src/ai/include/kr/ai/classic_controller.hpp` next to
`fillDefencePositions`, `:56`) and call it before the `isClassicCycleTick` early return. No new state, so
`kStateVersion` stays 2 (`classic_controller.cpp:14`).

**Inputs, all on `sim::PlayerView` (`src/sim/include/kr/sim/player_view.hpp`).**

- `forEachAttackOnOwn(visit)` `:68`: `UnitAttacked` (`src/sim/include/kr/sim/world_event.hpp:269`; fields `victim`,
  `attacker` (empty when the hand does not know it), `victimHand`, `attackerHand`, `victimWarrior`,
  `attackerWarrior`, `reciprocal`). Include `kr/sim/world_event.hpp` in the .cpp.
- Victim's group: `forEachOwnUnit` gives `const Unit&` with `group`; attacker's tile: `forEachKnownEnemyUnit` gives
  `const Unit&` with `tile` (the view has no single-unit getter; collect once per pass).
- `groupInFight(id)` `:62`, `leaderTile(id)` `:57`, `canGroupWalkTo(id, tile)` `:59`; group fields via
  `forEachOwnGroup` (`order`, `orderKind`, `orderTile`, `offenders`, `targetUnit`; `src/sim/include/kr/sim/group.hpp:28-64`).
- Order: `sink.issue(sim::OrderGroupAttackUnit{.group = g, .target = attacker})` (`command.hpp:64-68`); the world
  rejects it for a melee group in a fight (`group_order_gate.cpp:5-17`) and for an unknown attacker.

**Rules (s2-map.md rows 11, 14-16; Remake `KM_UnitGroup.pas:1218-1230` read).**

1. Skip an event whose `attacker` is empty (fog, orchestrator decision) or `!attackerWarrior` (one-line comment:
   untestable until towers exist, no non-warrior attacker in the sim).
2. Victim's group: if `victimWarrior`, the victim's group is alive, `!groupInFight`, and
   `canGroupWalkTo(group, attacker tile)`: order attack on the attacker.
3. Every holder in `m_positionGroups[i]` that is idle to AI: `order == None`, or `order == WalkTo` and
   (`orderKind` is `Ai` or `Halt`, or `diagLength100(leader, orderTile) < 200`); and `!groupInFight` and
   `offenders.empty()`; and `diagLength100(leaderTile, attacker tile) <= m_setup.defence[i].radius * 100`
   (the group's current place, not the defence point, so not `isWithinDefenceRadius`): order attack.
4. One order per group per pass (first event in event order wins); skip a group whose order is already
   `AttackUnit` on that `targetUnit`. No leash, release or `m_responding` (S2c).

**Scenarios** (`tests/data/scenarios/ai_*.json`; model `ai_defence_walks_to_position.json`, keys in s2-map.md
section 4): an enemy human group ordered with `attackUnit` onto an AI group; expect the victim's group
`attacking` the enemy group; a second AI holder within radius `attacking` it; a third outside radius `orderDone: true`.
Command latency: issued after tick T, applies at T+1. Run with `KR_KAM_REMAKE_DIR` set; single shards with
`kr_content_tests.exe "*part N of 6"` (Catch2 splits names on commas).

**Remaining.** Code (~80-120 lines), the three scenarios, format, `tools/check.ps1 -BuildDir build/s2b`, commit.
