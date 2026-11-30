# Command feedback recon: showing orders before the simulation applies them

Pinned to commit `d6a1547`. Question: which player commands can the client show at once (optimistic UI, client-side
prediction) while the simulation stays authoritative and the view snaps back when it rejects a command.

**Queue today.** The command queue is `World::m_pending` in `sim`, saved, hashed and exposed as
`World::pendingCommands()` (`world.hpp:125,1338`, `world.cpp:800-805,937-949`); `GameSession::enqueue` only forwards
(`game_session.hpp:65`). In normal play a command shows one tick late; during the active pause
([#59](../deviations.md#d59)) it shows at resume.

**Existing client overlay.** `GameInput::m_queuedPlans` holds `QueuedPlan{tile, kind}` for `AddFieldPlan` and
`RemoveFieldPlan` only, cleared when `tickCount() > m_queuedTick`, so it survives pause (`game_input.cpp:221,711-725`,
`game_input.hpp:156-160`). It is lost on load. House plans and group orders have nothing.

**Stale panel clicks.** Every panel toggle computes its new value from live `sim` state (`game_input.cpp:333-425`).
During pause a second click reads the same stale state: absolute commands (`SetRepair`, `SetHouseAccept`,
`SetDeliveryMode`, `SetWoodcutterMode`, `SetBarracksRecruitAccept`) repeat the same value, `SetClosedForWorker`
double-toggles, and deltas (`SetWareOrder`, `SetMarketAmount`) show nothing while each click adds a delta. This is the
owner's storehouse ware-block observation.

## Classification of the 34 command kinds (`command.hpp:262-269`)

| Class | Commands | View |
|---|---|---|
| (a) fold into panel state | `SetRepair`, `SetClosedForWorker`, `SetDeliveryMode`, `SetHouseAccept`, `SetHouseTakeOut`, `SetBarracksRecruitAccept`, `SetWoodcutterMode`, `SetWareOrder`, `SetMarketAmount`, `SetMarketWares`, `SetWareDistribution`, `SetUnitChoice`, `SetRallyPoint` | panel shows the intended value |
| (a2) needs sim logic, skip | `SchoolEnqueue`, `SchoolRemove`, `SchoolMove`, `EquipWarriors` | after the tick |
| (b) ghost or marker | `PlaceHousePlan`, `RemoveHousePlan` (field plans done), `OrderGroupWalk`, `AttackUnit`, `AttackHouse` | ghost plan, target marker |
| (c) not worth it | terrain edits, `Halt`, `Storm`, `Feed`, `Split`, `Link`, `Formation`, `DemolishHouse` | after the tick |

Not verified: whether the ratio slider of `SetWareDistribution` keeps its own value during pause.

**Failure.** The `sim` drops a command for a foreign or dead house, an unfinished house, a market with trades left, a
bad slot, an unreachable rally tile or a taken tile. The overlay entry leaves the queue at that tick and the view
snaps back to `sim` state. Deltas are clamped in the fold to the same `0..kMax` as the `sim`.

## Remake

- Observable: single player executes a command in the same frame, so a ware block shows at once
  (`KM_GameInputProcess_Single.pas:32-33`).
- Internal: multiplayer delays commands (`KM_GameInputProcess_Multi.pas:47`) and mirrors only a few values locally
  (`KM_Hand.pas:124`, the UI keeps a local value against the delay). Store flags are relative toggles
  (`KM_GameInputProcess.pas:1033`) and can invert on a stale panel; ours are absolute. No prediction pattern to adopt.

## Proposed mechanism

One read-side `PendingView` in `game`, built each frame from `World::pendingCommands()` for the local hand: absolute
commands folded last-write-wins, deltas by clamped sum, plus ghosts for class (b). Panels and click handlers read
through it instead of `sim::House` fields, which also fixes the stale second click, and nothing is stored twice. It
survives save and load because `m_pending` is saved (`save_file.cpp:244`, `world_save.cpp:388`); `m_queuedPlans`
becomes a view of the same queue. The fold runs always, in normal play too, which removes the one-tick flicker. For
multiplayer only the moment an entry drops changes (after the executing tick is confirmed). One test applies the queue
to a `World` and compares with the fold, to guard drift.

## Recommendation

Slice CF1, ~250 lines in 3–4 files (`pending_view.hpp/.cpp`, handlers and panel reads in `game_input.cpp`, one test):
store ware block and take-out first, then `SetRepair`, `SetWareOrder`, `SetClosedForWorker`, `SetDeliveryMode`,
`SetWoodcutterMode`, `SetBarracksRecruitAccept`; market commands, `SetWareDistribution`, `SetUnitChoice` and
`SetRallyPoint` add ~80 lines. IG1c (~200) builds house-plan and march or attack ghosts and the queue check on the same
view and absorbs `m_queuedPlans`, so CF1 extends IG1c and goes first.
