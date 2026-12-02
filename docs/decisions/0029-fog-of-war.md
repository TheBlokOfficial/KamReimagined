# ADR-0029: Fog of war

- **Status:** Accepted
- **Date:** 2026-12-02
- **Decided by:** orchestrator (see [contract](../../.claude/heliotrop/contract.md), section User decisions), after two
  design reviews (session 141); the player-visible rules are the owner's decisions in
  [deviation #12](../design/deviations.md#d12)

## Context
Phase 5 adds fog of war. Remake's behaviour is in [fog-of-war-model.md](../research/kam-remake/fog-of-war-model.md) and
[fog-of-war-player.md](../research/kam-remake/fog-of-war-player.md), our code map in
[fog-recon/code-map.md](../design/fog-recon/code-map.md). The design note [fog-of-war.md](../design/fog-of-war.md) holds
the detail; its reviews are in [reviews/fog-of-war-review.md](../design/reviews/fog-of-war-review.md). This ADR fixes
the technical decisions and the slices. It does not repeat the note.

## Decision
**Modes.** `dynamic` (default) and `classic` (Remake's static fog), a match setting stored in the save. Campaign
missions default to `classic`; a scenario file without a `fog` header is `classic`.

**State in `sim`.** A `FogState` owned by `World`, one entry per fog group: `explored` bits, `viewers` counts, a source
table, `seenHouses`, `seenTiles` and the initial revealers. In classic mode only `explored` is kept. Details in the
note, section Design.

**Fog groups.** A group is a clique of mutual alliances, fixed at match start; a connected but non-clique set (for
example A-B and B-C allied, A-C not) falls apart into single-hand groups. A `[kam-remake]` test asserts that our
missions have no such alliances, so the fallback never fires in shipped content.

**One update mechanism.** Tick slot 10a (reserved in `sim.md`) scans units and houses in slot order and diffs them
against the source table; sources are registered, moved and removed only there. Stamps are precomputed per radius and
per house type; a tile is covered when any of its corners lies within the radius, as Remake's per-vertex disc. A
house is a source only while an own unit is inside it, and a house site never is (owner, session 143; rule in
[fog-of-war.md](../design/fog-of-war.md)).
Commands that apply at step 11 take effect at 10a of the next tick, the same live and after a load.

**Memories.** `seenHouses` holds the last-seen record of each enemy house. `seenTiles` is a sparse diff of the last-seen
map object, overlay, field stage and tile lock, written by one `World` hook from the terrain setters
(`setTileObject`, `setTileOverlay`, `setTileLock`) and the field registry, when the tile is explored, not visible and
has no entry yet; no entry means "as live".

**Player view of terrain.** One `sim` function gives what a hand believes about a tile: live on a visible tile, the
`seenTiles` entry or live on a grey tile, empty ground with live heights on an unexplored tile. Placement, marks and
command validation read it, so preview and apply agree and nothing leaks. A plan with a tile that turned visible for
the owner's group is rechecked at 10a and removed if it conflicts; the worker's walk check reads through the view. Grey
walk and rally targets check only believed passability. Orders under fog follow the table in the note.

**Queries and gates.** `isExplored(hand, tile)` and `isVisible(hand, tile)` resolve through the group and replace the
`fullyRevealed` stub; enemy search, the ranged check, attack on a known house and world sounds use them. The computer
player is bound by the same queries, with a mission flag to ignore fog; it is wired in the AI ADR.

**Save and hash.** `explored`, the source table, the memories and the initial revealers are saved and hashed.
`viewers` is rebuilt on load from the source table, and a debug invariant check compares it with the live one. World
save version 80. No `float` or `double` in state.

**Amendments to architecture documents.** This ADR amends two statements, and the files change when the code lands:
- [sim.md](../architecture/sim.md): slot 10a is now used (sources and `viewers`), and visibility is rebuilt on load from
  the saved source table instead of being a pure derived value;
- [game-map.md](../architecture/game-map.md): per-hand visibility counters are not saved and hashed as such; `explored`,
  the source table and the memories are, and `viewers` is rebuilt.

**Amendment (session 141, mission events).** From the review of [mission-events.md](../design/mission-events.md),
recorded in [ADR-0031](0031-mission-events.md):
- **Mission orders.** Orders issued with `OrderSource::Mission` bypass the S7 knowledge gates, which bind player and AI
  sources only; Remake's script orders are not fog-gated.
- **Fog-share input.** Fog groups are formed from the relation "mutual `Ally` and the pair not in the mission's
  `fogShare` list"; the `[kam-remake]` alliance test runs over that relation.
- **Start order.** Before tick 1: fog groups, initial stamps, `!CLEAR_UP`, then the mission's start actions (cover and
  reveal). In dynamic mode a cover ends with `explored = (viewers > 0)`, so visible always implies explored.

**Render.** The game layer builds an RG8 vertex texture from the local hand's group (visibility, animation phase) that
terrain and sprites sample; enemy units outside visible tiles are hidden, houses and objects come from the memories.
Animation is per vertex in the view, never in `sim`; the owner picks among the variants with a temporary debug panel.

**Slices.** Each at most about 300 production lines; S1 and S2 merge back to back so fog is visible from the start.

| # | Goal | Files (area) | Lines |
|---|---|---|---|
| S1 | Core: `FogState` per group, stamps from imported data, slot 10a, queries, save, hash, rebuild | `sim` world, fog | ~250 |
| S2 | Render: fog texture, shading, black/grey, enemy units hidden outside visible (first visible slice) | `render`, `game` session | ~250 |
| S3 | Data and scenario vocabulary: house sight import, `market.json`, `fog` header, `expect explored/visible`, `houses.dat` dump, mission alliance test | `content`, `data`, tests | ~200 |
| S4 | Gates: `fullyRevealed` replaced, enemy search, ranged check, `!CLEAR_UP`, initial revealers, mode in setup and save | `sim`, `content`, `game` | ~200 |
| S5 | Mode selector in the match setup menu | `menu` | ~80 |
| S6 | `seenHouses`, enemy houses drawn as last seen | `sim` fog, `game` draw | ~250 |
| S7 | Orders without probing, unreachable-target search, plans refused on never-explored tiles, first-storehouse exception with the campaign mission check (dropped if no mission needs it) | `sim` queries, `game` input | ~200 |
| S8 | Animation variants and the temporary debug panel | `render`, `game` | ~200 |
| S9 | `seenTiles` and its setter hook, drawn from the memory | `sim` fog, `game` draw | ~250 |
| S10 | Player view of terrain, placement queries and marks read it | `sim` build queries, `game` input | ~250 |
| S11 | Plan recheck at 10a, worker walk check through the view, grey arrow and rally | `sim` plan and group order, `game` input | ~200 |

## Alternatives considered
- **Per-hand state with a read-time union of allies** → needs a rule for which ally's memory wins and costs a plane per
  hand; groups are fixed at start.
- **Fog groups as connected components of the alliance matrix** → shares too much when alliances are not transitive,
  which Remake never does.
- **Dense per-tile memory of the last-seen map** → size follows the map; the sparse diff follows the changes in grey areas.
- **Memory kept in the view** → misses transitions when several ticks run per frame and needs its own save section.
- **Live terrain for validation on grey tiles** → leaks what changed since the last look, as Remake does.
- **Pure derived `viewers` without a source table** → rebuilding from current positions differs from a live run for
  commands applied between ticks.
- **Visibility triangles per vertex in the renderer** → a bilinearly sampled vertex texture gives the same soft edge.
- **Server-side filtering against map hacks** → lockstep cannot do it; out of scope and noted in the backlog.

## Consequences
We gain fog with deterministic state, exact saves and replays, and orders that give no feedback about unseen ground,
at the cost of a view function that every plan query reads and a hook in the terrain setters. We accept the small leak
of live heights and that a modified lockstep client can read through fog. Next: S1 and S2, then the slices above; the
architecture files `sim.md` and `game-map.md` are edited when the code lands.
