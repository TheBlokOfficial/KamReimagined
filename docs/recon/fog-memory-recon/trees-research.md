# Trees growing on grey fog tiles: research

Read-only investigation, nothing built or run. Everything below is from code reading; the symptom itself was not reproduced.

## 1. What the fog design says grey tiles remember

Specified, not excluded. `docs/design/fog-of-war.md`:
- L24-28: on grey tiles "map objects, roads and fields are drawn as last seen (a felled forest stays standing until seen again); a map object is live while its anchor vertex (the tile's top-left) is lit, and a tree's fall animation plays only then."
- L30-31: terrain heights as last seen; L33-35 grey tile shows "its last-seen state from the terrain memory (`seenTiles`)".
- L125-130: `seenTiles` = sparse diff of map object, overlay (road/field byte), field stage, tile lock; written from the terrain setters (`setTileObject`, `setTileOverlay`, `setTileLock`) and the field registry; saved and hashed (L152-153).
- L186-187: "houses and objects outside visible tiles are drawn from the memories."
- ADR-0029 L33-41, L76-78 say the same (`docs/decisions/0029-fog-of-war.md`).

Per kind: terrain type/heights (vertex memory, S9), houses (`seenHouses` ghosts, own houses always live), fields and roads/overlays and locks (`seenTiles`), map objects including trees (`seenTiles`, anchor rule): all specified. Stones being mined: stone stages are map objects and the deposit byte is in `SeenTile` (`fog.hpp:76-90`), so covered by the same memory. Corn and wine are map objects (field stage object), plus the field stage in the entry: covered. House construction progress and destruction: covered by `seenHouses` (L120-124). Units: not remembered, hidden outside visible (L23-24). Never mentioned: animation of remembered objects (sway, wine/corn animation); the design only states that the fall animation is gated.

## 2. Our code

Memory (sim side, correct): `Terrain::setTileObject` journals every change (`terrain.cpp:65-71`); `growTrees` writes through `setTreeObject` -> `setTileObject` (`tree_growth.cpp:151-173`); `World::rememberChangedTiles` (`world_fields.cpp:172-224`, called `world.cpp:1044`) feeds `FogState::rememberTiles` (`fog.cpp:724-773`), which adds an entry for an explored, non-visible tile and keeps the last-seen object while the anchor vertex is unlit (`settleSeenTiles`, `fog.cpp:426-452`). Saved and hashed per hand (`fog.cpp:837`). Scenarios exist (`fog_dynamic_object_anchor.json`, `fog_dynamic_seen_tile.json`). So the sim does remember the tree stage.

Render (game side): `SeenTerrainView` (`seen_view.cpp:57-204`) patches the live planes with the entries; it feeds the terrain renderer (`game_session.cpp:122`, `:214`), ground decals (`:223`, `:228`) and the minimap (`match_screen.cpp:749`). But map objects are not drawn by the terrain renderer; they are sprites. `GameSession::drawWorldSprites` takes `m_world.terrainView()` (live) at `game_session.cpp:258` and passes it to `m_sprites->beginFrame(terrain, ...)` (`:274`), which runs `collectMapObjects` on `view.objects` (`world_sprite_layer.cpp:394-402`; `map_object_layer.cpp:154`). `addFallingTrees` uses the same view (`world_sprite_layer.cpp:406`). Nothing in that path reads `m_seenView`.

Cause (inference from code, not run): the tree sprites are collected from the live object plane instead of the hand's seen view, so a tree that grows in grey fog is drawn at its live stage even though the memory holds the old one. The terrain, decals and minimap do use the seen view; the object sprite layer was missed.

Leaking kinds (all through the same live `terrainView()` in the sprite path):
- every map object kind: growing trees (the reported case), felled trees/stumps (a "felled forest stays standing" is broken too), planted saplings, corn/wine field objects, stone/ore objects, any other object appearing or vanishing in grey;
- the height lift of those sprites (`spriteLiftAt`, `map_object_layer.cpp:92`) reads live heights, so objects on a mined-away or flattened grey tile sit at the live height while the ground shows the remembered one;
- object animation phase is tick-based and runs on grey (not specified by the design either way).
Not leaking (verified in code): terrain, heights, roads/overlays, locks, field ground, deposits (via seen view); enemy houses (`seenHouses`, `unit_sprites.cpp:545-561`, `viewVisible` `:111-128`); enemy units (`visibleTiles` filter); falling-tree animation (gated by `isVertexLit`, `game_session.cpp:111`). Not checked: `game_input.cpp:1027/1069` and `unit_sprites.cpp:499` take live `terrainView()` for picking and unit/house placement; likely harmless but a grey house ghost over a remembered height was not examined.

## 3. Fix proposal

Where the memory lives: nothing new. It already lives in sim per hand, saved, hashed, and a hand reads only its own entries, so other hands' views cannot affect the sim. A render-side cache would duplicate it and break save/load; do not add one.

Update rule: already implemented (entry dropped when the anchor vertex turns lit; `SeenTerrainView::update`/`syncRect` apply it). The change is only to draw from it:
- `game_session.cpp:258`: build the sprite frame view from `m_seenView.view(m_world)` instead of `m_world.terrainView()` (the filter, `visibleTiles`, picking etc. stay as they are; `unit_sprites` houses keep their own live/ghost rule). `updateSeenView` already runs before drawing (`:152`) and `syncRect` keeps on-screen tiles current, which is why object stage changes in visible tiles still show.
- Check that `view()` costs nothing (it returns spans over the stored planes, `seen_view.cpp:193-204`; no copy) and that the heights in the seen view are what the sprite lift should read.
Size: about 3-5 production lines in `game` only; no sim, no save version change, no new module dependency.

Tests: sim behaviour is already scenario-covered; add one scenario case only if none shows a tree growing while grey (existing `fog_dynamic_object_anchor.json` tests felling via `treesMax`; I found no growth case, not exhaustively checked): a sapling in grey, advance past `kTreeGrowthPeriod` (200 ticks), `expect seen` the old stage, then unit sees it and the new stage. Render selection itself is not scenario-expressible; per CLAUDE.md "no pixel tests before the owner accepts", so at most a small `tests/game/seen_view_test.cpp` case that `view().objects` holds the remembered object (the file currently tests only `changedSeenTiles`). Save/load of `seenTiles` is already in the save format; a save/load/hash scenario for a grey tree would be the critical test if absent.

## Open questions (owner)
1. Should remembered objects keep animating on grey (waving corn/wine, tree sway), or freeze at one frame? Design is silent. Recommendation: freeze to the tick of last sight is costly; simplest is to keep the object's animation running (stage frozen, animation live), and decide after seeing it.
2. Confirm the "felled forest stays standing" behaviour is wanted for trees felled by the player's own woodcutters out of sight (L28 says yes, as in the design); the fix will make that visible, which may look odd next to the live stump count in the stats.
3. Mixed case: a visible tile whose anchor vertex is not lit keeps the remembered object (`fog.cpp:426-452`); after the fix that tile shows an old tree at the screen edge next to live ones. This is the specified rule; no action unless the owner dislikes it.
