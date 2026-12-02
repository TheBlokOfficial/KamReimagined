# Fog of war

Design note for phase 5, from [deviations #12](deviations.md#d12) (accepted) and the research
[fog-of-war-model.md](../research/kam-remake/fog-of-war-model.md),
[fog-of-war-player.md](../research/kam-remake/fog-of-war-player.md) and the code map
[fog-recon/code-map.md](fog-recon/code-map.md) (pinned to `cdca7e0`). Revised after the
[design review](reviews/fog-of-war-review.md).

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

- enemy units are not drawn, nor are their projectiles, group flags, corpses and house fire (hidden like units);
- enemy houses are drawn as last seen (stage, damage, still standing even if destroyed meanwhile) until the tile is
  seen again;
- map objects, roads and fields are drawn as last seen (a felled forest stays standing until seen again).

Own and allied units and houses are always drawn live. Terrain heights are drawn live (a site flattened in grey shows;
a small leak, accepted).

**Sight sources.** Every own unit except animals, with its `units.dat` sight radius (workers and recruits 4, warriors
9, scout 13 as Remake's code patch), also while inside a house (its tile; harmless next to the house's own sight); every
completed own house, always, whether or not a worker is inside (owner, session 140), seeing from every cell of its
build area: the union of discs of the house's `houses.dat` sight radius centred on each cell (Remake's activated-house
reveal). Market sight is 10 as Remake's override, kept in `assets_src/houses/market.json`, not in code. A house site
(an entity, not a plan) sees radius 2, in dynamic mode only, as Remake. Allies share both layers (Remake `ShareFOW`,
default on); the sharing direction is defined by the fog groups in Design.

**Mission data.** `!CLEAR_UP x y r` explores a disc around `(x+1,y+1)` at the start; `x = 255` explores the whole map
(research model Q2; the earlier `r = 255` reading was wrong). The discs are also kept per fog group as initial
revealers: the first storehouse plan may be placed inside them even on a tile that is not visible (Remake
`CheckTileInitialRevelation`, `dist² < r²`). Scripted reveal and cover (TPR01-03, TPR05) come with the mission events
format, not here.

**Animation.** Render-only. A newly explored tile and a tile changing between visible and grey each fade. For the
owner's choice, a temporary debug panel (hotkey) switches live, separately for the two transitions: instant, fade
0.25 s, fade 0.5 s, fade 1 s, and a noise dissolve (the edge advances through an animated value-noise threshold).
After the owner picks one combination the panel and the other variants are removed (owner, session 140).

**Orders under fog, without probing.** The same rules in both modes, so no order gives feedback about what the hand
has not seen ([fog-of-war-player.md](../research/kam-remake/fog-of-war-player.md) L1-L4). "Hidden" below means not
explored in classic and not visible in dynamic; the grey layer is handled by the player view of terrain, where a check
on live terrain would reveal what changed since the last look.

**Player view of terrain.** One `sim` function answers "what does this hand believe is on this tile" for plan marks,
command validation of plans and the walk arrow: on a visible tile the live terrain; on an explored-grey tile the
`seenTiles` entry if there is one, else live terrain, which is unchanged by construction. UI preview and command
apply both call it, so accept and reject match and nothing leaks. A plan that conflicts with the real state stays until
the tile becomes visible to the owner or a worker reaches it, and is then removed the way a blocked plan is removed
today.

| Remake leak | Here |
|---|---|
| Plans on unexplored tiles refused with `sfxCantPlace` | House, road and field plans can be placed on any explored tile, visible or grey, in both modes (owner, session 141: visible-only would make building a city awkward); only never-explored tiles are refused, looking the same as a terrain refusal. On grey tiles the marks and the command validation read the player view of terrain (below), so neither leaks. Exception: the first storehouse inside the initial revealers |
| L1: right-click on a hidden house issues an attack | An attack targets only houses the hand knows (visible, or remembered as last seen); otherwise it is a walk order |
| L2, L3: the direction arrow and walk voice depend on passability of hidden tiles | On an unexplored tile the walk order is always accepted with arrow and voice; on a grey tile the arrow uses the player view of terrain; see the unreachable-target rule below |
| L4: rally and cut points check the route on hidden tiles | Accepted on unexplored tiles without the route check; on grey tiles checked against the player view |
| Hidden units selectable or attackable | Not selectable, no attack cursor (as Remake) |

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

**Fog groups.** Fog state is kept per fog group, not per hand: hands that share fog are fixed at match start as the
connected sets of the symmetric part of the alliance matrix (`a` and `b` both `Ally` towards each other). A one-way
`Ally` entry does not share fog (Remake shares from the revealer to its allies; the difference shows only in
asymmetric setups, which the setup menu does not offer). A hand reads its group's state, so there is no read-time union
and no "which ally's memory wins" question; 27 hands in 2 teams cost 2 planes. Alliance changes during a match are
not supported until a trigger needs them (then a merge: OR of `explored`, sum of `viewers`, memories by a seen tick
added at that point).

