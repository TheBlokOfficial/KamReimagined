# Fog of war

Design note for phase 5, from [deviations #12](deviations.md#d12) (accepted) and the research
[fog-of-war-model.md](../research/kam-remake/fog-of-war-model.md),
[fog-of-war-player.md](../research/kam-remake/fog-of-war-player.md) and the code map
the fog recon code-map.md (in git history, pinned to `cdca7e0`). Revised after the
design review and its re-review (session 141).

## What the player sees

**Two modes, a match setting.** `dynamic` (the default) and `classic` (Remake's static fog). Campaign missions default
to `classic`; skirmish, procedural maps and multiplayer to `dynamic`; a scenario file without a `fog` header is
`classic`, so existing scenarios keep their meaning. The mode is part of the match setup, chosen in the match setup
menu, and of the save, so all clients and replays share it.

**Classic.** As Remake single player: a tile once explored stays fully visible with everything on it, live; unexplored
is black with a one-tile soft edge.

**Dynamic, two layers.** *Explored* is permanent, as in classic. *Visible* is the tiles inside the current sight of the
hand's units and buildings. Explored but not visible is drawn with a subtle grey (darkened and desaturated), never
black. There:

- enemy units are not drawn, nor are their projectiles, group flags and corpses (hidden like units);
- enemy houses are drawn as last seen (stage, damage, still standing even if destroyed meanwhile) until any vertex of
  the house's view extent is lit again (see Render); the ghost shows no live change: it keeps its last-seen fire,
  without animation or ware piles;
- map objects, roads and fields are drawn as last seen (a felled forest stays standing until seen again); a map object
  is live while its anchor vertex (the tile's top-left) is lit, and a tree's fall animation plays only then.

Own and allied units and houses are always drawn live. Terrain heights are drawn as last seen too (slice S9b): a site
flattened or a mountain mined away in grey must not show while the remembered stone still stands.

**Resources under fog.** Workers (woodcutter, stonemason, miner) act on the real world, as in Remake. The grey tile
shows its last-seen state from the terrain memory (`seenTiles`). No
"?" bubble and no turn-back for workers.

**Sight sources.** Every own unit except animals, with its `units.dat` sight radius (workers and recruits 4, warriors
9, scout 13 as Remake's code patch), also while inside a house (from the entrance tile). A completed house is a
source from its build area only while its assigned worker is inside it, with radius 6 for every type (the root `sight` of
`assets_src/houses/houses.json`, owner, 2026-12-03); a house site never is. Houses without a worker (storehouse, school, inn, barracks, town hall) never see; serfs and
builders entering or leaving change nothing. Remake's completed house always sees with
its `houses.dat` radius (10–18), which made the storehouse, school and inn flicker widely as serfs came and went; the
Market's `market.json` sight applies only if the root value is removed. Planned exception, not implemented: a
watchtower with a recruit inside sees about 1.5 times a soldier's sight (13–14 instead of 9), as a per-house `sight`
key. Own houses are always drawn
live, greyed on grey tiles like plans; last-seen memories are for other hands' houses only. Allies share both layers (Remake `ShareFOW`,
default on); sharing is directed: hand Y receives hand X's reveals iff `alliance(X, Y)` is `Ally` (Design).

**Mission data.** `!CLEAR_UP x y r` explores a disc around `(x+1,y+1)` at the start; `x = 255` explores the whole map
(research model Q2; the earlier `r = 255` reading was wrong). Remake's exception that lets the first storehouse plan
be placed inside these discs (`CheckTileInitialRevelation`) is dropped in S7, with the discs' storage: only
`!CHOOSE_LOC` enables it, and no campaign mission uses that command. Scripted reveal and cover (TPR01-03, TPR05) come with the mission events
format ([mission-events.md](mission-events.md)), not here. Start order, all before tick 1: the initial
stamps, `!CLEAR_UP`, then the mission's start actions, so a scripted cover is never undone. In dynamic mode a cover
ends with `explored = (viewers > 0)`, so a visible tile is always explored.

**Animation.** Render-only. A newly explored tile and a tile changing between visible and grey each fade. For the
owner's choice, a temporary debug panel (hotkey) switches live, separately for the two transitions: instant, fade
0.25 s, fade 0.5 s, fade 1 s, and a noise dissolve (the edge advances through an animated value-noise threshold).
Both transitions default to the 0.25 s fade (`fog_debug_animation.hpp`). After the owner picks one combination the
panel and the other variants are removed (owner, session 140).

**Orders under fog, without probing.** The same rules in both modes, so no order gives feedback about what the hand
has not seen ([fog-of-war-player.md](../research/kam-remake/fog-of-war-player.md) L1-L4). "Hidden" below means not
explored in classic and not visible in dynamic; the grey layer is handled by the player view of terrain, where a check
on live terrain would reveal what changed since the last look.

**Player view of terrain.** One `sim` function answers "what does this hand believe is on this tile" for plan marks,
command validation of plans and the walk arrow: on a visible tile the live terrain; on an explored-grey tile the
`seenTiles` entry if there is one (map object, overlay, field stage and tile lock), else live terrain, which is
unchanged by construction because every change under grey is recorded; on an unexplored tile empty ground (no lock,
no object, no field) with live heights, so the ring that placement reads around a footprint at the edge of the explored
area leaks nothing. UI preview and command apply both call it, so accept and reject match and nothing leaks. Plans are
rechecked when they become visible: at slot 10a, after `viewers` is updated, every plan with at least one tile that
turned visible for the owner this tick is checked again by the placement query through the view, without the
plan itself, and failing plans are removed in plan slot order with `PlanRemoved`. The worker's walk check reads through
the view too, so a plan never vanishes while its tile is grey; opening a site stays on live state, because the worker's
own sight covers the site.

| Remake leak | Here |
|---|---|
| Plans on unexplored tiles refused with `sfxCantPlace` | House, road and field plans can be placed on any explored tile, visible or grey, in both modes (owner, session 141: visible-only would make building a city awkward); only never-explored tiles are refused, looking the same as a terrain refusal. On grey tiles the marks and the command validation read the player view of terrain (above), so neither leaks. Remake's first-storehouse exception is dropped (no mission needs it) |
| L1: right-click on a hidden house issues an attack | An attack targets only houses the hand knows (visible, or remembered as last seen); otherwise it is a walk order, refused on a black-fog tile (rule below). A click on an enemy house in grey fog or in view is an attack order; in black fog it is refused. An attack ordered on a ghost whose house is gone becomes a walk to the house entrance, and the record is erased on arrival (no leak) |
| L2, L3: the direction arrow and walk voice depend on passability of hidden tiles; Remake accepts walk orders into never-seen fog and refuses only forbidden terrain, so the player can probe walkable tiles and enemy positions | Black-fog rule (deliberate deviation, owner decision 2026-12-09): a walk order or rally point on a black-fog tile, one whose vertices are all unexplored for the ordering hand (the same rule as plan placement, so a partly explored tile is not black), is refused. A refusal, like a terrain refusal in Remake, plays the reject (cant-place) sound, with no acknowledgement voice and no order marker; ordinary terrain refusals play it too. Grey tiles stay orderable: the arrow tests only the believed passability of the target through the player view (a per-tile view cannot give connectivity); the WalkConnect comparison runs only for a visible target; see the unreachable-target rule below |
| L4: rally and cut points check the route on hidden tiles | Refused on black-fog tiles (rule above); on grey tiles only the believed passability of the target is checked through the player view; the route check runs for a visible target |
| Hidden units selectable or attackable | Not selectable, no attack cursor (as Remake) |

These gates apply to player and AI orders only, except the black-fog refusal of walk and rally orders, which binds the player alone (AI orders and mission scripts are exempt from it). Orders of mission events are issued with `OrderSource::Mission` and
bypass them, as Remake's script orders are not fog-gated (a scripted attack on a house the AI has not seen still comes).

**Unreachable walk target.** At apply, when the target vertex is impassable or lies in another WalkConnect area than the
group leader, it is replaced by the nearest passable tile of the leader's area, found by a bounded ring search (a
fixed maximum radius) with the tie-break distance, then y, then x. If the search finds nothing the order is dropped.
Today's UI never sends such a target (it calls `canGroupWalkTo` first); this rule is new and pinned by a scenario (walk
into an unexplored lake). A rally or cut point whose target is unreachable when the recruit leaves skips the walk, as
`barracks.cpp:169` does now.

**Sounds.** World sounds of other hands play only on visible tiles (#64's rule; in classic visible equals explored).
UI sounds and messages for the own hand are not gated.

**Replay and spectator.** A replay or spectator view takes a chosen hand's group, or the whole map open; the choice is
a view setting, not simulation state.

## Design

**Sharing, per hand.** Fog state is kept per hand; there are no fog groups. Hand Y receives hand X's reveals iff
`alliance(X, Y)` is `Ally`: the relation is directed and not transitive, as in Remake (`ShareFOW` from the revealer to
its allies). A reveal ORs into the `explored` plane of the owner and of each receiver at reveal time; `viewers` stays per
source owner, and a visibility read walks a precomputed per-hand mask of itself and the hands it receives from. `explored` is sticky, so an alliance break
keeps what the hand has seen. Alliance changes during a match are not supported until a trigger needs them (then a
merge: OR of `explored`, sum of `viewers`, memories by a seen tick added at that point). Mission `fogShare` pairs
(mission events, P4) form no groups any more; whether a scripted exclusion is still needed is open, to be decided with
the mission events slices (TODO).

**State, in `sim`.** A `FogState` owned by `World`, one entry per hand:

- `explored`: one bit per tile, sticky;
- `viewers`: a `uint16` count per tile of sources covering it; visible means `viewers > 0`;
- the source table: one row per source (entity id, owner hand, stamped tile, stamp id), in entity slot order;
- `seenHouses`: the last-seen record of each house the hand has seen of a hand it does not receive reveals from (id,
  owner, type, position, build state and progress, damage, a site's delivered timber and stone), ordered by house id,
  refreshed in full while any vertex of the house's view extent is lit, otherwise left as last seen, and erased when
  such a vertex is lit and the house is gone (entity ids carry a generation, so a record cannot name a newer house in a reused
  slot). Records come only from visibility;
- `seenTiles`: a sparse diff memory, an ordered map tile to the last-seen map object, overlay (road/field byte), field
  stage and tile lock. Written by one `World` hook called from the terrain setters (`setTileObject`, `setTileOverlay`,
  `setTileLock`) and from the field registry set and remove, not at dirty-rect growth (locks and tree stages that keep
  passability do not touch the dirty rect). It writes only when the tile is explored, not visible for the hand and has
  no entry yet; the entry is erased when the tile turns visible. No entry means "as live", which is exact because every
  change under grey is recorded. Size follows the changes made in grey areas, not the map.

The initial revealer (`!CLEAR_UP`) discs are not kept: they only explore at the start, and the first-storehouse
exception that would read them is dropped (S7).

In classic mode `viewers`, the source table and the memories are not kept: visible is defined as explored.

**Update, one mechanism.** Tick slot 10a (reserved in [sim.md](../architecture/sim.md)). Sources are registered,
moved and unregistered only there: at 10a the units and houses are scanned in slot order and each is diffed against the
source table (new: stamp; tile changed: subtract the old disc and add the new; dead, removed or owner changed: subtract
and drop the row). Commands that apply at step 11 (`DemolishHouse`, `RemoveHousePlan`) therefore take effect on the
plane at 10a of the next tick, identically in a live run and after a load. `WorldBuilder` builds the initial stamps.

**Stamps.** One precomputed stamp per radius for units, and one per house type and radius for houses (the union of
discs over the build-area cells). Tile `(x,y)` is covered when any of its four corners lies within `R` of the source
vertex (`dx² + dy² <= R²`), reproducing Remake's per-vertex disc and its "any corner revealed" tile rule. The source
vertex of a unit is the lower-right vertex of its rounded tile (Remake's 1-based centre in our 0-based tiles). The
rounded tile is `tile` until `2*step >= stepTotal`, then `next`; a source moves its stamp only when the rounded tile
changes, not per tick. Cost is proportional to moving sources times disc area, not to map size. If profiling asks,
8 delta stamps per radius (one per step direction) cut a one-tile move from two full discs to about `4R` tiles; the full
stamp stays for jumps. This is an optimisation, not part of the first slices.

**Save and hash.** `explored`, the source table, `seenHouses` and `seenTiles` are saved and
hashed (a few bytes per source; memories sparse). `viewers` is rebuilt on load from the source table, not from current
positions, and a debug invariant check (step 16) compares the rebuilt copy with the live one. A world save version bump
(now 83). The ADR amends the statements in [sim.md](../architecture/sim.md) and
[overview.md](../architecture/overview.md) that visibility is not rebuilt on load and that per-hand counters are saved
and hashed.

**Queries.** `sim` exposes `isExplored(hand, tile)`, `isVisible(hand, tile)` and the memories, all read-only and
read from the hand's own state. They are named so as not to clash with the existing `sim::isVisible(const Unit&)`
(`combat_policy.cpp:25`). They replace the `fullyRevealed` stub (`combat_policy.cpp:21`), so the existing gates (sounds,
group attack) become real. Simulation rules that use fog, as in Remake: enemy search (`UnitsHitTestWithinRad`) and the
ranged opponent check use `isVisible` of the searching unit's hand. Order rules (the table above) live in `sim`
queries that both `GameInput` and command apply call, so the preview and the result agree. Making the stub real may
change existing combat and sound scenarios (archers beyond sight stop shooting): each difference is examined as a
finding and never rewritten to pass.

**The computer player.** Fog binds the AI through the same queries (#12); a mission flag lets campaign AI ignore it so
scripted attacks still find the player. Wired in the AI ADR: the import sets `FogState`'s per-hand `knowsAll` on every
AI hand, so `knowsHouse` and `knowsUnit` (and the attack orders they gate) are true for it alone, never for its
receivers; `isVisible`, and with it combat detection, ignores the flag.

**Render.** The game layer builds an RG8 texture of `(W+1)×(H+1)` vertices from the local hand's own state: channel one 0
unexplored, a middle value grey, 255 visible; channel two the per-vertex animation phase. A vertex texture sampled
bilinearly gives the soft edge exactly as Remake's per-vertex shading, with no vertex triangles. Terrain samples it per
texel. The fog is a pure overlay: everything (terrain, objects, trees, houses) is drawn and then shaded, and a sprite takes the fog
of the ground under each of its pixels, like the terrain beside it; there is no per-object rule (the tree foot rule
is gone). A corner is lit only when every on-map tile around it is visible (or explored, for the explored plane), as
Remake's per-corner shading; a max rule lit an extra ring and made unexplored border tiles look buildable. The plan
gate is unchanged: a tile is explored when any of its corners is revealed (Remake `CheckTileRevelation`).
**One "vertex lit" rule** is used everywhere (`FogState::isVertexLit`, `sim::allTilesAtVertex`) and equals what the
overlay lights. A house is live, and its `seenHouses` record refreshed, while any vertex of its view extent is lit: the
footprint's vertex rectangle plus `viewRowsAbove` rows (`houses.json`, derived from the `Houses.rxx` sprite pivots);
it becomes the ghost when none is. A map object is live while its anchor vertex is lit. Other tile memory (roads,
fields, locks) keeps the tile-visible rule.
`WorldDrawFilter::visibleTiles` (`game_session.cpp:174`) hides units; houses and objects outside visible tiles are
drawn from the memories. Animation state is per vertex in the view, never in `sim`.

**Multiplayer.** Lockstep clients hold the full state, so a modified client can read through fog. Real protection
needs server-side visibility filtering, which lockstep cannot do; it is out of scope and noted in the backlog.

## Tests

Scenario files (`expect explored/visible`, header `fog classic|dynamic`): a tile visible while a unit stands and
explored-not-visible after it leaves; an archer picks no target outside sight; a house destroyed in grey stays in the
memory until seen; a demolish command in the tick before a save, load, and equal hashes for 50 ticks; walk into an
unexplored lake. Unit tests: the exact tile set of a unit at a fixed tile with R = 4, of one house type, and of
`!CLEAR_UP` (disc at `(x+1,y+1)`, whole-map case); a `[kam-remake]` dump of the 28 `houses.dat` sight values; save
round-trip keeps the mode; directed sharing cases (a one-way `Ally` shares one way, a chain A-B-C does not reach C, an enemy does not), and a
`[kam-remake]` test that each ordered pair of campaign missions shares as `alliance(X, Y)` says. Two
more scenarios: an enemy site placed in grey and the own house plan on it accepted; a plan in grey on an enemy road
removed on the tick a scout sees it, not before. No animation tests before the owner picks.

## Slices

| # | Goal | Files (area) | Lines |
|---|---|---|---|
| S1 | Core: `FogState` per hand (directed sharing), unit and house stamps from the data already imported, slot 10a, `explored`, `viewers`, queries, save, hash and rebuild with the invariant check | `sim` world, fog | ~250 |
| S2 | Render, the first visible slice, merged right after S1: fog texture, terrain and sprite shading, black/grey, enemy units hidden outside visible | `render`, `game` session | ~250 |
| S3 | Data and scenario vocabulary: house sight import, `market.json`, header `fog classic\|dynamic`, `expect explored/visible`, the `[kam-remake]` dump of `houses.dat` sight, the mission alliance test | `content`, `data`, tests | ~200 |
| S4 | Gates: `fullyRevealed` replaced, enemy search and ranged check, `!CLEAR_UP` and initial revealers, mode in match setup and save; existing scenario differences examined | `sim`, `content`, `game` | ~200 |
| S5 | Mode selector in the match setup menu | `menu` | ~80 |
| S6 | `seenHouses`: last-seen enemy houses, drawn as ghosts | `sim` fog, `game` draw | ~250 |
| S7 | Orders without probing: attack only known houses, walk and rally on black-fog tiles refused, unreachable-target search, plans refused on never-explored tiles (the first-storehouse exception dropped: no mission needs it); gates for player and AI sources only, `OrderSource::Mission` exempt | `sim` queries, `game` input | ~200 |
| S8 | Animation variants and the temporary debug panel | `render`, `game` | ~200 |
| S9 | `seenTiles`: sparse last-seen object, overlay, field stage, lock, terrain type and vertex heights (stone mining changes the terrain itself), the setter and field registry hook, drawn from the memory; terrain transitions are computed from the player's view (visible live, grey remembered), so a remembered tile next to a newly seen one blends instead of a hard edge (owner, session 145) | `sim` fog, `game` draw | ~250 |
| S10 | Player view of terrain (S9a): the view function incl. unexplored ring, placement queries and marks read it | `sim` build queries, `game` input | ~250 |
| S11 | Plan recheck and grey orders (S9b): slot 10a recheck, worker walk check through the view, arrow and rally on grey targets by believed passability | `sim` plan and group order, `game` input | ~200 |

S1-S11 are done (session 148). Each slice stays within about 300 production lines. S1 and S2 merge back to back so the owner sees fog from the first
merge; S6 precedes S7 because "known house" needs the memory; S10 and S11 follow S9 because the view reads `seenTiles`.
