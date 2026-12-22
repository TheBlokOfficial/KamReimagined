# B-002 diagnosis: march stalls

Read-only diagnosis against `main` at `d03b9000`. Nothing was built or run: tick numbers are derived from code and
data, not observed. Paths are relative to `D:\Projekty\KamReimagined`; `ref:` = `D:\Projekty\kam_remake_ref`.

## Summary

1. **Both anchor scenarios demand something a unit cannot do at its walking speed.** Their descriptions assume about
   6 ticks a tile; infantry take 10 ticks straight and 14 diagonal (the 6 is the cavalry value).
2. **Mountain detour:** the failing deadline is unreachable even on an empty map. The pinned evidence shows no wait at
   all; it is consistent with units that never stopped.
3. **Column pass:** `by: 260` is below the lower bound of a one-wide pass (262). A real excess remains on top (on slots
   after tick 300, a stand of 50+ ticks); its exact chain of causes needs a run.
4. MV2b2 and MV2b3 can clear neither `knownBug`; nor can A1-A4 (step durations do not change).

## Facts the arithmetic rests on

| Fact | Source |
|---|---|
| Infantry speed 24, divisor 240, diagonal 141 %: 10 ticks straight, 14 diagonal; 40 (cavalry) gives 6 and 8 | `assets_src/units/movement.json:2`, `src/data/src/movement_rules.cpp:209-219`, `tests/data/movement_rules_test.cpp:106`, `docs/research/kam-remake/unit-walk.md:15,17` |
| `unit.tile` changes on arrival, not when the step starts | `src/sim/src/unit_walk.cpp:293-295, 456-465` |
| `inside` tests `unit.tile` | `src/content/src/scenario_expect_table.cpp:962-969` |
| An order with `tick: t` is applied in tick t+1 (commands last) and taken in tick t+2 (groups before units) | `tests/data/scenarios/README.md:269-271`, `src/sim/src/world.cpp:991-994`, `src/sim/src/group_order.cpp:800-804` |
| A step frees the old tile and reserves the next at once, so a follower updated later moves in the same tick | `src/sim/src/unit_walk.cpp:520-534` |
| Units update by pool slot, ascending | `src/sim/src/unit_walk.cpp:255-266` |

Ticks below are state ticks, as scenario `at`/`by` use them.

## Trace: march_mountain_detour (order at tick 10)

| Tick | What a member does |
|---|---|
| 11 | Order applied: every member has `pending = Walk`, stands (1 tick) |
| 12 | `takeMemberOrder` calls `walkUnitTo` (`group_order.cpp:711-715`); the first step starts in the same tick |
| 22 / 26 | First arrival, straight / diagonal. Until then `unit.tile` is still the start tile |
| 32 / 40 | Second arrival |
| 42 / 54 | Third arrival: earliest tick a member of the rear row (x = 4) can have `tile.x >= 7` |

- `expect[0]` (`march_mountain_detour.json:35`) wants every member at x >= 7 at tick **41**. The earliest is 42 with
  three straight steps, 54 with three diagonals. It cannot pass whatever the movement code does.
- The `knownBug` text "first row has not left its tile at tick 21" is the normal first step (arrival at 22 at best).
- "Last row still in the block at tick 41, about 45-60 ticks after the order" matches three steps with diagonals
  (inference: the route south round the mountain starts diagonally; not run).
- "Rows set off one after another": from code, a follower waits at most 1 tick when its predecessor has a higher slot.
  Not observed either way; whether any unit fails `stallTicks 30` here is **unverified** (the `knownBug` text reports
  no stall).
- `by: 600` is ample: about 18 tiles plus 5 down and 5 up is roughly 220 ticks of walking.

## Trace: march_column_pass (order at tick 0)

The only tile open at x = 14 between y = 3 and y = 9 is (14,6) (`march_column_pass.json:13-19`).

| Tick | Event |
|---|---|
| 1 / 2 | Order applied / taken; the front member starts (12,6) -> (13,6) |
| 12 | Earliest start of a step into (14,6) |
| 12 + 10k | Earliest start of member k+1 into (14,6): the holder frees it only when its next step starts |
| 122 | Earliest start of the 12th member into (14,6) |
| 132 | It arrives there |
| >= 262 | It arrives on a slot (slots span x = 27..32, so at least 13 more tiles) |