**State, in `sim`.** A `FogState` owned by `World`, one entry per fog group (not per `kMaxPlayers`):

- `explored`: one bit per tile, sticky;
- `viewers`: a `uint16` count per tile of sources covering it; visible means `viewers > 0`;
- the source table: one row per source (entity id, owner group, stamped tile, stamp id), in entity slot order;
- `seenHouses`: the last-seen record of each enemy house the group has seen (id, type, position, stage, damage step,
  alive), ordered by house id, refreshed while any footprint tile is visible and otherwise left as last seen (entity
  ids carry a generation, so a record cannot name a newer house in a reused slot);
- `seenTiles`: a sparse diff memory, an ordered map tile to last-seen map object and road/field byte. Written at the
  terrain write point (the functions that grow the tick dirty rect) only when the tile is explored, not visible for the
  group and has no entry yet; erased when the tile turns visible. No entry means "as live", which is exact because
  every change under grey is recorded. Size follows the changes made in grey areas, not the map.
- the initial revealer discs.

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

**Save and hash.** `explored`, the source table, `seenHouses`, `seenTiles` and the initial revealers are saved and
hashed (a few bytes per source; memories sparse). `viewers` is rebuilt on load from the source table, not from current
positions, and a debug invariant check (step 16) compares the rebuilt copy with the live one. A world save version bump
(now 80). The ADR amends the statements in [sim.md](../architecture/sim.md) and
[game-map.md](../architecture/game-map.md) that visibility is not rebuilt on load and that per-hand counters are saved
and hashed.

**Queries.** `sim` exposes `isExplored(hand, tile)`, `isVisible(hand, tile)` and the memories, all read-only and
resolved through the hand's group. They are named so as not to clash with the existing `sim::isVisible(const Unit&)`
(`combat_policy.cpp:25`). They replace the `fullyRevealed` stub (`combat_policy.cpp:21`), so the existing gates (sounds,
group attack) become real. Simulation rules that use fog, as in Remake: enemy search (`UnitsHitTestWithinRad`) and the
ranged opponent check use `isVisible` of the searching unit's hand. Order rules (the table above) live in `sim`
queries that both `GameInput` and command apply call, so the preview and the result agree. Making the stub real may
change existing combat and sound scenarios (archers beyond sight stop shooting): each difference is examined as a
finding and never rewritten to pass.

**The computer player.** Fog binds the AI through the same queries (#12); a mission flag lets campaign AI ignore it so
scripted attacks still find the player. Wired in the AI ADR.

**Render.** The game layer builds an RG8 texture of `(W+1)×(H+1)` vertices from the local hand's group: channel one 0
unexplored, a middle value grey, 255 visible; channel two the per-vertex animation phase. A vertex texture sampled
bilinearly gives the soft edge exactly as Remake's per-vertex shading, with no vertex triangles. Terrain samples it per
texel; sprites sample it at their ground tile. Whether that lights a whole house whose roof overlaps black ground,
where Remake's screen-space multiply darkens it, is for the owner to judge once the first render is visible.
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
round-trip keeps the mode. No animation tests before the owner picks.

## Slices

| # | Goal | Files (area) | Lines |
|---|---|---|---|
| S1 | Sim core: `FogState` per group, source table, stamps, slot 10a, `explored`, `viewers`, save and hash, sight from `.dat` and `market.json`, queries, scenario header `fog classic\|dynamic` and `expect explored/visible` | `sim` world, fog, `content` import, `data` | ~300 |
| S2 | Gates: `fullyRevealed` replaced, enemy search and ranged check, `!CLEAR_UP` and initial revealers, mode in match setup and save; existing scenario differences examined | `sim`, `content`, `game` | ~200 |
| S3 | Render: fog texture, terrain and sprite shading, black/grey, enemy units hidden outside visible | `render`, `game` session | ~250 |
| S4 | Mode selector in the match setup menu | `menu` | ~80 |
| S5 | `seenHouses`: last-seen enemy houses, drawn as ghosts | `sim` fog, `game` draw | ~250 |
| S6 | Orders without probing: attack only known houses, walk and rally on hidden tiles accepted, unreachable-target search, plans refused on unexplored tiles | `sim` queries, `game` input | ~200 |
| S7 | Animation variants and the temporary debug panel | `render`, `game` | ~200 |
| S8 | `seenTiles`: sparse last-seen objects, roads and fields | `sim` fog, `game` draw | ~250 |
| S9 | Player view of terrain: plans on explored-grey tiles, marks, validation and walk arrow read it; conflicting plans removed when seen | `sim` queries and plan apply, `game` input | ~150 |

S1 to S3 go one after the other in the same session so the owner sees fog from the first merge. S5 precedes S6 because
"known house" needs the memory.
