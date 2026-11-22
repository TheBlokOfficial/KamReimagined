# Design review: economy G4, people

Subject: [economy-g4-people.md](../../design/economy-g4-people.md) (uncommitted version, 2026-11-14), input to the G4 ADR.
Criteria: contract, Notes "Design review". Sources: research SC, BR, CD, IN, WF, UI (excerpts where a number or a tick
sequence was checked), code map CM (`313b57b`), [ADR-0002](../../decisions/0002-simulation-core.md) §3 and §5,
deviation row #37. Remake code and our source not read.

Result: **approve with fixes.** 55 elements: 46 keep (11 of them "keep + fix"), 1 replace, 4 open; the slice list
needs reordering and splitting (findings 1 to 4) before the ADR. "keep + fix" means the element stays and the note needs
the stated correction.

## 1. Findings, by severity

**1. Major: vocabulary slices depend on later sim slices** (§10 slices 1 and 7; Internal; replace). Slice 1 translates
`schoolEnqueue` into `sim::SchoolEnqueue` and evaluates `schoolQueue` and `training`, but slice 2 creates that command
and those reads. Slice 7 needs `EquipWarriors` (slice 11), `SetRallyPoint` (13), `OrderGroupFeed` (17), inn slot reads
(14) and the barracks recruit list (8). As ordered, neither slice can build. Fix: keep an early vocabulary slice only for
what exists today (`units[].condition`, `groups[].condition`, unit `condition*`, unit count by type and area: CM §1 says
`insertUnit` already takes a condition). Then add one small vocabulary slice per feature in the same session as the sim
slice that adds its command or read, running alongside that feature's UI slice. The school order becomes: data slice
(finding 3) alongside the school sim, then the school page alongside the school vocabulary. The owner still checks G3's
houses on any map after the second merge, not the third.

**2. Major: warriors starve before they can be fed** (slices 16 to 18, C1, C6; Observable; replace). Slice 16 turns on
decay for every unit, warriors included (C1), but feeding lands in slices 17 and 18. Warriors never use the inn (I1). Most
missions have troops at 1350..1890, so they all die about 25 minutes into any test between those merges: the same harm C6
prevents for citizens. Fix: widen C6 to "decay is never merged before both the inn and warrior feeding work", and move
slices 17 and 18 before 16 (they only need `foodRequested` and the demand; the refill is visible on the group bar that
already exists, CM §4). Alternative: slice 16 skips warriors and slice 18 turns their decay on.

**3. Major: slices 2, 14 and 16 exceed the size rule** (§10; Internal; replace). Slice 2 also needs X3 data (`trains`,
phase lengths, loader checks in `data`), the spawn-in-house `World` API and the C2 start draw in `sim`. The draw is listed
in slice 16, yet slice 2's graduates need it. That makes 6+ files in two subsystems. Slice 14 also needs the serf and
builder idle hooks, `deliver.cpp` for I3 and logistics for "no follow-up delivery when hungry" (I2): 6+ files, and over
300 lines. Slice 16 spans `sim` (decay, death, walk-out task), `game` (`mission_units.cpp` draw) and `ui` (unit panel).
Fix: (a) one data slice up front with all of X3 and its loader checks (`data` only, ~150 lines, can run in parallel with
the school sim); (b) slice 2 gets the sim-side start-condition function and its `RngDomain`, and slice 16 only switches the
mission importer to it; (c) split 14 into 14a (citizens and recruits: `EatTask`, slots, choice, meals, restore, I7, I9) and
14b (serfs and builders: idle hooks, I3, I2 follow-up rule); (d) split 16 into decay plus death, and the hungry walk-out
task (I8). The unit panel bar moves out (finding 4).

**4. Major: condition is invisible when the inn lands** (C5, slices 14 and 16; Observable; keep + fix). CM §1 already
answers C5's open question: condition is read only by the group panel, so there is no unit panel bar. Without it the owner
cannot see the restore of slice 14 or the decay of slice 16. That breaks the contract's slice order: a sim slice comes
after the UI that shows it. Fix: close C5 as "missing" and add a UI slice for the unit-panel condition bar
(condition / 2700, `ConditionBar_Unit`), placed before slice 14 (for example right after slice 6). It reads existing state,
so it has no sim dependency.

**5. Major: the removed zero-tick passes are undeclared, and the planned scenario would fail** (I5 tick sequence, §2
arrival row, I8; Observable at tick level; open). The note removes Remake's tick per task phase in three places:
- Inn visit: IN §2 runs each phase "the tick after the previous action finishes". So entering, taking the slot and each
  skipped food check cost a tick each, up to about 5 ticks per visit. The eater shows at the table 1 to 2 ticks later and
  leaves up to about 3 ticks later.
- School graduate: SC §3 "Out" says the task ends the tick after arrival and only then runs the idle logic, a 1-tick stand
  on the street tile. The note runs the idle logic on the arrival tick and does not mention the difference.
