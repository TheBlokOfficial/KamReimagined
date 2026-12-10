# ST1 map: storm without the jam

Mapping of ADR-0040 point 5 (`docs/decisions/0040-group-movement-slot-claim-and-lanes.md:63-71`), deviation #81
(`docs/design/deviations.md:101`), the ST1 row (`docs/status.md:50`) and the diagnosis
[ch1-charge-start.md](ch1-charge-start.md), against `main` at `cce6f6d2`. Nothing was built or run. MV2b2 (the walk
start stagger) is **not** on `main` (backlog B-084, `docs/backlog.md:19-22`), so `stormDelay` still has its storm-only
meaning and no rank function exists. Paths are relative to `D:\Projekty\KamReimagined`; Remake paths to
`D:\Projekty\kam_remake_ref` (checkout `c24539f`).

## Spec rows

Numbers: `rowDelay` 5, stamina 12 + below(2) (`assets_src/units/combat.json:55`); a sword fighter storms 7 ticks
straight, walks 10; a 12-tile run is 87 ticks, 13 is 94 (`tests/sim/group_order_test.cpp:1295-1341`). Order given in
tick T is applied at the end of T and taken from T+1 (ch1 section 2).

| # | Row | Remake (r16397) | Testable as |
|---|---|---|---|
| R1 | Rows by position: a member's row is its rank by projection of its `next` tile on the group facing (`neighbour({}, group.direction)`), front first, not `i / unitsPerRow` | Index row `I div fUnitsPerRow` (`src/units/KM_UnitGroup.pas:1893-1895`, Observable); deviation #81 | S2 (`storm_rows_by_position`) red on main |
| R2 | An idle group on its slots keeps Remake's timing exactly: row r takes its first step at T+1+5r, same stamina draws, same hash sequence as today | `fDelay := aRow * 5` (`src/units/actions/KM_UnitActionStormAttack.pas:48`), countdown `:127-132` (Observable) | existing `group_order_test.cpp:1263-1341` unchanged; S1 |
| R3 | Common start: the row delay counts from the order, not from each member's take. A member still finishing a step (pending) loses those ticks from its delay; it steps at max(T+1+5r, its take tick) | Remake counts from the take (`KM_UnitWarrior.pas:964-978`, Internal; `KM_UnitActionStormAttack.pas:127-132`) | S2; `group_order_test.cpp:1410-1454` changes (E8) |
| R4 | A run whose next tile is held by an alive member of the same group that is still starting waits on its node (stands, nothing counted) and re-checks next tick, instead of ending | Ends at once: `CanStepTo` false when `IsUnit <> nil` (`src/units/KM_Units.pas:2144-2151`), `arActDone` (`KM_UnitActionStormAttack.pas:174`, Observable); deviation #81 | S2 |
| R5 | "Still starting" = the mate has `MemberOrderTask::pending == Storm` and is not fighting, or holds a `StormAction` with `tilesRun == 0` (its delay, or delay over but no step yet). A mate that ran, stands, fights or belongs to another group does not count: the run ends as in Remake | ADR `:68-69` names "in its delay or its order pending"; the `tilesRun == 0` extension is Q2 | S2, S3 |
| R6 | No deadlock: before waiting, follow the chain of held tiles from the mate (each holder's next tile in its own direction, while the holder is a starting mate); if it returns to the waiter, end the run. Chain length ≤ group size | none (Remake never waits) | reasoning; optional C++ case (two members facing each other) |
| R7 | Wait only when the unit is the sole cause: the target tile must pass `contains`, passability, `canStepDiagonal` and `canCross` on its own. A diagonal step refused by a tree on the corner vertex, a slope, an object, a vertex in use, the map edge: the run ends as in Remake | `CanStepTo` + `CanWalkDiagonally` (`KM_Units.pas:2146-2151`, Observable); ADR `:70-71` | S3 (`storm_corner_tree`) green on main and after |
| R8 | The rows behind a front ended by R7 end too (the front stands, not starting), as in Remake | ch1 CH1c | S3 |
| R9 | Runs end as before: stamina spent, enemy on a node (`tilesRun > 0`), pace 0 | `KM_UnitActionStormAttack.pas:159-175` | existing tests |
| R10 | Save: no new field, no version bump; `MemberOrderTask::stormDelay` now means "ticks of the row's delay left, counted from the order" and is decremented while the order is pending; the wait is derived each tick | Remake saves `fStormDelay` (`KM_UnitWarrior.pas:183,217`) | `saveAt` in S1, S2 inside the delay/wait window |
| R11 | Determinism: rank ties broken by `cross` then member index; chain walk and occupancy lookups are integer, order-independent of hashing | — | scenario runner hash checks |

Out of scope (owner, Q3-Q5): turning members to the group facing before a run (case (c) of ch1), the skipped enemy
scan on the first node, a side step around a corner tree (CH1c fix A, rejected by the ADR).

## Excerpts against main

### E1. The run (`src/sim/src/storm.cpp:12-42`) — R4-R7 go into the `canStepTo` branch

```
    void World::updateStorm(EntityId<Unit> id, Unit& unit, StormAction& storm, core::RandomStream& combat) {
        if (storm.delayLeft > 0) {
            --storm.delayLeft; // waits for its row, standing
            return;
        }
        if (unit.isStepping()) {
            return; // decisions are taken on nodes only
        }
        // The lock keeps checkForEnemy away, so the run looks for its own enemy on every tile it enters, at
        // the storm's range in any direction, so it does not run past one on a diagonal (S18).
        if (storm.tilesRun > 0) {
            if (const std::optional<EntityId<Unit>> enemy = findStormEnemy(*this, id, combat)) {
                notePickedFight(unit, *enemy);
                fightEnemy(id, unit, *enemy, combat);
                return;
            }
        }
        const data::StepTicks ticks = m_unitDefinitions.stepTicksOf(unit.type);
        // Tiles 0..stamina-2 at the storm's pace; the last one walked, the unit worn out.
        const bool running = storm.tilesRun + 1 < storm.stamina;
        const bool diagonal = isDiagonal(unit.direction);
        const std::uint16_t total = running ? (diagonal ? ticks.stormDiagonal : ticks.stormStraight)
                                            : (diagonal ? ticks.diagonal : ticks.straight);
        if (storm.tilesRun >= storm.stamina || total == 0 || !canStepTo(unit, unit.direction)) {
            unit.action = StayAction{};
            stand(unit);
            return;
        }
        startStep(id, unit, unit.direction, total);
        ++storm.tilesRun;
    }
```
Trap: a waiter on a node with `tilesRun > 0` re-runs the enemy scan every waiting tick and draws from `combat` each
time; that is deterministic but changes draws only on the waiting path (new behaviour, acceptable). A waiter with
`tilesRun == 0` never scans (Q4).

### E2. The step test to split (`src/sim/src/animal_steer.cpp:52-62`)

```
    // CanStepTo of KaM Remake: inside the map, held by no unit, passable for the species, the corner object
    // and the crossed vertex letting a diagonal through.
    bool World::canStepTo(const Unit& unit, Direction direction) const noexcept {
        const TilePos target = neighbour(unit.tile, direction);
        if (!m_occupancy.contains(target) || !m_occupancy.isFree(target) ||
            !m_passability.passable(target.x, target.y, passabilityOf(unit.type))) {
            return false;
        }
        return !isDiagonal(direction) || (m_passability.canStepDiagonal(unit.tile, target) &&
                                          m_vertexOccupancy.canCross(unit.tile, target));
    }
```
R7 needs the same test without `isFree` (a private helper beside it, or a `bool ignoreUnit` parameter; `canStepTo` has
other callers, keep its signature). The corner rule is `canStepDiagonal` (`src/sim/include/kr/sim/walk_connect.hpp:21-31`:
the tile at (max x, max y) of the step decides).

### E3. Who holds a tile (`src/sim/include/kr/sim/occupancy.hpp:13-17`, `:32-34`; `world.hpp:509-511`)

```
    // Which unit holds each tile (ADR-0008 point 2, as changed by ADR-0009 pkt 1): Pool<Unit> slot + 1,
    // 0 = free. A unit holds its reserved tile Unit::next, so the tile a stepping unit leaves is free at
    // once. ...
        [[nodiscard]] std::uint32_t occupantAt(TilePos tile) const noexcept { return m_slots[index(tile)]; }
```
```
        // The unit holding `tile` (standing on it or stepping onto it); empty for a free tile or one outside
        // the map.
        [[nodiscard]] EntityId<Unit> unitAt(TilePos tile) const noexcept;
```
Group link: `Unit::group` (`src/sim/include/kr/sim/unit.hpp:842`, "empty, or the group whose members list this
unit"). Occupancy also holds Dying units; check `m_units.isAlive`.

### E4. Unit phase order (`src/sim/src/unit_walk.cpp:252-262`)

```
    // People by slot, then animals by slot, after the groups (ADR-0009 pkt 4).
    // Sequential with immediate reservation: a lower slot wins a tie for a free tile, whatever its hand.
    void World::updateUnits() {
        for (const bool animals : {false, true}) {
            m_units.forEachAlive([&](EntityId<Unit> id, Unit& unit) {
```
So a waiter may be updated before or after the mate it waits for in the same tick; this is why R5 counts a mate with
`tilesRun == 0` and delay 0 (it steps later in this tick) as starting, and why R6 is needed.

### E5. The order (`src/sim/src/group_order.cpp:409-430`) — R1 replaces the index row

```
        // combat.md E15 (C69): row r of the formation starts r * rowDelay ticks after the front row.
        const std::uint32_t rowDelay = m_unitDefinitions.combat.storm.rowDelay;
        for (std::size_t i = 0; i < group->members.size(); ++i) {
            Unit* unit = m_units.get(group->members[i]);
            if (unit == nullptr) {
                continue;
            }
            const std::uint32_t delay = static_cast<std::uint32_t>(i / group->unitsPerRow) * rowDelay;
            unit->task =
                MemberOrderTask{.pending = PendingOrder::Storm,
                                .orderTile = unit->next,
...
                                .stormDelay = static_cast<std::uint8_t>(std::min<std::uint32_t>(delay, 255)),
                                .faceAny = true};
        }
```
Group fields (`src/sim/include/kr/sim/group.hpp:45-49`): `Direction direction`, `std::uint8_t unitsPerRow` (≥ 1),
`members` ("index = formation slot").

### E6. Taking the order (`src/sim/src/group_order.cpp:669-691`) — R3 decrements on both waiting returns

```
        if (order->pending == PendingOrder::Storm) {
            if (std::holds_alternative<StormAction>(unit.action)) {
                order->pending = PendingOrder::None;
                return;
            }
            if (std::holds_alternative<WalkAction>(unit.action) && !abandonWalk(id, true)) {
                return;
            }
            if (!canInterruptAction(*this, unit, order->forced)) {
                return;
            }
            order->pending = PendingOrder::None;
            order->endHouseAttack();
            const data::StormRules& storm = m_unitDefinitions.combat.storm;
            const std::int32_t stamina = storm.staminaMin + combat.below(storm.staminaRandom);
            unit.action = StormAction{.delayLeft = order->stormDelay,
                                      .stamina = static_cast<std::uint8_t>(std::min(stamina, 255)),
                                      .tilesRun = 0};
            return;
        }
```
Called every tick for every live member in the group phase, before the units (`group_order.cpp:798-802`). Timing
check: pending k ticks (T+1..T+k decrement), taken at T+1+k with `delayLeft = 5r-k` (floor 0), and `updateStorm`
in the same tick counts it down, so the first step is at T+1+max(5r, k). With k = 0 nothing changes (R2).
`canInterruptAction` (`src/sim/src/combat_policy.cpp:64-78`): an `AbandonWalkAction` passes only once not stepping;
otherwise `!unit.isBusy()` (a locked fight never passes for melee), which is why R5 excludes fighting mates.

### E7. Saved state (`src/sim/include/kr/sim/unit.hpp`)

`:282-297`
```
    // A member's storm run (ADR-0011 pkt 14, combat.md E15): it waits delayLeft ticks for its row, then runs
    // straight on in its direction for up to stamina tiles, tilesRun of them so far. Locked for the whole
    // run, the wait included, so orders wait in `pending` until it ends.
    struct StormAction {
        std::uint8_t delayLeft = 0;
        std::uint8_t stamina = 1;
        std::uint8_t tilesRun = 0;
```
`:350-351` and `:388` (saved and hashed through `visit`)
```
        // ADR-0011 pkt 14 (combat.md E15): the ticks a pending Storm waits for the member's row.
        std::uint8_t stormDelay = 0;
...
            ar.value(self.stormDelay);
```
`src/sim/include/kr/sim/world_save.hpp:18-20`: `kWorldSaveVersion = 91`, bumped only when the layout fingerprint
changes. ST1 changes values only: **no field added, no version bump, no row in `world_save_test.cpp`**. Comments to
update: `unit.hpp:350` (counted from the order, decremented while pending), `unit.hpp:282-284` (a run may wait for a
mate), `world.hpp:624-627` (rows by position) and `:1326-1330` (the wait).

### E8. Rank source to reuse (`src/sim/src/formation_assignment.cpp:20-26`, `:100-103`)

```
        std::int64_t dot(TilePos p, Vector64 v) noexcept {
            return std::int64_t{p.x} * v.x + std::int64_t{p.y} * v.y;
        }

        std::int64_t cross(TilePos p, Vector64 v) noexcept {
            return std::int64_t{p.x} * v.y - std::int64_t{p.y} * v.x;
        }
...
        std::ranges::sort(pending, [&](std::size_t a, std::size_t b) {
            return std::tuple{-dot(members[a], v), cross(members[a], v), a} <
                   std::tuple{-dot(members[b], v), cross(members[b], v), b};
        });
```
Both helpers are in the anonymous namespace; a public `startRows(std::span<const TilePos> positions, Direction
facing, std::int32_t unitsPerRow) -> std::vector<std::int32_t>` (row per input index) in
`formation_assignment.hpp/.cpp` reuses them and serves MV2b2 later. Recommended rule (Q1): sort by the tuple above with
`v = neighbour({}, facing)`, row = sorted position / `unitsPerRow`. On slots this reproduces `i / unitsPerRow`: the
layout (`src/sim/src/placement.cpp:52-69`, `:94-95`) puts row `py` at projection `-py·|v|²` for every facing, since
`diagonal(m) == m` for small `m` (`placement.cpp:41-48`), so the front `unitsPerRow` members sort first.

### E9. Tests that change or guard (`tests/sim/group_order_test.cpp`)

- `:1263-1293` delay 0 / 4 by row after the take (twoRows: front row y=6 first, facing N): must stay green (R2).
- `:1295-1341` 87/94 ticks, `start[i] == start[i-2] + 5`: must stay green (R2).
- `:1391-1405` `[storm-repro]`, walk then storm at 10 offsets, counts stops on a running mate: must stay 0.
- `:1410-1454` pushed member: `stormDelay == 5` at order (`:1431`) stays; `delayLeft == 4` after the late take
  (`:1448`) becomes `max(0, 5 - k) - 1` or 0 with k pending ticks; the comment at `:1441-1442` too.
- `tests/sim/storm_state_test.cpp:24-30` save/hash of `stormDelay`: unchanged.

## Scenarios (ADR-0017)

Vocabulary present (`tests/data/scenarios/README.md`): `storm: true` (`:196`), `groups[].facing`, `columns`,
terrain objects `tree` (`:156`, `:179`), `inside` (`:295`), `movedSince` (`:298`), `pendingOrders` (`:299`),
`saveAt` (`:143`, `:438-443`). **Nothing is missing; no vocabulary slice is needed.** Straight runs on open ground
end in a known band (stamina 12 or 13), so `inside` checks that no run was cut short; a per-member run length is not
needed.

| File | Setup | Expect |
|---|---|---|
| S1 `storm_open_ground.json` | 5x4 sword fighters on slots facing N, open grass, `storm` at tick t | `movedSince t` by t+1+15+8 (last row's first step); `inside` the band 12-13 tiles north of each row at the end; `pendingOrders 0` at t+1; `saveAt [t+1, t+3, t+8]` (inside the row delays). Green on main and after (R2). |
| S2 `storm_rows_by_position.json` | Groups on slots, each walked a few tiles N (or turned with `formation`), then stormed at different ticks while still stepping or off their slots, one group per lane | Each group: `inside` the far band at the end (every member ran); `movedSince t+15` by a deadline. `saveAt` inside a wait. **Must be red on main for at least one group** (the cascade); drop any lane that does not reproduce rather than pin it. If no lane reproduces with a straight walk, use the formation turn (members off slots, case (b)). |
| S3 `storm_corner_tree.json` | Two 1-column groups of 3 facing NE: `blocked` with a `tree` on the tile east of its front member (the corner of the NE step, its target free); `free` the same without the tree | `blocked`: `inside` its start tiles at the end (front ends at step 0, rows behind end on it, R7/R8); `free`: `inside` its far band. Green on main and after. |

## Size

Read = lines beyond the excerpts above; write = new or changed lines.

| Piece | Read | Write |
|---|---|---|
| Rank: `formation_assignment.hpp` (~30), declaration + function + 2-3 Catch2 cases (translation identity N/NE, off-slot order) in `formation_assignment_test.cpp` (read ~60) | ~90 | ~70 |
| Order + common start: `orderGroupStorm` (E5) and the two decrements (E6); `world.hpp` comments | ~40 | ~25 |
| Wait: split of `canStepTo` (E2), starting-mate test, chain check, branch in `updateStorm`; read `passability.hpp` API (~30), `world.hpp` private decls near `:1326` (~20) | ~60 | ~60 |
| Tests: `group_order_test.cpp:1213-1454` helpers and storm cases beyond E9 (~120), fix `:1410-1454` | ~120 | ~15 |
| Scenarios: README sections read (~80), one group scenario as model (~40), S1-S3 (~45 lines each), trial runs of S2 on main | ~120 | ~140 |
| Docs: `docs/architecture/combat/groups/storm-and-abandon.md` (97 lines: Order, Taking, Run, Deviations #81, Tests), `docs/design/combat.md:410-425` (E15, Polish) | ~130 | ~35 |

Whole ST1: **read ~560 / write ~345**.

Fit (opus, 150k): fixed ~88k + ~40k build/test = 128k, leaving ~22k. This map ~300 lines (~4k) + 560 read (~7k) +
345 written (edits carry old and new text, ~7k) ≈ 18k. **Fits, with ~4k margin**; S2's trial (finding a reproducing
lane) is the main risk to it. Fallback split along the topic seam, each leaving `main` green:
- **ST1a**: R1-R3 (rank by position, common start), S1 with `saveAt`, test fix `:1410-1454`, docs Order/Taking (~300/~220).
- **ST1b**: R4-R8 (wait, chain check, corner rule kept), S2 and S3, docs Run/Deviations (~300/~150).

## Owner questions

- **Q1, what a row is.** ADR: "ranked by position (projection on the group facing)". Recommendation: sort by
  projection and cut every `unitsPerRow` members into one row, so a group keeps Remake's row count and the storm
  button's cooldown (`src/game/src/group_panel.cpp:61-63`, `lastRow` from the member count) still bounds the delays.
  Alternative: one row per distinct projection (more rows, longer total delay, when members are off slots).
- **Q2, "still starting".** ADR names a mate in its delay or with the order pending. A mate whose delay just ended but
  which has not stepped yet (it updates later in the same tick, or waits itself) must count too, or the update order
  decides whether the run ends. Recommendation: count a run with `tilesRun == 0`, with the cycle check (R6) and
  excluding a pending mate in a fight.
- **Q3, facing.** Members still run in their own facing (case (c): mixed facings after an unfinished walk still cut
  runs, as in Remake). Recommendation: keep for ST1; a turn-before-run is a later decision.
- **Q4, enemy scan while waiting.** A waiter on its first node does not scan (our rule, `storm.cpp:22`; Remake scans on
  the first node, `KM_UnitActionStormAttack.pas:151-167`). Recommendation: leave unchanged in ST1; waits last at most a
  mate's step.
- **Q5, cooldown.** A wait lengthens a run beyond the greyed time (deviation #27). Recommendation: accept; the wait is
  bounded by one step of the mate (≤ 14 ticks).
