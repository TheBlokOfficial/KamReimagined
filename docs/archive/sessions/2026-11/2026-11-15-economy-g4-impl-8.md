# 2026-11-15: session 99, economy G4 implementation 8

## Scope

G4 slices 20–23 of the roadmap queue (the inn, [ADR-0020](../../../decisions/0020-economy-g4.md) §9, rows I1–I11 of
[economy-g4-people.md](../../../design/economy-g4-people.md)), plus two owner reports: the school page caption gap and an
inn that could not be built. The session stopped at the 150k context notice, before slice 24.

## Done

- **Slice 20** (`f2311cc`): citizens and recruits eat. `updateEat` runs before `updateGoHome`, a resting worker calls
  `startEat`, death and `destroyHouse` free the seat, load checks `eatTaskHolds` and `innSlotsHold`, save version 55.
  `tests/sim/inn_test.cpp` covers a save/load round trip mid-meal.
- **Slice 21** (`658538a`): serfs and builders eat (I1–I3, I8). Per-unit updates run before builder assignment and
  logistics in a tick, so both passes call `sendToEat` first and a hungry unit that finds an inn takes no new job; a
  hungry serf takes no follow-up delivery; a serf delivering into an inn with food and a seat starts eating on the
  delivery tick.
- **Slice 22** (`215d9b8`): eaters drawn at the inn (I11). The per-food facing is data (`eaterFacing` in the inn block
  of `houses.json`). Eaters stand at the entrance tile's feet plus the slot offsets, sort by the bottom of that tile row
  (no render change), and are not selectable.
- **Slice 23** (`299af03`): scenario keys `eaters` (house) and `eatingIn` (unit), scenarios `inn_serf_eats.json` and
  `inn_no_food.json`. A probe run seated the serf around tick 56–60 and let it out around 285–290 (two 116-tick meals).
- **School caption** (`e8d7f0d`): the caption above the gold row stood 6 px too low (gap 13 px, Remake 19 px per
  `KM_GUIGameHouse.pas:370-372`); fixed in `src/ui/src/house_panel.cpp`.
- **Inn not buildable on TSK20**: no code defect. `TSK20.dat` blocks the inn (`BLOCK_HOUSE 27`) and `TSK20.script`
  calls `LockBuildings(0)`, then `TraditionalUnlock` on every built house (school → `HouseUnlock(27)`). We run no
  mission scripts (`economy-recon/g2-5-locks-map.md:22`), so the inn stays Blocked. Built and mission-placed houses
  do unlock released types (`world.cpp:618`, `:631`). Whether to add a stand-in before phase 4 is the owner's call.

## Known and unverified

- A hungry builder with no reachable inn runs the house scan every tick; slice 29 revisits the no-inn loop.
- `sendToEat` can call `leaveHouse` inside the logistics and builder passes, so a step may start after `updateUnits`,
  as a command does.
- Eat animation frames for citizen and serf records in `unit.dat` are not checked; an empty loop draws nothing.
- Eater sort key: the inn's real sprite bottom was not measured; if the inn overdraws its eaters, expose
  `houseSortKey` from render.

## Next steps

1. Slice 24 (feed order with minimal delivery): rerun the mapping slice (spec feeding rows and ADR-0020's 24/27 split,
   group command dispatch, delivery demand with a unit target as for builders, food restore data, save version), then
   one opus implementer.
2. Owner's in-game check: the inn and eaters, the school caption, the inn build button on a fresh build.

## State

- Branch `main` at the session-end commit, pushed; quick suite green on every merged branch (1038 tests).
- Not reviewed: `c45fb84..main`, about 24k added lines in `src`.