- `by: 260` also needs `orderDone`, checked every few ticks after the last arrival, so the floor is higher still.
- The one way under the floor is some members going round the block (rows 0-2 or 10-12, about 224 ticks). That route
  costs more, so it is not a tie, and walking units add no path cost (`src/sim/src/pathfinder.cpp:67-71`): all twelve
  plan through the pass. Only queue-aware routing changes that, which is the withdrawn lanes.
- Measured by the test's authors: stall of unit #6 at (13,4) reported at tick 122, slots after tick 300 (`:34`). So
  there are roughly 30-40 ticks of excess over the floor and one stand over 30.
- **Not traced:** after about tick 20 the two columns merge, waits pass 10 ticks and side steps draw from the RNG
  (`unit_interaction.cpp:557`), so a hand trace would be guesswork. Which wait below holds unit #6 is unverified.

## Every wait on these paths

`UI` = `src/sim/src/unit_interaction.cpp`. "Count" is the walker's `interactionCount` (the larger of its own and a
walking opponent's for some rows, `UI:65-71`).

| Wait | Length | Source |
|---|---|---|
| Order intake | 1 tick (standing member) | `world.cpp:991-994` |
| Redirect of a walking member | to its next node, up to 9 / 13 ticks, without stopping | `group_order.cpp:718-729`, `unit_walk.cpp:473-475` |
| Predecessor updates later in the tick | 1 tick | `unit_walk.cpp:255-266, 510-513` |
| Vertex in use (diagonal) | until the crossing step ends, up to 14; not counted | `UI:248-255` |
| Tile reserved by a unit not yet on it | under half a step; not counted | `UI:261-286` |
| Idle blocker pushed | pushed at count 1; a few ticks. Nowhere to send it: unbounded, not counted | `UI:325-358` (347-350) |
| Pushed unit itself blocked | 10 counts, then a new tile | `UI:390-409` |
| Head-on exchange | 1 tick, more while the vertex is crossed | `UI:364-385, 648-675` |
| Queue behind a walking mate (no rule applies) | until the tile frees; counted every tick | `UI:627-641` |
| Dodge | tried at count 5, then every 8 | `UI:415-450`, `movement.json:8` |
| Re-route round a **busy** blocker | count 10, then every 50; never for walking mates | `UI:466-505`, `movement.json:9` |
| Side step | count 10, then every 15; moves the tick after | `UI:511-520`, `movement.json:10` |
| Forced exchange by another | allowed once the walker is Waiting, count 40 | `UI:377-381, 633`, `movement.json:11` |
| Terrain re-route | 1 tick | `unit_walk.cpp:492-493` |
| Sent back to slot after a push | next order check | `group_order.cpp:990-1000` |

## Comparison with Remake on the same path

| Point | Remake | Ours | Tag |
|---|---|---|---|
| Ticks per tile | 10 / 14 | same | Observable (`unit-walk.md:17`) |
| Ladder and thresholds | same rows, 0/1/5/10/40 | same | Observable (`unit-walk.md:76-90`) |
| Start delay on a move order | none, all in one tick | 1 tick command-to-take, none per row | Observable (`unit-group-walk-start.md:12-13`) |
| Path cost of walking mates | none | none | Internal (`ref:src/pathfinding/KM_PathFinding.pas`, `unit-group-walk-start.md:28`) |
| Update order inside a hand | newest first, so a rear rank placed later can lose 1 tick per rank | oldest first | Internal (`unit-walk.md:200`) |
| Route cache | a member may follow another's long route | none | Internal (`unit-group-walk-start.md:30`) |

Both floors follow from speed and terrain, so they hold in Remake too (inference; Remake is never run). How long
Remake's merge at the pass stands is unknown.

## Do MV2b2 / MV2b3 cover it, and are they still valid?