- Hungry walk-out loop (I8): IN §1 restarts the loop "next tick"; the hand-over rule restarts it on the same tick.

None of these is a stand tick by the session-88 rule, and the inn ticks are spent inside a house. But deviation #35
(builder assignment waiting up to `hands − 1` ticks) set the precedent that tick-level timing gets a row. Meanwhile §6
says "the measured Remake ticks go into the review-session scenario", which would then fail against this design.
Question for the user: accept one combined Proposed row in deviations.md, "no zero-tick pass ticks between task steps
(inn entry, slot, skipped food checks, graduate's first idle step, walk-out restart)"? Cost: one row; risk: none. Either
way, the ADR lists each removed tick, and the scenarios assert our ticks with Remake's in a comment.

**6. Minor: trainee condition drifts from Remake** (S8; Internal leaking into Observable; replace). Drawing at E without
the trainee's decay gives graduates about 16 more condition than Remake (SC §2 "Hunger of trainee", CD §1). Fix, same
observable numbers at no cost: draw at E, subtract the decay ticks in (S, E] (16 or 17 by phase), and set
`conditionPhase = S mod 10`, as if created at S. No unit exists during training, so S8's choice otherwise stays.

**7. Minor: Open 4 is already answered by ADR-0002** (C2; Internal; keep + fix). ADR-0002 §5 maps `KaMRandomS2` to
`RandomStream::signedFixed(r)`. Use `Round(2700 · (0.6 + signedFixed(0.1)))` in `Fixed`, not an assumed integer
uniform −270..270, and close Open 4.

**8. Minor: RNG keys not named** (X2, I5, I8, F3; Internal; keep + fix). ADR-0002 requires explicit
`RngKey{seed, domain, salt, subject, nonce}`, append-only `RngDomain`, one stream per key per tick (a debug guard flags
duplicates), and no RNG in commands. Name four new domains: start condition (subject unit, nonce E), inn slot (subject
unit, `below(6)`), hungry walk-out (subject unit, `below(10)`), food preference. For F3 (Open 9): salt = offer house or
store id and subject = warrior, so every recomputation in a tick yields the same `below(5 + 100 div count)` and the
duplicate guard stays quiet. State in X1 that no new command draws (B5 is fixed at 1620; enqueue, remove and move draw
nothing).

**9. Minor: state missing from X2 and X5** (X2, X5; Internal; keep + fix). Not listed, so not in `visit` or `hashState`:
- the barracks ware stock as u16 if today's input slot is narrower (B1 "no stock cap");
- the group's last order and "formation set by the player" flag, if mapping finds them missing (B6);
- the inn food-demand set by unit.

`EatTask::ticksLeft` duplicates `slots[].mealStart`. Keep `mealStart` (render needs it) and derive the meal end, so a
loaded save cannot disagree. Keep the food-demand list in logistics in id order and update it incrementally, rather than
scanning all units for `foodRequested` on each pairing pass (1024×1024 maps).

**10. Minor: chooser memory not saved** (X5, Open 8; Observable; open). After loading, the school and barracks choosers
reset, while Remake keeps them (UI §1 "kept in save"). This internal choice shows. Question: does the save have a
non-hashed client section? If yes, store both indices there and keep Remake's behaviour; if not, add a Proposed
deviations row.

**11. Minor: tick pins missing in two hand-overs** (I11 and I5 end, F tick sequence; Observable; keep + fix).
- Inn exit: in Remake, phase 8 frees the slot and creates the walk-out on tick X, and the go-out first runs at X+1 (SC §3).
  The eater vanishes at X and the unit is visible at the door at X+1. Pin the same in the note ("slot freed at X, first
  visible exit frame X+1", like the graduate E/E+1), or state the chosen alternative.
- Feeding: pin T = the tick the serf's walk ends within 1.5 tiles (WF §2 phase 6 runs in the same tick, so no stand tick).
  Also say which position the 1.5 is measured on (tile or interpolated `Fixed` position); this matters for a walking
  warrior.
- I3: pin that the ware just delivered is in stock when the serf's meal check runs.

**12. Minor: queue edge cases unpinned** (S5, S2; Observable; open / keep + fix). S5: where does the trainee displaced by
a move to slot 0 go (back to slot 1, or dropped)? Does its progress restart? Concrete question for a researcher
(`KM_HouseSchool.pas:180-209`). S2: Remake sends Shift and Ctrl as add-then-move (UI §1). Pin the order inside
`SchoolEnqueue`: add, then start check, then move the added entry from wherever it now is.

**13. Minor: Feed order is invisible on its own** (slice 17; Internal; replace). With no delivery, pressing Feed only sets
a flag. Fix: put the minimal demand and refill into 17 (reuse the builder `targetUnit` path), and keep follow, retarget,
cancel, random preference and the 5-tick hold for 18.

**14. Minor: ties, reachability, small gaps** (B6, I4, S7, S9, T1; mixed; keep + fix).
- B6: give a tie rule for "nearest warrior within 5": distance², then lower group id.
- I4: name the reachability primitive (the existing walk-connectivity query, not a path search). FindInn runs every tick
  for each idle hungry unit.
- S7: the bar during the initial 10 ticks is unpinned; add it to Open 2.
- S9: assign to slice 2.
- T1: the derivation is exact only while condition rises solely by eating or feeding. Phase-4 scripts that set condition
  break it, so note this in the ADR for later.

**15. Minor: Open 1 can be closed for the barracks** (B6, Open 1; Internal; keep). ADR-0002 §3 runs commands at the end of
tick N, so a warrior created by `EquipWarriors` cannot step before T+1: the earliest possible tick, and the same latency as
every command. No deviation row. For the school the spawn API must start the exit at E+1 whatever the order of house and
unit updates within the tick; the note already says so.

**16. Minor: tests** (§9; Internal; keep + fix). Missing vocabulary:
- per-member condition placement (`groups[].conditions` list), because "feed refills only members below 1485" cannot be
  set up with one uniform group condition;
- a group count by type and area (joining versus a new group);
- a unit `carrying` expectation (the re-offered ware).

Also state that `inputMin/Max` reads physical stock, so the reserved school gold counts. "Warrior dies en route" needs no
new vocabulary: place him at condition 5, below 1485, and he starves at tick 50. Keep the critical C++ save and load cases
only for states the scenario runner's save point cannot reach; the runner already brings save, load and replay checks
(CM §5).

## 2. Verdicts

| Element | Type | Verdict | Reason, pin from research |
|---|---|---|---|
| S1 queue | Obs. | keep | Pin 6 slots, any mix (SC §1) |
| S2 add | Obs. | keep + fix | Finding 12 |
| S3 remove | Obs. | keep | Pin cancel of slot 0: gold count unchanged, next starts on the same tick |
| S4 start | Obs. | keep | Event-driven check equals Remake's re-trigger. Open 3 stays open (does Remake's demand count hidden gold?) |
| S5 move | Obs. | **open** | Finding 12 |
| S6 duration | Obs. | keep | Pin: graduate visible at the door at S+165, gold −1 at E (SC §2-3) |
| S7 progress | Obs. | keep + fix | Finding 14 |
| S8 trainee | Int. | **replace** | Finding 6 |
| S9 destroyed | Obs. | keep + fix | Assign to slice 2 |
| S10 no worker | Obs. | keep | Animation derived from the phase |
| T1 values | Obs. | keep + fix | Equivalence checked against CD §3 (minimum restore 810 > 360). Script caveat, finding 14. Pin: Eat at 359, not at 360; Death at 120; Home beats Eat |
| T2-T6 | Obs. | keep | UI §3. Frame from world tick: deterministic, nothing saved |
| B1 wares | Obs. | keep + fix | Mapping open; u16 state, finding 9 |
| B2-B5 | Obs. | keep | BR §1, §3. Pin: equip spends 1 of each ware and one recruit, 1620, stops at the first failure |
| B6 step out | Obs. | keep + fix | Tie rule and group state, findings 9 and 14 |
| B7-B9 | Obs. | keep | BR §1, §3 |
| C1 decay | Obs. | keep | Per-unit phase is cheap (units update every tick). Pin: −1 per 10 ticks, paused with a slot |
| C2 start | Obs. | keep + fix | Finding 7; draw in slice 2 (finding 3) |
| C3, C4 | Obs. | keep | CD §2. Pin: death on the last decrement tick |
| C5 bar | Obs. | keep + fix | Finding 4 |
| C6 rule | Int. | keep + fix | Extend to warriors, finding 2 |
| I1-I3 | Obs. | keep (I3 + fix) | IN §1; finding 11 |
| I4 inn choice | Obs. | keep + fix | Tie on lower house id matches Remake's first-found; reachability, finding 14 |
| I5 visit | Obs. | **open** | Finding 5. Numbers checked: 300 → bread → sausage = 2700 in 232 ticks; 300 → wine → fish = 2460 |
| I6 restore | Obs. | keep | IN §2 |
| I7 full inn | Obs. | **open** | Row #37 is consistent with IN Open and I7; slice 14 waits for the user's decision |
| I8-I10 | Obs. | keep | IN §1, §3 |
| I11 eaters | Obs. | keep + fix | Exit tick, finding 11 |
| F1-F2 | Obs. | keep | WF §1-2; Open 10 stays open |
| F3 demand | Obs. | keep + fix | RNG key, finding 8 |
| F4-F8 | Obs. | keep | WF §2-3; F8 goes to the backlog |
| X1 commands | Int. | keep + fix | No RNG in commands; Shift order, finding 12 |
| X2 state | Int. | keep + fix | Finding 9 |
| X3 data | Int. | keep | Moved into one data slice, finding 3 |
| X4 events | Int. | keep | |
| X5 save | Int. | **open** | Chooser memory, finding 10 |
