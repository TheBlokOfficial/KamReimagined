# 2026-11-12: session 88, G3 implementation 6 (owner bugs, hand-over timing, #8d, #9)

## Done

- **Site delivery** (`fix/sim-site-delivery-same-tick`): the serf stood one tick at a site's door holding the ware
  (facing north, so the ware was hidden), then handed over. He now hands over in the arrival tick, as
  `KM_UnitTaskDelivery.pas:472-480`. Design note row L5 pinned.
- **Road drag flicker** (`fix/game-road-drag-flicker-2`, `game` only): `GameInput` keeps the tiles of queued
  `AddFieldPlan`/`RemoveFieldPlan` commands until the sim runs them; the cursor shows Block and the ground decals draw
  the plan (or hide it for an erase) in the frame of the drag.
- **Hand-over timing audit** against Remake, `docs/archive/recon/handoff-timing-recon/` (field work, ware transfers). Field
  effects and the ware showing in hands already matched (corn: stubble at E, corn in hands at E+1, as Remake). The
  mismatch class was house entry: our task ran a tick after the unit hid. Fixed (`fix/sim-house-entry-same-tick`):
  `finishEntry` returns true and `updateUnit` re-runs the unit's task in that tick. Serfs take and put wares a tick
  earlier, a field worker's product lands at hide+1, GoHome enters a tick earlier. Seven scenarios and one delivery
  test moved by exactly the predicted ticks (listed in the merge `9bdd079`).
- **8d**: mission import reads `cropField` from the field registry (`m_fieldTiles`); look-based `isField` stays for
  plan checks and `ADD_FIELD`, matching Remake's script semantics.
- **9a-1** data: `FieldWork::workAnimation` and `walkBackRetarget`, Work1/Work2 frame counts, the farm entry in
  work_plans.json. **9a-2** sim: `planFarmWork` (one pool, near list first, cut dropped at 5 corn), arrival re-check,
  cut→sow retarget (`WorkTask::retarget`, save version 47), cut and sow effects, W4 facing. **9b** scenarios
  `farm_harvest` (cut 183, corn in house 237) and `farm_sow_only_full`; scenario `houses[].wares` can fill output slots
  (`World::addOutputWares`).
- **Fisherman research** for #11 (`docs/research/kam-remake/fisher-trip.md`) and the design note's fish rows.
- Contract: Remake research must give tick sequences for every hand-over visible on two things.

## Open

- Owner checks in game: farmer, site delivery, road drag, mission fields.
- Leftovers moved to the backlog (Economy, "Hand-over timing leftovers"): M5 builder hand-over hold, scenario
  vocabulary for carried ware and site ware count, the retarget scenario, `woodcutter_shared_tree`.
- Many old `.claude/worktrees/agent-*` checkouts remain, including this session's; `agent-ae7ece24100acecee` could
  not be removed earlier (permission denied).

## Next sessions

1. #10 vintner: mapping slice first (farm code in `house_work.cpp` `planFarmWork` is the model; wine fields in the
   registry, `FieldAction::Wine`, vineyard key `vineyard`, id 27, shares the farmer), then sim + data, then scenarios.
2. #11 fisherman: the work is three animations in sequence (Work1 13 ticks, Work2 loop 10·n, Work 15), so
   `workAnimation` per kind needs a phase list; rest 50 ticks after the trip. The backlog's `animStep` reset between
   work phases belongs here.

## State

- `main` pushed. Quick suite green on every merged branch (1010 after 8d). Not reviewed: `c45fb84..main`, about
  19,500 added lines in `src`.
