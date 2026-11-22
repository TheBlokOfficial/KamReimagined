# 2026-11-14: session 92, economy G4 implementation 1

## Scope

G4 slices 1 to 4 of the roadmap queue ([ADR-0020](../../../decisions/0020-economy-g4.md)): data, today's scenario
vocabulary, the school in the sim and the school page.

## Done

- **Slice 1** (`400c845`): unit rules (hungry, death thought, inn, feed, trained and start condition as per-mille,
  decay period), warrior `equip` lists, school `trains` and `trainPhases`, barracks `equips`, inn slots and meal
  timing, `foodRestore` on food wares, with loader checks. The barracks keeps `accepts: arms` (the arms group is
  exactly the 11 warfare wares), so its `inputs` are unchanged.
- **Slice 2** (`2413cf6`): scenario placement `units[].condition`, `groups[].condition` / `conditions`; unit
  `condition`, `conditionMin/Max`; group `conditionMin/Max`; count subjects `units` and `groups` with optional `owner`
  and `in`. A group counts as the type of its first living member and lies in `in` by that member's tile.
- **Slice 3** (`ab7cfa4`): `SchoolEnqueue` (with `moveTo` encoded but treated as none until slice 5), the six-slot
  queue with `trainingStart`, the start check on enqueue, gold landing and graduation, 164-tick training, graduate
  created inside via `World::spawnInHouse`, `RngDomain::StartCondition`, `Unit::conditionPhase`, `UnitTrained`, save
  version 50. A general exit rule in `updateUnit` (before `updateGoHome`) lets any free unit inside a house that is not
  its home step out; the barracks reuses it. One existing step-in/step-out test was adapted to it.
- **Slice 4** split in two: 4a (`8c4a5aa`) `SetUnitChoice` with per-hand school and barracks choices in sim state,
  default the first list entry, save version 51; 4b (`e9da536`) the school page (chooser, scroll, name, train button:
  LMB 1, RMB or Alt fills; RMB on the arrows jumps to the ends), with the clicked choice shown at once through a
  pending value in `GameInput`.

## Decisions

- Orchestrator: the thought sprite ranges of X3 move from slice 1 to slice 9, beside their consumer.
- Orchestrator: the Remake hidden-gold lookup (S4, ADR Open) is left to the review session. Remake keeps the reserved
  gold in stock and hides it from offers (`KM_HouseSchool.pas:152-158,235-238`); whether its demand counts it was not
  found. Our demand reads the physical stock as S4 specifies.
- Orchestrator: a graduate's start-condition nonce is the creation tick E; its `conditionPhase` is
  `trainingStart mod decayPeriod`.
- Orchestrator: the school page sits 6 px above Remake's rows to fit the panel box; unchecked in game.

## Next steps

1. The owner checks the school in game (roadmap "Do sprawdzenia w grze teraz") and the G3 houses with trained workers.
2. Slice 5 (school remove and move, sim) after a mapping slice; `scratchpad` maps of slices 3 and 4 are not kept, so
   the mapping starts from `docs/archive/recon/economy-g4-recon/code-map.md` and `src/sim/src/school.cpp`. Slice 5 confirms
   the displaced trainee against `KM_HouseSchool.pas:180-209` (note §12).
3. Then slices 6 to 8 (school vocabulary, page progress and queue icons, slot input).

## State

- Branch `main`, all slices merged and pushed; quick suite green after each.
- Not reviewed: `c45fb84..main`, about 19.6k added lines in `src` before this session plus roughly 0.9k from it.