**They do not cover B-002.**
- MV2b2 (one tick per row) only adds start delay: the mountain deadline gets further away; the pass floor is unchanged.
- MV2b3 (tie-break) picks among equal-cost routes: no route change makes three steps shorter than 30 ticks or gives the
  pass a second tile. It may change the merge stall in either direction.
- ADR-0040 point 3 "`knownBug` cleared on the anchor scenarios" cannot be met with these expectations, so it must not
  be the trigger for V2 windows (point 4).

**Validity of [mv2-map.md](mv2-map.md):** MV2b1 is already on `main` (`saveAt`, `pendingOrders`:
`scenario_expect_table.cpp:973`). No start delay, `UnitRoute` or route rotation exists yet. Excerpts E2, E3, E6 still
match with line drift of a few lines (`group_order.cpp:611-730`, `pathfinder.cpp:19-22, 213-241`). The save version is
now 94, not 91 (`world_save.hpp:20`); the field reuse argument is unaffected. `group_combat.cpp` (E4) and the churn
estimates were not re-checked. Both slices stay valid as features, not as B-002 fixes.

## Fix: smallest useful slice

No contained **movement** fix is established. What is established is that the anchors are wrong; fix them first, then
decide from measured numbers whether a movement defect remains.

**Slice B2-A, re-base the B-002 anchors** (Content/tests, one `sonnet` agent; size read ~200 / write ~30).

- Goal: the two scenarios fail only for a real stall, with ceilings from a measurement.
- Signatures, C++ call sites: none. No sim change; **save format and state hashes unchanged**.
- Steps:
  1. Run the metrics dump (`tests/content/scenario_metrics_test.cpp`, `[.metrics]`, env `KR_METRICS`, see
     `tools/README.md`) on both files: clear tick, last first step, longest stand, stands >= 10, pushbacks. Add both
     files to the dump's list if it does not take them (not checked).
  2. `march_mountain_detour.json`: find the first tick at which all members satisfy `inside [7,6,29,15]`; set
     `expect[0].at` to it if it is at most **64** (three diagonals, tick 54, plus 10 slack). Above 64, or with a stand
     over 30, keep `knownBug` and report which unit, where and since when: that is a real defect.
  3. `march_column_pass.json`: set `by` = measured clear + 10 %, `stallTicks` = longest stand + 10 (the convention of
     [m1b-baseline.md](m1b-baseline.md)). Floor for `by`: 262. Remove `knownBug`.
  4. Rewrite both descriptions with 10 / 14 ticks a step and the pass floor; drop "about 6 ticks".
- Scenarios and ceilings (numbers not measurable in this diagnosis):

| Scenario | Pin | Floor (derived) | Ceiling |
|---|---|---|---|
| march_mountain_detour | `expect[0].at` | 42 (54 diagonal) | measured, at most 64 |
| march_mountain_detour | `stallTicks` | none | keep 30 if it passes |
| march_column_pass | `by` | 262 | measured + 10 % |
| march_column_pass | `stallTicks` | none | longest + 10 |

- Done when: both pass without `knownBug` (or the remaining one names a measured stall), area tests green.

**If a merge stall remains** (longest stand well over one queue advance, 10-20 ticks): a follow-up diagnosis with a
run that logs, per tick, unit #6's tile, status, count and the deciding row from tick 80 to 130. Only that shows
whether a local rule (for example a fairer pick at the mouth) helps. Do not design it before the log.

## Owner decision

**Yes.** The thresholds state what a march should look like. Recommendation: accept B2-A (the targets were computed
from a wrong walking speed), re-word B-002 to the part that survives the measurement, and ask the owner to re-check the
two situations in game, since the original complaint (2026-11-03) predates MV1. If the owner wants the pass cleared
faster than one unit per tile-step, that is queue-aware routing or a wider formation change, not a bug fix.

## Confidence

| Claim | Confidence |
|---|---|
| Mountain `expect[0]` unreachable | high (arithmetic from code and data) |
| Pass `by: 260` below the floor while all use the pass | high |
| MV2b2/b3 cannot clear either marker | high |
| Mountain has no real stand | medium, needs the run |
| Pass excess and 50-tick stall are a real merge effect | medium that it exists (reported in the test), low on its cause |
