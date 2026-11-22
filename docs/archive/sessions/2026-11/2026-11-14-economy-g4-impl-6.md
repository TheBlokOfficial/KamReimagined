# 2026-11-14: session 97, economy G4 implementation 6

## Scope

G4 slices 17 to 19 of the roadmap queue ([ADR-0020](../../../decisions/0020-economy-g4.md)): the barracks rally point in the
sim, its input and flag, and its scenario vocabulary. Plus three owner-reported UI fixes from earlier slices.

## Done

- **Slice 17** (`a2418b0`): `House::rallyPoint` (optional tile) and command `SetRallyPoint` (variant index 22). The gate
  needs an own complete barracks and a Walk-passable tile in the same walk-connect area as the tile below the
  entrance, or the tile left or right of it, tried in that order; no snapping, no RNG. Setting the tile below the
  entrance unsets the point (Remake keeps "unset" as that tile). A warrior who forms a new 1-man group on leaving the
  barracks is ordered to the point on the same tick; a joiner follows his group. New saved field `Unit::equippedIn`
  remembers the barracks, because the warrior has no `home` and `insideOf` clears when he steps out. Save version 54.
- **Slice 18** (`d5b1b4a`): right-click on the map with an own complete barracks selected sets the point (no march, no
  attack from that press); the refusal sound is an M13 hook comment, since there is no audio yet. Input and gate share
  `World::canSetRallyPoint`. While a barracks is selected and its point is set, GUI sprite 249 is drawn in the owner's
  team colour at the tile centre plus the RX pivot, sorted like a world object, with a dashed line in the flag colour
  from the entrance (new `TerrainRenderer::drawDashedLine`, 8 px on and 8 off, Remake's `$F0F0` with factor 2).
  Research: [economy-g4-rally-flag.md](../../../research/kam-remake/economy-g4-rally-flag.md).
- **Slice 19** (`1648bde`): scenario order `rallyPoint {house, at}`; scenario `barracks_rally.json` sends the first
  warrior to the point and has the second one join his group, which also covers slice 16's group linking.
- **Thought bubbles** (`da86e80`): frames were drawn one slot too far (Remake's `UNIT_THOUGHT_BOUNDS` are 1-based ids),
  showing neighbouring or empty sprites, which made the bubbles jump; the sprite top was bottom-aligned instead of
  footY − 48 + pivotY. The slight translucency stays: `Units_a.rxx` packs the bubble body at alpha 150, the same file
  Remake uses; the owner withdrew the opaque variant.
- **Flat buttons** (`dd6ce96`): no white frame while held; only the coded `down` state draws it, as Remake's
  `TKMButtonFlat`. School queue slots, store and barracks cells were affected.

## Decisions

- Orchestrator: `Unit::equippedIn` as a saved field rather than deriving the barracks at group-forming time.
- Orchestrator: the rally gate tries the three start tiles in the sim too, not only in the input, so a replayed or
  scripted command obeys the same rule.

## Next steps

1. Owner's in-game check: right-click with the barracks selected, the flag and dashed line, a new warrior walking to
   the flag, the bubbles, no frame on held slots. Plus the open checks in the roadmap.
2. **School progress bar starts late.** The owner is certain Remake's bar moves at once, ours after about a second.
   Our progress formula matches Remake's `GetTrainingProgress` (`KM_HouseSchool.pas:293-305`: 0 during the 10 idle
   ticks), and nothing covers the bar. Hypothesis: the moment the unit appears in the training slot differs, e.g.
   Remake moves the queued unit into the WIP slot only when work starts, or the idle phase falls before that. Research
   Remake's queue shift and training start timing against our `school.cpp` and the panel read, then fix.
3. Slice 20 (inn, citizens and recruits). Run a mapping slice first, per the contract.

## State

- Branch `main` at `dd6ce96`, pushed; build without warnings, quick suite 1035/1035 on the merged `main`.
- Not reviewed: `c45fb84..main`, about 23k added lines in `src`.
- About 44 stale agent worktrees in `.claude/worktrees`.
