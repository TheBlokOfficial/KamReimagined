# MV1 map: slot claim by projection

Mapping of ADR-0040 point 1 (`docs/decisions/0040-group-movement-slot-claim-and-lanes.md:22-34`) plus Consequences
(`:76-86`). Nothing was built or run. Paths relative to `D:\Projekty\KamReimagined`. Spec rows are quoted as
**[R1]..[R9]**:

- R1 approach vector `v = sum(orderTile - p_i)` over members except the leader; `v == 0` or a re-assignment after a
  death: `v` = facing vector of `group.direction` (ADR `:24-25`)
- R2 claim order: projection `p_i.v` largest first, ties by smaller lateral `p_i x v`, then member index (`:26-28`)
- R3 each claimer takes the free slot with largest `s.v`; ties smallest `|(s - p_i) x v|`, then lower slot index; leader
  keeps slot 0; clamped slots may share a tile (`:29-30`)
- R4 int64, O(n^2), n up to ~200 (`:23`, `:31`)
- R5 remove Hungarian + greedy solvers, keys `exactAssignmentMax`/`greedySwapPasses`, parser rows and tests (`:32-33`)
- R6 rewrite `formation_assignment_test.cpp`; update `formations.md` (`:33-34`)
- R7 tests to add: translation identity (widths 1, 5, 9; facings E, NE), leader on slot 0, death re-assignment with the
  facing fallback (survivor fills a front hole, nobody moves over 2 tiles), slot tiles independent of member order
  (`:82-84`)
- R8 no save change (`:34`)

## 1. Solver code that goes away or is replaced

`src/sim/include/kr/sim/formation_assignment.hpp:10-52` (whole header body; serves R5, R6). `AssignmentCosts`,
`solveAssignmentExact`, `solveAssignmentGreedy`, `assignmentCost` are used only by this file, its test and
`assignMembersToSlots` (grep over `src`: the only caller of `assignMembersToSlots` is `group_order.cpp:586`).

```
15    // Per-pair cost Round(Sqr(10 * octile)), octile = max(|dx|,|dy|) + 0.41 * min(|dx|,|dy|), exact in
...
20    [[nodiscard]] std::int64_t assignmentCost(TilePos from, TilePos to) noexcept;
22    // Square cost matrix, row-major: row = slot, column = member.
23    struct AssignmentCosts {
...
36    [[nodiscard]] std::vector<std::int32_t> solveAssignmentExact(const AssignmentCosts& costs);
...
42    [[nodiscard]] std::vector<std::int32_t> solveAssignmentGreedy(const AssignmentCosts& costs,
43                                                                  std::int32_t swapPasses);
44
45    // Member standing on each slot after a reorder: result[slot] = index into `members`. Index 0 of both is
46    // the leader, who holds the flag and is never moved off slot 0. Up to `exactLimit` other members are
47    // solved exactly, larger groups greedily with `swapPasses`. Precondition: members.size() ==
48    // slots.size().
49    [[nodiscard]] std::vector<std::int32_t> assignMembersToSlots(std::span<const TilePos> members,
50                                                                 std::span<const TilePos> slots,
51                                                                 std::int32_t exactLimit,
52                                                                 std::int32_t swapPasses);
```

`src/sim/src/formation_assignment.cpp` is 199 lines: lines 11-58 (greedySwapPass), 60-65 (assignmentCost), 67-130
(Hungarian), 132-170 (greedy solver) are all deleted (R5). Only the entry point is rewritten (R1-R4):

```
172    std::vector<std::int32_t> assignMembersToSlots(std::span<const TilePos> members,
173                                                   std::span<const TilePos> slots, std::int32_t exactLimit,
174                                                   std::int32_t swapPasses) {
175        assert(members.size() == slots.size());
176        const auto count = static_cast<std::int32_t>(members.size());
177        std::vector<std::int32_t> result(members.size(), 0);
178        if (count <= 1) {
179            return result;
180        }
...
191        const std::vector<std::int32_t> solution =
192            costs.size <= exactLimit ? solveAssignmentExact(costs) : solveAssignmentGreedy(costs, swapPasses);
193        for (std::int32_t row = 0; row < costs.size; ++row) {
194            result[index(row) + 1] = solution[index(row)] + 1;
195        }
196        return result;
197    }
```

Output contract to keep: `result[slot] = member index`, `result[0] == 0`, a permutation (`formations.md:37-38`). The
new signature must also take the order tile and a "facing vector fallback" input (R1), so the caller supplies either
`group.orderTile` or a flag for the death case; see ambiguity A1.

## 2. Callers

