# 2026-11-14: session 94, economy G4 implementation 3

## Scope

The three school-page issues the owner found in game, then G4 slice 9 (thought bubbles) of the roadmap queue
([ADR-0020](../../../decisions/0020-economy-g4.md)).

## Done

- **School page layout** (`3f44ee4`): the school block keeps Remake's offsets (the 6 px lift is gone, so the buttons
  end at y 338, past the 332 px page, as in Remake; the toolkit neither clips nor hit-tests against the page). On the
  school page the needs caption sits at 76+2 and the gold row at 76+21, clear of the trainee button at 76+48. The side
  unit scrolls draw disabled (a third of the brightness), as Remake's (`KM_GUIGameHouse.pas:394-395`).
- **School bar** (`1489f09`): 0 in the last 9 ticks too, as Remake. Deviation #39 is withdrawn: Remake's idle state
  clears the work phases (`KM_Houses.pas:2447-2454`), so its bar is 0 in the first 10 ticks (the new unit's opening
  stay, `KM_Units.pas:1275-1277`) and the last 9; no stale 80%. Remake's bar drawing (`KM_RenderUI.pas:366-406`) matches
  ours, rounding included. S7 in the design note is corrected.
- **Slice 9** (`3b30e08`, `5de0ef2`, merge `cf6de9b`): `UnitThought` gains Build, Stone, Wood, Eat, Death (stored
  values stay ≤ Home, no save bump); inline `shownThought(unit, rules)` in `unit.hpp` (T1; None for animals);
  `render.thoughts` in `units.json` (frames 8, first id per thought) with a validating loader; `addThought` in
  `unit_sprites.cpp` draws after the body at sort key + 4 fifths with no unit id. Sprite ids 6250.. verified against
  the real `Units.rxx`: seven 8-frame cycles of 16–18 × 19–23 px bubbles in 0-based slots.

## Decisions

- Orchestrator: the owner's "bar starts late" has no cause in Remake's code or render; both games hold 0 for the first
  10 ticks. Left for the owner's in-game check.
- Orchestrator: the centre scroll's "blocked unit" dimming (`KM_GUIGameHouse.pas:1439`) is skipped, as we have no
  blocked unit types yet.
- Orchestrator: animals show no thought (C1: they have no condition).

## Next steps

1. Owner's in-game check: the school page (rows, greyed scrolls, bar start and end), `?` over homeless citizens, the
   house bubble over units walking home, serfs' random `?`.
2. Slice 10 (unit panel: single unit selection, condition bar). Run a mapping slice first, per the contract.

## State

- Branch `main` at `cf6de9b`, pushed; quick suite 1033/1033.
- Not reviewed: `c45fb84..main`, about 21k added lines in `src`.
