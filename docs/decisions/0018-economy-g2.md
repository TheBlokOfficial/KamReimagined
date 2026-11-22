# ADR-0018: Economy G2: plans, builders, construction sites, roads and fields, build UI

- **Status:** Accepted
- **Date:** 2026-11-05
- **Decided by:** orchestrator (see [contract](../../.claude/heliotrop/contract.md), section User decisions)

## Context
Stage G2 of phase 3 adds construction: the player plans houses, roads, corn and wine fields, builders dig and build
them, and houses unlock along the original tree. Behaviour the player sees (numbers, timings, order of events) is
specified by the notes [economy-g2-construction.md](../design/economy-g2-construction.md) (simulation) and
[economy-g2-build-ui.md](../design/economy-g2-build-ui.md) (Build tab, markers, construction render), as corrected by
the reviews [reviews/economy-g2-construction.md](../archive/reviews/economy-g2-construction.md) and
[reviews/economy-g2-build-ui.md](../archive/reviews/economy-g2-build-ui.md). Owner decisions are settled input:
builder job order ([#34](../design/deviations.md)), assignment in every tick ([#35](../design/deviations.md)), a
half-dug road or field after a builder's death stays as in Remake, right click with the Build tab open leaves the tab
and gives the normal order ([session note](../archive/sessions/2026-11/2026-11-05-economy-g2-research.md)). The notes are the
behaviour spec; this ADR binds the internal choices that span modules and the save format. References such as `P6` or
`S9` point to note elements.

## Decision

1. **Scope** (sim §1): house and field plans, placement, builders, dig, build and repair, site state, build-ware
   delivery, locks and unlocks, commands, save, Build tab and construction render. Out: the revealed-tile rule (phase 4,
   a hook), sounds (phase 5, events only), thought bubbles (G4), crop growth (G3), AI building.
2. **Data** (X4, S18, K3): `maxBuilders` and `releasedBy` per type in `assets_src/houses/houses.json`; costs from
   `houses.dat` through the existing importer; a real-data test checks the transform. The Build tab order is a UI list
   in its own data file.
3. **Plans** (P1-P3): `Pool<HousePlan>` and `Pool<FieldPlan>` in `World`, each with a `builder` link, plus a sorted
   sparse tile index (house plans listed under every footprint tile), rebuilt on load and not saved. Load check:
   `plan.builder == u` if and only if `u`'s `BuildTask` targets the plan.
4. **Site** (S1, L2): a site is a `House` with `BuildState {Fenced, Wood, Stone, Done}`, `progress` and
   `entranceHadRoad`. Build wares live in `wareIn[0]` (wood) and `wareIn[1]` (stone) while not Done, so arrival,
   demand counters, `destroyHouse` and `deliveriesMatchHouses` stay on the G1 path. One slot-to-ware function, where
   the build state wins over the type's row, serves all lookups. At Done both slots have `open = inTransit = wareIn =
   0`, asserted.
5. **Locks** (S3, F5): `TileLock` gains `Fenced`, `Digged`, `RoadWork`, `FieldWork`. The load invariant
   `housesMatchTerrain` reads: Fenced, Digged and House lie on a tile if and only if it is in the footprint of a house
   in the matching state (Fenced: all Fenced or Digged; Wood: all Digged; Stone, Done: all House). `houseAt` works
   through all three locks and keeps its linear scan until profiled.
6. **Placement** (P6, P11-P13, K2): the build predicate is computed from terrain on demand, with no cached
   `Passability::Build`. One sim query serves commands and UI: marker kind per tile of a candidate house plan, field
   plan validity per kind, `planAt`, `houseAt`. The revealed-tile hook lives inside it, constant true until phase 4,
   and the unlock rule (K2) is part of it. `PlaceHousePlan` carries the anchor as `House` uses it; the UI converts the
   cursor tile with one footprint helper from the data module. An invalid command is dropped and `PlanRejected` is
   emitted.
7. **Builder assignment** (A2-A8): integer cost `100·max(dx,dy) + 41·min(dx,dy)` plus 500 per builder already on the
   job, with the `WalkConnect` area as an O(1) reachability test and no path length. Per job kind: if jobs outnumber
   idle builders, builders in pool slot order take their cheapest job, else jobs in slot order take the nearest idle
   builder. Ties go to the lower pool slot, which closes the slot-tie TODO of [ADR-0015](0015-economy-g1.md). Job
   order follows #34, idle builders only. Assignment runs for every hand in every tick (#35), after commands, sweep and
   passability update and before logistics, so the pass sees this tick's terrain.
8. **Task** (X3, S4-S13, F1-F9): `BuildTask` is one appended `UnitTask` alternative with a kind (house dig, house
   build, repair, road, corn, wine) and an explicit phase state machine with ticks-left, hooked into `updateUnit` after
   `updateDeliver`. Ticks per hit (S13) are pinned later by a measured scenario. The dig and walk-out walks use A* with
   a predicate that adds the site's own Digged tiles to `Walk`: no new passability layer. Randomness uses stateless
   `RngKey` (domain "work", subject the unit, nonce the tick, salt the purpose), one stream per key and several draws
   ([ADR-0002](0002-simulation-core.md), ADR-0015 §6).
9. **Flatten** (S8): integer, average of up to 12 vertices with half-even rounding as Delphi `Round`, recursion limit
   from the research, applied through the dirty rect.
10. **Field registry** (F7): a sorted sparse map tile to `{kind, stage}`, saved and hashed, the source of truth for "is
    a field" in placement. `stage` is the index in the field stage table of `map_objects.json`; growth age replaces or
    joins it in G3. Every writer also writes the crop object: mission import, F3/F4 completion; the road (P15) and the
    house dig (S7) remove both. Load check: sorted, stage in range, no entry under a Fenced, Digged or House lock, and
    a Wine entry carries a wine-stage object. Corn has no object check: most corn stages have no object and the corn
    tile lives only in the saved look. `TileSurroundings::cropField` is not fed from the registry yet (it would stop
    wolves crossing fields; backlog). The double source ends in G3.
11. **Delivery** (L1-L4): `Delivery` gets `EntityId<Unit> targetUnit` beside `target`, exactly one set. The builder's
    demand state lives in its `BuildTask`; logistics walks the hand's units in slot order filtered by a waiting
    `BuildTask`. Build demands have importance High4. Pair validity: for a site a `WalkRoad` area test between the
    tiles below the entrances; for a builder a walkable tile within radius 1 of it (not its own) in the offer's `Walk`
    area. Construction events set the logistics change flag of [#31](../design/deviations.md) (S20).
12. **Hand locks** (K1-K4): `unlocked[29]` and `lockMode[29]` per hand (Default, Blocked, Granted), saved. Creating a
    house of type X (built or from a mission) permanently unlocks every type with `releasedBy = X`.
13. **Commands** (X1, X2, P14): appended to the `Command` variant and codec, never reordered: `PlaceHousePlan`,
    `RemoveHousePlan`, `AddFieldPlan`, `RemoveFieldPlan`, `DemolishHouse`, `SetRepair`. Explicit add and remove, no
    toggle. The owner is the issuing hand: plan removal touches only its plans, `DemolishHouse` and `SetRepair` on a
    foreign house are dropped. Events `PlanPlaced`, `PlanRejected`, `PlanRemoved`.
14. **Render and UI** (C4, W3-W4, B10): the build reveal reads the imported mask byte per pixel (visible when
    `mask / 255 > 1 - step`), wood body then stone body, no cross-sprite shader; the field `teamMask` is renamed `mask`.
    Plans, tablets and fences come from a draw list `game` builds each frame from the plan pools and tile locks,
    culled to the viewport: no new texture, no map scan. `ui::BuildPanel` is a model drawn by `game`; the UI has no
    placement or fog rule of its own and sends one command per newly entered tile, with a per-drag set of sent tiles.
15. **Save and tick order** (X5, X6): `kWorldSaveVersion` bump without migration. New state is in `visit` and
    `hashState`: plan pools, field registry, build fields, lock arrays, `BuildTask`, the new lock values. Builder tasks
    run in the units phase, site state and demands in the houses phase.

## Alternatives considered

| Option | Why not |
|---|---|
| Separate pool for sites beside `House` | `houseAt`, damage, `destroyHouse`, delivery targets and save would need a second path (note intro) |
| Separate build counters (`buildSupply[2]`) | A branch in delivery arrival and a second set of counters; slot reuse is equivalent and safe at Done (review S1, L2) |
| Cached `Passability::Build` bit | 1 bit over 1M tiles and dirty-rect upkeep for every lock and object change; only commands and the cursor read it (review P11) |
| Remake's toggle commands | Two clicks in one tick can race; explicit add and remove keep the toggle feel in the UI (X1) |
| Fake local plan as prediction | A multiplayer lag hider; not needed in single player, kept as a later hook (M7) |
| Ties by higher index or a creation counter | Only a bit-exact Remake replay needs them; lower slot is stable and equal across peers (review A6) |
| New `Passability::Worker` mask for Digged tiles | One more connectivity layer on 1024² for a single walker; an A* predicate suffices (review S6) |
| Fog test in the UI | Two rules for one placement; revelation is sim state (review M11) |

## Consequences
- **Gains:** the build loop with the original's numbers, deterministic, with placement checked by one rule for cursor
  and command; assignment cost O(builders × jobs) with no path search; no extra passability layer or cached bit.
- **Losses:** old saves stop loading (version bump). Ties by pool slot differ from Remake after slot reuse. The faithful
  hand-over quirk (F9) and the field double source (F7) are kept knowingly.
- **Next:** the roadmap carries the slice list (goal, files, line estimate); implementation follows in the next
  session, starting with a mapping slice. Tests: the critical ones of sim §10 and UI §6 are part of the definition of
  done; the scenario pins of sim §10 go to the review session, after the scenario vocabulary is added.
- **Open (TODO):**
  - `maxBuilders` original values unverified (Remake values used); per-id `canBeRemoved` and `allBlocked` need a dump
    from `mapelem.dat`;
  - mission-placed finished houses: whether import flattens and clears objects (X7); exact ticks per hit (S13);
  - units on a freshly Digged tile (S22) and the faithful hand-over quirk (F9) await the in-game check;
  - builder facing and Work1/Work2 frames (C11); hint hotkey suffix, `kPanelWidth` against the 180 px page (B8, B11);
  - fence end and mission field fences (W8, W9), reveal direction per house and shadows of a site (C3, C4);
  - contaminated masks of bodies above id 400: fallback would be a deviation proposal, decided after the mask test;
  - erase of finished roads and fields (M10) would be a deviation proposal.