`src/sim/src/group_order.cpp:92-96` slot geometry (R3: the slot tile set depends on slot index only, so "slot tiles
independent of member order" holds by construction):

```
92        [[nodiscard]] TilePos slotOf(const Group& group, std::size_t index) noexcept {
93            const TilePos offset =
94                groupOffset(group.direction, static_cast<std::int32_t>(index), group.unitsPerRow);
95            return {group.orderTile.x + offset.x, group.orderTile.y + offset.y};
96        }
```

`src/sim/src/group_order.cpp:545-595` (issueGroupWalk sets `group.direction` and `orderTile` before assigning, so
`v` can read `orderTile` there; the only production caller of the solver):

```
545    void World::issueGroupWalk(Group& group, TilePos tile, std::optional<Direction> direction,
546                               GroupOrderKind kind, bool forced) {
547        group.orderKind = kind;
548        group.direction = direction.value_or(group.direction);
549        group.orderTile = tile;
...
565        group.order = GroupOrder::WalkTo;
566        group.pushbackCount = 0;
567        const data::GroupRules& rules = m_unitDefinitions.group;
568        assignGroupSlots(group, rules);
569        for (std::size_t i = 0; i < group.members.size(); ++i) {
570            orderMember(group, i, forced);
571        }
572    }
573
574    std::vector<TilePos> World::assignGroupSlots(Group& group, const data::GroupRules& rules) {
575        // Members from the tile they count as standing on (KaM Remake's Position, not the route's start) to
576        // the slots nearest them.
577        std::vector<TilePos> positions;
578        std::vector<TilePos> slots;
579        positions.reserve(group.members.size());
580        slots.reserve(group.members.size());
581        for (std::size_t i = 0; i < group.members.size(); ++i) {
582            const Unit* unit = m_units.get(group.members[i]);
583            positions.push_back(unit == nullptr ? TilePos{} : unit->logicalTile());
584            slots.push_back(slotOf(group, i));
585        }
586        const std::vector<std::int32_t> assigned = assignMembersToSlots(
587            positions, slots, std::int32_t{rules.exactAssignmentMax}, rules.greedySwapPasses);
```

(lines 588-595 reorder `group.members` by `assigned` and return `slots`.) After MV1 the `rules` parameter of `assignGroupSlots` goes
(header `world.hpp:1138-1140`: "Reorders group.members onto the slots of the order and returns the target of each
slot, weighing each member's logicalTile(). The leader keeps slot 0."); its return value is unused by both callers
(`group_order.cpp:568`, `unit_death.cpp:200` casts to void).

Death re-assignment, `src/sim/src/unit_death.cpp:195-202` (R1 fallback applies here):

```
195        clampUnitsPerRow(*group);
196        if (repeatAfterMemberDied(groupOrderContext(groupId))) {
197            // KaM Remake OrderRepeat(False) (S21): both orders reassign the slots.
198            orderRepeat(*group, false);
199        } else {
200            static_cast<void>(assignGroupSlots(*group, m_unitDefinitions.group));
201        }
```

`orderRepeat` (`group_order.cpp:799-806`) re-enters `issueGroupWalk(group, group.orderTile, std::nullopt, kind,
forced)` for `WalkTo`/`None`, so the death path through line 198 reaches `assignGroupSlots` indistinguishably from a
fresh order. Other `orderRepeat` callers (not death): `barracks.cpp:246`, `group_combat.cpp:119,170`,
`group_link.cpp:46`, `group_split.cpp:83,148`. See A1.

Facing vector: `src/sim/include/kr/sim/direction.hpp:37-39` has the delta tables (usable for the facing vector; N =
(0,-1)):

```
38        constexpr std::int32_t kDx[kDirectionCount] = {0, 1, 1, 1, 0, -1, -1, -1};
39        constexpr std::int32_t kDy[kDirectionCount] = {-1, -1, 0, 1, 1, 1, 0, -1};
```

`src/sim/src/placement.cpp:82-96` (`groupOffset`, rows go behind the leader: for N the rows extend to +y, so "front" =
the facing delta direction, consistent with R3 "largest s.v"):

```
92        const std::int32_t half = perRow / 2;
93        // The leader takes the middle of the front row, so the members before it shift one slot left.
94        const std::int32_t slot = member <= half ? member - 1 : member;
95        return rotate(dir, slot % perRow - half, slot / perRow);
```

## 3. Data keys, parser rows, tests (R5)

`assets_src/units/movement.json:16-26`:

```
16    "group": {
17      "orderDoneEvery": 7,
...
21      "turnStay": 50,
22      "exactAssignmentMax": 25,
23      "greedySwapPasses": 4,
24      "hungerCheckEvery": 10,
25      "hungerRepeat": 2400
```

`src/data/include/kr/data/movement_rules.hpp:81-82`:

```
81        std::uint8_t exactAssignmentMax = 0;    // 0..64 members solved exactly; above, greedily
82        std::uint8_t greedySwapPasses = 0;      // 0..255
```

`src/data/src/movement_rules.cpp:109-125` (key list line 111 and two readers at 123-125):

```
110                             {"orderDoneEvery", "fightCheckEvery", "pushbackPerMember100",
111                              "pushbackExponent100", "turnStay", "exactAssignmentMax", "greedySwapPasses",
112                              "hungerCheckEvery", "hungerRepeat"},
...
122                   readIntegerMember(s, "turnStay", rules.turnStay, error, std::uint16_t{1}, kMaxTicks) &&
123                   readIntegerMember(s, "exactAssignmentMax", rules.exactAssignmentMax, error,
124                                     std::uint8_t{0}, std::uint8_t{64}) &&
125                   readIntegerMember(s, "greedySwapPasses", rules.greedySwapPasses, error) &&
```

`tests/data/movement_rules_test.cpp` rows to delete or rework: line 72 `CHECK(rules.group.exactAssignmentMax == 25);`
and lines 94-97. Test at `:96-97` uses `greedySwapPasses` as the anchor for the "unknown key 'extra'" check, so
re-anchor it on `"hungerRepeat": 2400`:

```
94    CHECK(errorOf(R"("exactAssignmentMax": 25)", R"("exactAssignmentMax": 65)") ==
95          "'exactAssignmentMax' must be an integer in 0..64");
96    CHECK(errorOf(R"("greedySwapPasses": 4)", R"("greedySwapPasses": 4, "extra": true)") ==
97          "unknown key 'extra'");
```

Designated initialisers naming the two fields (compile error once removed), each a 2-line deletion:
`tests/sim/combat_hp_test.cpp:70-71`, `tests/sim/group_order_test.cpp:67-68`, `tests/sim/world_save_dying_test.cpp:64-65`,
`tests/sim/world_save_test.cpp:80-81`:

```
70                             .exactAssignmentMax = 25,
71                             .greedySwapPasses = 4};
```

(the previous initialiser line before each pair needs its trailing context checked: `}` closes after
`.greedySwapPasses`, so the preceding line keeps or loses its comma accordingly.) No other `src` consumer reads these
fields (grep: only `group_order.cpp:587`, `movement_rules.cpp`, `.hpp`). `src/sim/CMakeLists.txt:23` and
`tests/CMakeLists.txt:131` keep the file names, so no CMake edit.

## 4. Tests

`tests/sim/formation_assignment_test.cpp` (207 lines, rewritten, R6/R7). Cases and what happens to them:

| lines | case | fate |
|---|---|---|
| 21-82 | helpers `kExactLimit`, `totalCost`, `onOwnIndex`, `identity`, `formation`, `thirtySlots`, `kThirtyMembers`, `slotMemberCosts` | keep `identity`, `formation`; drop the rest |
| 86-107 | T12 `assignmentCost` rounding | delete with `assignmentCost` |
| 109-119 | "a group moved by one tile keeps every member on its index" (counts 2,10,26,27,31; steps E,S,W,NE; facing S, 5 per row) | keep idea; becomes the translation-identity test over widths 1,5,9 and facings E,NE (R7) |
| 121-129 | leader keeps slot 0 | keep, new expected values (members {0,0},{10,10},{5,5}, slots {10,10},{0,0},{5,6}) |
| 131-163 | exact solver minimum + tie preference | delete |
| 165-184 | greedy TSimpleSolver step by step | delete |
| 186-207 | T12 greedy 30 members golden + exact comparison | delete |

Reusable helper to keep (`:50-57`):

```
50    std::vector<TilePos> formation(TilePos origin, Direction dir, std::int32_t count, std::int32_t perRow) {
51        std::vector<TilePos> tiles;
52        for (std::int32_t i = 0; i < count; ++i) {
53            const TilePos offset = groupOffset(dir, i, perRow);
54            tiles.push_back({origin.x + offset.x, origin.y + offset.y});
55        }
56        return tiles;
57    }
```

New cases (R7), all pure functions over tiles, no World needed: translation identity; leader on slot 0; slot tiles
independent of member order (permute `members`, check the multiset of slot -> position pairs); death fallback (pure
form: facing vector input, survivor fills a front hole, max Chebyshev move of 2). The sim-level death case could use
`group_order_test.cpp` helpers `placeGroup`/`groupOf`/`unitOf` (see its `:242-279`, `:633-651`) if the owner wants it
through `leaveGroup`.

Sim tests that assert slot choice and may shift (cannot be known without a run): `tests/sim/group_order_test.cpp:242-279`
("marches into formation", leader at index 0 stays; `checkFormed` only), `:633-651` (asserts
`members[1] == a`, `members[2] == b`, orderTiles {4,4} and {6,4} for a stepping member; the claim may swap them),
`:284` ("leader behind its block"), `:333`, `:363`. Combat/split tests that depend on order of `members` after
`orderRepeat` are not enumerable by grep. Scenarios with group walks: `march_obstacle`, `march_column_pass`,
`march_mountain_detour`, `event_group_walk_timed`, `archer_retreat`, `squad_*`; fixed tick deadlines (`by: T`) may
need loosening. Hash-dump output is hidden (`[.hash-dump]`), expected to change (ADR `:79-80`).

## 5. Docs

`docs/architecture/movement/groups/formations.md` (56 lines). Sections to rewrite: header line 3 (code pointers),
Assignment/Cost/Solvers `:19-27` (drop `assignmentCost`, Hungarian, greedy; describe the claim, approach vector,
facing fallback), Invariants `:35-38`, Deviations `:40-45` (now deviation #80 overrides the slot-assignment part of
#50), Tests `:52-56`.

```
22    - **Cost.** `assignmentCost` is Round(Sqr(10 x octile)) with octile = max + 0.41 x min, computed exactly in integers.
23    - **Solvers.** The leader is left out and keeps slot 0. Up to `exactAssignmentMax` other members (`movement.json` `group`)
...
37    The solvers are integer-only and deterministic: no float, no iteration over hashed containers. The leader is never moved
38    off slot 0. A result is a permutation of the members.
```

Other docs naming the removed pieces (grep, optional one-line fixes in the touched sentences only):
`docs/architecture/combat/life/hit-points-and-death.md` (1 hit), `docs/research/kam-remake/*` (reference research,
history: leave).

## 6. Size

| | lines |
|---|---|
| Read beyond the excerpts | ~250: `group_order_test.cpp` helpers `:1-160` (~70, only where the new death test is written there), `group_order.cpp:900-990` is not needed; `world.hpp` ~1130-1145 (15); `orderMember` use (already above); `formations.md` rest ~0; `deviations.md` #50/#80 entries (~40, Polish, read only if the doc edit cites them); scenario JSONs `squad_corner/detour` not needed for MV1 |
| Write: code | ~110 new (claim ~80 in `formation_assignment.cpp`, header ~30) + ~25 in `group_order.cpp`/`unit_death.cpp` (signature, fallback flag) - ~170 deleted (not counted as writing) |
| Write: tests | ~160 (rewritten `formation_assignment_test.cpp`) + ~10 line edits in 5 files |
| Write: docs | ~35 (`formations.md`) |
| Total write | ~340 |

Fits the budget (~22k tokens of lines): one slice, no split.

## 7. Ambiguities and conflicts found

- **A1, death re-assignment cannot be told apart.** ADR `:24-25` says the facing vector is used "when the claim runs as
  a re-assignment after a death". `leaveGroup` (`unit_death.cpp:196-201`) reaches the solver by two routes: directly
  (`assignGroupSlots`) and, when the order repeats, via `orderRepeat -> issueGroupWalk -> assignGroupSlots`
  (`group_order.cpp:799-805`, `:568`). The second route is indistinguishable from a new order, and the same
  `orderRepeat` is used by barracks, link, split and combat (not deaths). Needs one decision: a bool parameter on
  `orderRepeat`/`issueGroupWalk` or a transient flag. Recommendation: add a defaulted `bool afterDeath = false` to
  `issueGroupWalk` and `orderRepeat` (not saved); the other `orderRepeat` callers keep the approach vector (their
  `orderTile` is valid).
- **A2, "clamped at the map edge" does not describe the code.** ADR `:30`: "Slots clamped at the map edge may share a
  tile". `slotOf` (`group_order.cpp:92`) does not clamp ("may lie off the map"); only `positionInGroup`
  (`placement.cpp:98`) clamps, for placement. In the claim, slots off the map are distinct points, and `orderMember`
  later sends the member to the closest free tile. The claim should use the unclamped `slotOf` tiles. No spec change
  needed; the sentence is only wrong about where clamping happens.
- **A3, the order tile may be stale in the non-repeat death branch.** When no order is running (`group.order ==
  None` and `repeatAfterMemberDied` false) `orderTile` may be unset after an attack (`group.hpp:68-70` `orderTileSet`),
  so `v` from `orderTile` would be meaningless there; the ADR's facing fallback covers it. For `group_order.cpp:568`
  the tile is always set.
- **A4, "no member moves over 2 tiles".** The ADR (`:83-84`) leaves "tiles" unspecified; use Chebyshev distance between
  the member's `logicalTile()` and its slot after the claim.
- **A5, hungarian-only "identity preference".** The old solvers prefer the identity on ties (`formations.md:24-25`);
  the claim has no such rule. R2 and R3 tie-breaks (lateral key, index) reproduce it in the translation case, which is
  why the translation test is the right pin.
