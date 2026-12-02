# Review: fog-of-war design note

**Target.** [fog-of-war.md](../fog-of-war.md) (phase 5, uncommitted), against deviations
[#12](../deviations.md#d12) and [#64](../deviations.md#d64), the research
[fog-of-war-model.md](../../research/kam-remake/fog-of-war-model.md) and
[fog-of-war-player.md](../../research/kam-remake/fog-of-war-player.md), the code map
[fog-recon/code-map.md](../fog-recon/code-map.md), [sim.md](../../architecture/sim.md),
[overview.md](../../architecture/overview.md), and our code at `cdca7e0` only where the note makes a claim about it.
Remake's code was not read. Owner decisions listed in the brief (two modes, two layers, houses always see, last-seen
houses and objects, anti-probing rules, live-switchable animation panel) are not reopened.

**Verdict: request changes.** The player-facing part is sound and the sim/view split is mostly right (visibility in
`sim` for AI, MP and the combat rules; animation in the view). Three design points must change before the ADR: the
derived `viewers` plane cannot be rebuilt from current positions without diverging after a command at step 11; the
per-hand memories with a read-time allied union have no rule for which ally's memory wins; and a dense, saved and
hashed `seenTiles` plane costs up to tens of MB per save and hash. The anti-probing table covers unexplored tiles but
not the grey layer, where live terrain checks leak what changed since last seen. The slice list needs a split of F1,
a missing mode-selection UI and a reorder of F3/F4.

## Verified claims

- `fullyRevealed` stub at `src/sim/src/combat_policy.cpp:21-23`, returns true: correct. Callers include the attack
  gate `src/game/src/group_attack.cpp:10` and the sound gates `src/game/src/sound_director.cpp:408-500`.
- `WorldDrawFilter::visibleTiles` fed empty at `src/game/src/game_session.cpp:174-175`: correct.
- Slot 10a reserved at `docs/architecture/sim.md:25`; but `sim.md:84-85` says visibility "cannot be rebuilt on load"
  and is saved and hashed, and `game-map.md:33` says the per-hand counters are saved and hashed. The note contradicts
  both without saying so (finding 1).
- Save version: `kWorldSaveVersion = 80` (`src/sim/include/kr/sim/world_save.hpp:20`); a bump is the right mechanism.
- Entity ids carry a generation (`src/sim/include/kr/sim/entity_id.hpp:8-16`), so a remembered house id cannot name a
  newer house in a reused slot.

## Elements

