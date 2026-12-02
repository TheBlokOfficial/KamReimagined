# Fog of war

Design note for phase 5, from [deviations #12](deviations.md#d12) (accepted) and the research
[fog-of-war-model.md](../research/kam-remake/fog-of-war-model.md),
[fog-of-war-player.md](../research/kam-remake/fog-of-war-player.md) and the code map
[fog-recon/code-map.md](fog-recon/code-map.md) (pinned to `cdca7e0`).

## What the player sees

**Two modes, a match setting.** `dynamic` (the default) and `classic` (Remake's static fog). Campaign missions default
to `classic`; skirmish, procedural maps and multiplayer to `dynamic`. The mode is part of the match setup and the save,
so all clients and replays share it.

**Classic.** As Remake single player: a tile once explored stays fully visible with everything on it, live; unexplored
is black with a one-tile soft edge.

**Dynamic, two layers.** *Explored* is permanent, as in classic. *Visible* is the tiles inside the current sight of the
hand's units and buildings. Explored but not visible is drawn with a subtle grey (darkened and desaturated), never
black. There:

- enemy units are not drawn;
- enemy houses are drawn as last seen (stage, damage, still standing even if destroyed meanwhile) until the tile is
  seen again;
- map objects, roads and fields are drawn as last seen (a felled forest stays standing until seen again).

Own and allied units and houses are always drawn live.

**Sight sources.** Every own unit except animals, with its `units.dat` sight radius (workers and recruits 4, warriors
9, scout 13 as Remake's code patch); every completed own house with its `houses.dat` sight (market 10 as Remake's
override), always, whether or not a worker is inside (owner, session 140); a house site radius 2. Allies share both
layers (Remake `ShareFOW`, default on).

**Mission data.** `!CLEAR_UP x y r` explores a disc at the start (`r = 255` the whole map). Scripted reveal and cover
(TPR01-03, TPR05) come with the mission events format, not here.

**Animation.** Render-only. A newly explored tile and a tile changing between visible and grey each fade. For the
owner's choice, a temporary debug panel (hotkey) switches live, separately for the two transitions: instant, fade
0.25 s, fade 0.5 s, fade 1 s, and a noise dissolve (the edge advances through an animated value-noise threshold).
After the owner picks one combination the panel and the other variants are removed (owner, session 140).

**Orders under fog, without probing.** The same rules in both modes, so no order gives feedback about what the hand
has not seen ([fog-of-war-player.md](../research/kam-remake/fog-of-war-player.md) L1-L4):

| Remake leak | Here |
|---|---|
| Plans on unexplored tiles refused with `sfxCantPlace` | Kept (refusal looks the same as a terrain refusal) |
| L1: right-click on a hidden house issues an attack | An attack targets only houses the hand knows (visible, or remembered as last seen); otherwise it is a walk order |
| L2, L3: the direction arrow and walk voice depend on passability of unexplored tiles | On an unexplored tile the walk order is always accepted with arrow and voice; the group walks to the nearest reachable tile, as for any unreachable target |
| L4: rally and cut points check the route on unexplored tiles | Accepted on unexplored tiles without the route check |
| Hidden units selectable or attackable | Not selectable, no attack cursor (as Remake) |

In dynamic mode "hidden" for units means not visible; in classic it means not explored.

**Sounds.** World sounds of other hands play only on visible tiles (#64's rule; in classic visible equals explored).
UI sounds and messages for the own hand are not gated.

## Design

**State, in `sim`.** A `FogState` owned by `World`, one entry per hand present in the mission (not per `kMaxPlayers`):

- `explored`: one bit per tile, sticky;
- `viewers`: a `uint16` count per tile of sight sources covering it; visible means `viewers > 0`;
- `seenHouses`: per hand, the last-seen record of each enemy house it has seen (id, type, position, stage, damage
  step, alive), updated when the house's footprint is visible;
- `seenTiles`: per hand, per tile, the last-seen map object and road/field byte, written when a tile turns from
  visible to not visible (and on first exploration); the view reads live data where visible and this memory elsewhere.

Allied sharing is a read-time union over the hand's allies; nothing is copied. In classic mode `viewers` and the
memories are not kept: visible is defined as explored.

**Update.** Tick slot 10a (reserved in [sim.md](../architecture/sim.md)). A source registers when created or completed,
moves its stamp when its rounded tile changes (subtract the old disc, add the new), and unregisters on death, removal
or loss of the house. A disc stamp per radius is precomputed: tile `(x,y)` is covered when any of its four corners
lies within `R` of the source vertex (`dx² + dy² <= R²`), which reproduces Remake's per-vertex disc and its "any
corner revealed" tile rule. Cost is proportional to moving sources times disc area, not to map size, so 1024×1024
maps cost the same per tick as small ones.

**Save and hash.** `explored`, `seenHouses` and `seenTiles` are saved and hashed. `viewers` is derived: rebuilt on
load from units and houses, and hashed only through a test that compares a rebuilt copy with the live one. A world save
version bump.

**Queries.** `sim` exposes `isExplored(hand, tile)`, `isVisible(hand, tile)` and the memories, all read-only and
allies-aware. They replace the `fullyRevealed` stub (`combat_policy.cpp:21`), so the existing gates (sounds, group
attack) become real. Simulation rules that use fog, as in Remake: enemy search (`UnitsHitTestWithinRad`) and the ranged
opponent check use `isVisible` of the searching unit's hand. Order rules (the table above) live in `sim` queries that
both `GameInput` and command apply call, so the preview and the result agree.

**The computer player.** Fog binds the AI through the same queries (#12); a mission flag lets campaign AI ignore it so
scripted attacks still find the player. Wired in the AI ADR.

**Render.** The game layer builds an R8 texture per frame region from the local hand's state: 0 unexplored, a middle
value grey, 255 visible; a second channel holds the per-tile animation phase. The terrain shader samples it bilinearly
per texel (the soft one-tile edge, no vertex triangles), and sprite shaders sample it at the sprite's ground tile.
`WorldDrawFilter::visibleTiles` (`game_session.cpp:174`) hides units; houses and objects outside visible tiles are
drawn from the memories. Animation state is per tile in the view, never in `sim`.

**Multiplayer.** Lockstep clients hold the full state, so a modified client can read through fog. Real protection
needs server-side visibility filtering, which lockstep cannot do; it is out of scope and noted in the backlog.

## Slices

| # | Goal | Files (area) | Lines |
|---|---|---|---|
| F1 | `FogState` with `explored` and `viewers`, sight from `.dat`, stamps, slot 10a, mode in match setup and save, `!CLEAR_UP`, queries replacing `fullyRevealed`; scenario vocabulary `expect explored/visible` | `sim` world, fog, `content` import | ~300 |
| F2 | Render: fog texture, terrain and sprite shading, black/grey, enemy units hidden outside visible | `render`, `game` session | ~250 |
| F3 | Orders without probing: attack only known houses, walk and rally on unexplored tiles accepted, plans on explored only | `sim` queries, `game` input | ~200 |
| F4 | `seenHouses`: last-seen enemy houses, drawn as ghosts | `sim` fog, `game` draw | ~250 |
| F5 | Animation variants and the temporary debug panel | `render`, `game` | ~200 |
| F6 | `seenTiles`: last-seen objects, roads and fields | `sim` fog, `game` draw | ~250 |

F1 and F2 go one after the other in the same session so the owner sees fog from the first merge.