| Element | Kind | Verdict | Pin with a test / note |
|---|---|---|---|
| Two modes as a match setting, in setup and save | Observable | keep | save round-trip keeps the mode; menu UI missing from slices (F7) |
| Classic = Remake static: explored stays live, black elsewhere, one-tile soft edge | Observable | keep | scenario `expect explored` after a walk; edge is render (F14) |
| Dynamic: explored + visible, grey between | Observable (#12) | keep | scenario: tile visible while a unit stands, explored-not-visible after it leaves |
| Enemy units hidden outside visible; own/allied live | Observable | keep | |
| Enemy houses and map objects as last seen | Observable (owner) | keep behaviour, replace storage (F2, F3) | scenario: house destroyed while grey stays in memory until seen |
| Unit sight from `unit.dat`, scout 13, animals none | Observable | keep | stamp test with the research numbers (4/9/13) |
| House sight from `houses.dat`, market 10 | Observable | keep numbers, fix shape (F6) | dump the 28 values in a `[kam-remake]` test; market 10 in `assets_src/houses/market.json`, not code |
| House site radius 2 | Observable | open (F12): dynamic only, as Remake? | |
| Allies share both layers | Observable | keep, define direction (F9) | |
| `!CLEAR_UP x y r` | Observable | keep, verify the whole-map trigger (F11) | import test: disc at `(x+1,y+1)`, whole-map case |
| Disc rule `dx²+dy² <= R²` per vertex, tile = any corner | Observable | keep, pin centre and rounded tile (F10) | exact tile set for a unit at a fixed tile, R = 4 |
| Reveal on rounded-tile change, not per tick | Observable | keep | |
| Enemy search and ranged opponent check gated by visibility | Observable | keep | scenario: archer does not pick a target outside sight |
| Order rules table (L1-L4) | Observable | keep for unexplored; extend to grey (F4); define unreachable walk (F5) | scenarios per row |
| Sounds on visible tiles only (#64) | Observable | keep | already routed through the stub; no change in `game` |
| Animation render-only, debug panel | Observable (look) | keep | no tests before the owner picks |
| `FogState` in `World`, per hand present | Internal | replace with per fog group (F2) | |
| `explored` bit plane, saved and hashed | Internal | keep | |
| `viewers` uint16 counts, derived, rebuilt on load | Internal | replace rebuild source (F1) | rebuild-equals-live test after a mid-tick-to-save gap |
| `seenHouses` per hand | Internal | keep in `sim` (the attack rule needs it), ordered by house id, per fog group | |
| `seenTiles` dense per hand | Internal | replace with sparse diff memory (F3) | |
| Read-time allied union | Internal | replace for memories (F2); keep for live layers if groups are rejected | |
| Order rules as `sim` queries shared by `GameInput` and apply | Internal | keep | |
| Render: per-frame fog texture, terrain shader, sprite sampling | Internal, visible edge | keep, open on sprite shading (F14) | |
| MP: lockstep cannot hide state, backlog | Internal | keep | |

## Findings (ranked by impact)

**F1 — blocker. `viewers` rebuilt from current positions diverges from the live plane.** Cost: small. Risk if left:
desync after load. The note updates sources at slot 10a, but `DemolishHouse` (`src/sim/include/kr/sim/command.hpp:111`)
and `RemoveHousePlan` (`:88`) apply at step 11, after 10a. Scenario: tick T, a demolish command removes an own house
whose sight alone covers an enemy; the save is taken after T. The live plane still holds the house's stamp until 10a of
T+1, so at step 7 of T+1 an own warrior's enemy search sees the enemy; the loaded run, rebuilt from current houses,
does not. The hashes match at the save and diverge a tick later. The note also mixes "registers when created or
completed" (eager, mid-tick) with "slot 10a" (batched), which are two different timings. **Fix:** one mechanism: at
10a, scan units and houses in slot order and diff each against a saved **source table** (entity id, owner, stamped
tile, stamp id); stamp, move, unregister (dead, removed, owner changed) only there; build the initial stamps in
`WorldBuilder`. Save and hash the table (a few bytes per source); rebuild `viewers` from the table on load. Update
`sim.md:84-85` and `game-map.md:33` in the ADR. Test: scenario with a demolish command in the tick before a save,
load, compare hashes for 50 ticks, plus the rebuilt-equals-live check in the debug invariant step (16).

**F2 — major. Per-hand memories under a read-time allied union have no winner rule.** Cost: medium. Risk: the grey
layer shows a forest one ally remembers and a clearing another remembers, depending on lookup order. A hand's memory is
written when its own visibility drops, but its allies keep seeing live, so with two allies each holding a record of
the same tile or house there is no "last seen" without a seen-tick per record. **Fix (recommended):** keep fog state
per **fog group** (hands that share fog, fixed at match start from the alliance matrix): one `explored`, `viewers`,
source set and memory per group; a hand reads its group. It removes the union at read time, cuts memory and update
cost (27 hands in 2 teams are 2 planes) and makes memory transitions well defined. Open for the orchestrator: asymmetric
alliances (F9) and alliance changes by future triggers (merge = OR of explored, sum of viewers, memories by a seen tick
added then). Alternative with the same behaviour: per-hand memories with a seen-tick per record, newest wins (4 more
bytes per record, more code).

**F3 — major. Dense `seenTiles` per hand is saved and hashed.** Cost: medium. Risk: save size and hash time. At
1024×1024 with 2 bytes per tile it is 2 MB per hand, up to 54 MB for 27 hands, hashed byte by byte by FNV-1a (Q-H4 in
ADR-0002 is still open). It also needs a copy on every visible-to-grey transition, i.e. on the trailing edge of every
moving disc. **Fix:** a sparse **diff memory** per fog group: an ordered map tile → last-seen object and road/field
byte, written at the terrain write point (the functions that grow the tick dirty rect) only when the tile is explored
and not visible for that group and has no entry yet; erased when the tile turns visible. No entry means "as live",
which is exact because every change under grey is recorded. Size follows the changes made in grey areas, not the map.
`seenHouses` likewise: a record per known house (ordered by id), refreshed while any footprint tile is visible,
otherwise left as last seen.

**F4 — major. The grey layer leaks through placement and walk checks.** Cost: small in sim, an owner decision. Risk:
a probe the note intends to close. The table only covers unexplored tiles. On an explored-not-visible tile in dynamic
mode, the house-plan marks and the refusal use live terrain, so an enemy house built in grey since the last look shows
as red marks in its exact shape, and `canGroupWalkTo` (`src/sim/src/group_order.cpp:137-154`) drops the direction arrow
over it (L2/L3 again). Felled forest likewise lets a plan through where trees are drawn. **Fix:** walk and rally on
tiles that are not visible behave as on unexplored tiles (always accepted). For plans, open for the owner: (a) plans
only on visible tiles in dynamic mode (own houses always see, so own land is mostly visible; recommended, simplest),
or (b) marks computed against the memory and the plan cancelled later when the live check fails. Either is player
visible, so it goes to deviations.md under #12.

**F5 — major. "Walks to the nearest reachable tile, as for any unreachable target" is not existing behaviour.** Cost:
small to medium. Risk: undefined group behaviour and a failed A* over a whole 1024² area. Today the UI never sends an
unreachable walk (`group_march.cpp:83,113` call `canGroupWalkTo`); `orderGroupWalk` accepts any vertex
(`group_order.cpp:119-135`), and what members do with a target in another WalkConnect area is not defined in the note.
**Fix:** at apply, when the target is impassable or in another WalkConnect area than the leader, replace it by the
nearest passable tile in the leader's area by a bounded ring search with an explicit tie-break (distance, then y, then
x); pin with a scenario (walk into an unexplored lake). Same for rally and cut points when the recruit leaves
(`barracks.cpp:169` currently skips the walk silently, which is acceptable and leak-free).

**F6 — major. House sight shape is not Remake's.** Cost: small. Risk: visibly smaller house sight. The research
(model, "When reveal is applied") says an activated house reveals from **every build-area cell**, a union of discs
centred at `pos + (K-4, I-4)`; the note implies one disc. **Fix:** precompute one stamp per house type and radius as the
union of discs over its build-area cells; pin the tile set for one house type. The 28 house sight values are
unverified: F1 dumps them in a `[kam-remake]` test; market 10 goes into `assets_src/houses/market.json` (no house JSON
carries sight today), not into code.

**F7 — major. Slice F1 is over size and the list misses pieces.** Cost: plan only. F1 bundles state, stamps, slot,
sight into sim rules, mission import, match setup, save, scenario words and the gate switch (~400+ lines across `sim`,
`content`, `data`). Missing: the mode selector in the match setup UI (`menu`), the scenario default mode, and the
effect of making `fullyRevealed` real on existing combat and sound scenarios (archers beyond sight may stop
shooting): they must be examined, never rewritten to pass. **Fix:** F1a sim core (source table, stamps, 10a, explored,
viewers, save, sight in rules, `expect explored/visible`, scenario header `fog classic|dynamic`), F1b gates
(`fullyRevealed` replaced, enemy search, ranged check, `!CLEAR_UP`, mode in match setup and save), F2 render right
after, a small menu slice for the mode selector. Move F4 (`seenHouses`) before F3, because F3's "remembered houses"
needs it, or give F3 an interim "known = visible (dynamic) / explored (classic)".

**F8 — minor. Per-tick stamping cost can be cut cheaply.** A single-tile move subtracts and adds two full discs
(~380 tiles each at R = 9, ~700 at R = 13). With 2 000 warriors moving about one tile in 6 ticks that is ~250 000
counter writes per tick: affordable, but 8 precomputed delta stamps per radius (one per step direction) reduce it to
~4R tiles. Optional, keep the full-stamp path for jumps.

**F9 — minor. Ally direction undefined.** `Alliance` has only `Ally` and `Enemy`
(`src/sim/include/kr/sim/combat_policy.hpp:17`), so any hand not set as enemy shares fog, and the matrix can be
asymmetric. Remake shares from the revealer to the revealer's allies (`RevealForTeam`). **Fix:** state the direction
(recommended: union over hands `a` with `alliance(a, h) == Ally`, as Remake), or build fog groups from the symmetric
part only (F2).

**F10 — minor. Source vertex and rounded tile unpinned.** `Unit` has `tile`, `next`, `step`, `stepTotal`
(`src/sim/include/kr/sim/unit.hpp:827-830`) and no rounded position. Define it (e.g. `next` once `2·step >= stepTotal`)
and the source vertex (Remake's 1-based centre is the tile's lower-right vertex in our 0-based tiles); pin with an
exact tile-set test.

**F11 — minor. `!CLEAR_UP` whole-map trigger disagrees with the research.** Note: `r = 255`; research model Q2:
`x = 255`. Ask the researcher to confirm. The research also lists "initial revealers" for the first storehouse
(`dist² < r²`); the note drops it. Say whether missions with a storehouse to place exist in our set.

**F12 — minor. House site radius 2 in classic mode.** Remake reveals around plans and sites only in dynamic mode;
the note applies it in both. Recommend dynamic only, and say whether a plan (not a house entity in our model) counts
or only a site.

**F13 — minor. Unstated cases.** Units inside houses (recommend: still sources at their tile; harmless next to the
house's own sight), enemy projectiles, group flags, corpses and house fire in grey (recommend: hidden like units),
replay and spectator fog hand, owner change (none today; owner is written at creation, and the source table of F1
handles it later), terrain heights of a site flattened in grey (drawn live: small leak, accept or note), the name clash
with the existing `sim::isVisible(const Unit&)` (`combat_policy.cpp:25`).

**F14 — minor, owner look. Render details.** "R8 texture ... a second channel" should read RG8. A per-tile texture
sampled bilinearly puts the gradient between tile centres, half a tile off Remake's per-vertex edge; a
`(W+1)×(H+1)` vertex texture matches Remake exactly at no extra cost. Sampling sprites at their ground tile lights a
whole house whose roof overlaps black ground, where Remake's screen-space multiply darkens it; open for the owner after
F2 is visible.

## Sim/view split

Right as proposed: `explored`, `viewers`, sources and `seenHouses` belong in `sim` (combat rules, the attack rule,
AI, saves, replays of any hand); animation and texture building belong in `game`/`render`. `seenTiles` has no `sim`
reader today but still belongs in `sim` as the sparse diff of F3, because a view-side memory misses transitions when
several ticks run per frame and would need its own save section.

## Re-review (session 141)

**Target.** [fog-of-war.md](../fog-of-war.md) at `708118c`, against the findings above, deviation [#12](../deviations.md#d12)
(owner decisions, not reopened) and our code where the note's mechanism touches it. Remake's code was not read.

**Verdict: approve with changes.** F1, F2, F5, F6, F7 (split, menu slice, scenario default, examined differences,
S5 before S6), F8, F10, F11 (`x = 255`, initial revealers), F12, F13 and F14 are resolved in the text and agree with
the rest of the note. The new F4 mechanism is deterministic: the player view is a pure function of saved and hashed
state (`explored`, `viewers` rebuilt from the source table, `seenTiles`), and because an entry is written only on the
first change under grey, what the hand believes stays the same while the tile stays grey. Preview and apply can differ
only when the tile turned visible in between, which leaks nothing. Groups (F2) and the sparse memory (F3) fit it: the
view reads the hand's group, and "no entry = live" is the right default. It still leaks in four places, and its
removal timing is not defined (R1-R4). F9 is sound for teams but not for non-transitive alliances (R6). The slice list
breaks the slice-order rule at the start (R5). None of these is a blocker; all are text fixes before the ADR.

**R1 — major. The view does not hold what placement reads, and the write point misses changes.** `seenTiles` keeps the
map object and the road/field byte and is written where the tick dirty rect grows. Placement also reads the tile lock
of the tile and its 3x3 ring (`src/sim/src/build_query.cpp:49-60`, `:172-179`, `:221`). Locks are written by
`setTileLock` (13 call sites in `build_dig.cpp`, `build_field.cpp`, `plan.cpp`, `world_houses.cpp`) and are not
dirty-rect writes. Tree stage changes that keep passability skip the dirty rect too (`src/sim/src/tree_growth.cpp:159-163`).
Scenario: an enemy opens a site (`Fenced`/`Digged`) or starts a road (`RoadWork`) on grey ground after the last look.
The view falls back to live locks and the house cursor shows `Block` marks in the site's exact shape (the old F4 leak),
and grey forests grow live. "Unchanged by construction" (note line 57) is then false. **Fix:** an entry holds object,
overlay, field stage and lock. It is written by one `World` hook called from the terrain setters (`setTileObject`,
`setTileOverlay`, `setTileLock`) and from field registry set and remove, not at dirty-rect growth. Edit note lines
101-104 and 55-58. Test: a scenario where an enemy site is placed in grey and the own house plan on it is accepted.

**R2 — major. The view is undefined on unexplored ring tiles.** A footprint must be explored, but `unlockedAround`
and the neighbour block pass (`build_query.cpp:53-59`, `:172-179`) read the locks of the ring, which can be unexplored.
Scenario: a plan at the edge of the explored area shows `Block` next to an unseen enemy house. **Fix:** define the
view on an unexplored tile as empty ground: no lock, no object, no field, live heights (heights are already an
accepted leak). Add it to the "Player view of terrain" paragraph.

**R3 — major. The walk arrow and rally check need connectivity, which a per-tile view cannot give.**
`canGroupWalkTo` compares live WalkConnect areas (`src/sim/src/group_order.cpp:152-153`). Scenario: a row of enemy houses
built in grey cuts a valley off. The target tile is believed passable, but the arrow disappears, which is L2 again.
**Fix:** on a grey target, the arrow and the rally and cut check test only the believed passability of the target
tile through the view. The WalkConnect comparison runs only for a visible target, and apply resolves the rest with the
unreachable-target rule. Edit table rows L2/L3 and L4 and the view paragraph.

**R4 — major. When a conflicting plan is removed is not defined, and today's worker check leaks.** Today no rule
removes blocked plans on its own. A field plan is dropped on every walk tick of its assigned worker against live state
(`src/sim/src/build_task.cpp:48-57`), and a house plan at `openSite` (`src/sim/src/plan.cpp:233-234`). Scenario: a road
plan on grey ground where an enemy road now lies. A worker sets out from far away, and on the first walk tick the plan
vanishes with `PlanRemoved` while the tile is still grey. **Fix:** state one rule. At 10a, after `viewers` is
updated, every plan with at least one tile that turned visible for the owner's group this tick is checked again by the
placement query through the view, without the plan itself. Failing plans are removed in plan slot order with
`PlanRemoved`. The walk check (`build_task.cpp:54`) also reads through the view. `openSite` stays live, because the
worker's own sight covers the site. Replace "or a worker reaches it" with "or the worker opens the site", and write
"visible to the owner's group". Test: a scenario where a plan in grey on an enemy road is removed on the tick a scout
sees it, not before.

**R5 — major. The slice order and sizes break the contract rule.** S1 cannot be seen in game, spans `sim`, `content`,
`data` and the scenario grammar, and ~300 lines is optimistic: source-table diffing, house union stamps,
save/rebuild/invariant, sight import and two scenario words. "S1 to S3 in one session" does not make the first merge
visible. S9 at ~150 is low: `build_query.cpp` reads terrain directly in six places and needs a view parameter, plus the
10a recheck (R4) and the walk and rally changes (R3). **Fix:** S1 is the core: `FogState` per group, unit and house
stamps from the data already imported, 10a, queries, save/hash/rebuild (~250). S2 is the render and is the first
visible slice, merged right after S1. S3 is data and scenario vocabulary: house sight import, `market.json`, header and
`expect`, the `[kam-remake]` dump. S4 is the gates. Split S9 into S9a (view, placement, marks) and S9b (10a recheck,
walk check, arrow and rally), and drop the line 177 sentence.

**R6 — minor. Fog groups as connected components share too much when alliances are not transitive.** With A↔B and
B↔C mutual allies and A–C enemies, the component {A,B,C} gives A the sight of C, which Remake never does (C reveals only
to its own allies). MapEd forces symmetry but not transitivity (`combat-alliances.md` §3). Hand-written missions set one
side at a time (`src/content/src/mission_terrain.cpp:511-521`), so "the setup menu does not offer" does not cover
missions. **Fix:** a group is a component only when it is a clique of mutual allies. Otherwise each hand of that
component is its own group (no sharing). Add a `[kam-remake]` test over our mission set asserting that it has no
asymmetric and no non-transitive alliance, so the fallback never fires in shipped content. With clique groups,
`ownOrAllied` in placement (`build_query.cpp:33-36`) matches the group. Answer to brief Q3: sound for teams, with this
fix.

**R7 — minor. F11 is half answered.** Whether missions in our set ask for a first storehouse inside the initial
revealers is not stated. **Fix:** one sentence after the researcher checks; if none do, move the revealer exception to
the mission events slice.
