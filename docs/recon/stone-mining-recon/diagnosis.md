# Stone mining: snow tiles and sharp edges (diagnosis)

Owner bug: on Remake-made maps a stonemason mining a stone hill on a grass clearing leaves some tiles as snow instead of
grass, and sometimes a hard grass/stone edge with no transition.

Reference: KaM Remake r16397, checkout `c24539f` at `D:\Projekty\kam_remake_ref` (read only). No changelog entry after
r16397 touching `DecStoneDeposit` was looked for in detail; nothing below depends on one.

## 1. Remake: how a stone tile is decremented and replaced

### 1.1 Stage sequence and the ground of the last piece (Observable)

`D:\Projekty\kam_remake_ref\src\terrain\KM_Terrain.pas:3680-3716` (the body of `TKMTerrain.DecStoneDeposit`):

```pascal
3683  transition := GetStoneTransitionType(aLoc.X,aLoc.Y + 1); //Check transition type by lower point (Y + 1)
...
3687  case Land^[aLoc.Y,aLoc.X].BaseLayer.Terrain of
3688    132, 137: ... := 131 + KaMRandom(2 ...)*5;
3689    131, 136: ... := 130 + KaMRandom(2 ...)*5;
3690    130, 135: ... := 129 + KaMRandom(2 ...)*5;
3691    129, 134: case transition of
3692                sttNone,
3693                sttGrass:       ... := 128 + KaMRandom(2 ...)*5;
3694                sttCoastSand:   ... := 266 + KaMRandom(2 ...);
3695                sttDirt:        ... := 275 + KaMRandom(2 ...);
3696                sttSnow:        ... := 283 + KaMRandom(2 ...);
3697                sttSnowOnDirt:  ... := 291 + KaMRandom(2 ...);
3698              end;
3699    128, 133, 266, 267, 275, 276, 283, 284, 291, 292: begin
3704                Land^[aLoc.Y,aLoc.X].BaseLayer.Terrain  := TRAN_TILES[transition, 0]; //Remove stone tile
3705                Land^[aLoc.Y,aLoc.X].BaseLayer.Rotation := KaMRandom(4 ...);
3707                InitVisited;
3709                UpdateTransition(aLoc.X,  aLoc.Y, 0);
3710              end;
3711  else
3712    Exit(False);
3715  FlattenTerrain(aLoc, True, True);
```

The mined tile is `WorkPlan.Loc.Y-1`, i.e. the tile above the stand tile
(`D:\Projekty\kam_remake_ref\src\units\tasks\KM_UnitTaskMining.pas:308`).

### 1.2 Base-kind decision: grass vs snow vs dirt (Observable)

The ground is decided **only from the tile id of the tile directly below** (the stand tile), at the 2 -> 1 dig (stage-1
look) and again at the 1 -> 0 dig (exposed ground). `KM_Terrain.pas:3541-3551`:

```pascal
3541  function GetStoneTransitionType(X, Y: Word): TKMStoneTransitionType;
3543    Result := sttNone;
3544    case Land^[Y,X].BaseLayer.Terrain of
3545      0, 138,139,140,141,142,274,301:  Result := sttGrass;
3546      32,268,269,270,271,272,273,302:  Result := sttCoastSand;
3547      35,277,278,279,280,281,282,303:  Result := sttDirt;
3548      46,285,286,287,288,289,290,304:  Result := sttSnow;
3549      47,293,294,295,296,297,298,305:  Result := sttSnowOnDirt;
```

So the kind is non-grass only when the stand tile is the plain base tile of that kind (32/35/46/47) or one of its
stone transitions. Everything else (a stone deposit tile, a grass/snow transition, any random variant, mountain, a
custom tile) is `sttNone`, which uses the grass row (`TRAN_TILES[sttNone] = TRAN_TILES[sttGrass]`, `:3492-3493`).
Grass is the default. Remake gameplay never reads the map editor's per-vertex kinds (`ADDN` chunk) here.

### 1.3 Transition tables (Observable values, Internal encoding)

`KM_Terrain.pas:3486-3502`:

```pascal
3486  TKMStoneTransitionType = (sttNone, sttGrass, sttCoastSand, sttDirt, sttSnow, sttSnowOnDirt);
3488  TRANSITIONS_TER_KINDS: array[TKMStoneTransitionType] of TKMTerrainKind =
3489    (tkGrass, tkGrass, tkCoastSand, tkDirt, tkSnow, tkSnowOnDirt);
3491  TRAN_TILES: array[TKMStoneTransitionType] of array[0..6] of Word =
3492              ((  0, 139, 138, 140, 141, 274, 301),
3493               (  0, 139, 138, 140, 141, 274, 301),
3494               ( 32, 269, 268, 270, 271, 273, 302),
3495               ( 35, 278, 277, 279, 280, 282, 303),
3496               ( 46, 286, 285, 287, 288, 290, 304),
3497               ( 47, 294, 293, 295, 296, 298, 305));
3499  TILE_ID_INDEX:      array[1..14] of Word = (1,1,2,1,3,2,4,1,2,3,4,2,4,4);
3500  ROT_ID:             array[1..14] of Byte = (0,1,0,2,0,1,3,3,3,1,2,2,1,0);
3501  TILE_ID_DIAG_INDEX: array[1..15] of Word = (5,5,6,5,5,6,5,5,6,5,5,6,5,5,5);
3502  ROT_ID_DIAG:        array[1..15] of Byte = (3,0,0,1,3,1,3,2,3,0,0,2,0,0,0);
```

Column meaning, from which `bits` values select it (`:3594-3597`, N=1, E=2, S=4, W=8):

| Column | Selected by | Look |
|---|---|---|
| 0 | no stone around | plain ground (random tile + random rotation when it is the re-tiled tile, `:3638-3641`) |
| 1 (139 for grass) | one side: bits 1, 2, 4, 8 | stone strip on one edge (2 stone corners) |
| 2 (138) | two adjacent sides: 3, 6, 9, 12 | 3 stone corners |
| 3 (140) | two opposite sides: 5, 10 | stone on two opposite edges |
| 4 (141) | three sides: 7, 11, 13, 14 | stone on three edges |
| 5 (274) | diagonal only (bitsDiag, most patterns) | 1 stone corner |
| 6 (301) | two opposite diagonals: bitsDiag 3, 6, 9, 12 | per `TILE_ID_DIAG_INDEX` |

bits = 15 (stone on all four sides) leaves the tile unchanged (`:3659`).

### 1.4 Neighbour rewrite (Observable)

`UpdateTransition` (`KM_Terrain.pas:3553-3678`) runs first on the mined tile (step 0) and flood-fills to all 8
neighbours up to `MAX_STEPS = 5` (`:3511`, `:3670-3677`). A tile is skipped (`:3577-3583`) when it still holds stone
(`TileHasStone`, i.e. it is itself a deposit), was already visited, has no stone corner (except at step 0), or has any
corner kind outside `[tkStone, tkGrass, tkCoastSand, tkDirt, tkSnow, tkSnowOnDirt]` (mountains, water stay as they are).

For each rewritten tile the ground kind comes from **the tile itself** (`:3586`), and the stone side pattern from its
neighbours (`:3555-3569`): a neighbour counts as stone when it is a stone deposit (`dirNA` case, used when the neighbour
has only stone and this ground kind), otherwise when its corners facing this tile are `tkStone`
(`TileHasTerrainKindPart(.., dir)`, `KM_Terrain.pas:1446-1464`).

```pascal
3594    bits := GetBits(X  , Y-1, transition, dirS)*1 +
3595            GetBits(X+1, Y  , transition, dirW)*2 +
3596            GetBits(X  , Y+1, transition, dirN)*4 +
3597            GetBits(X-1, Y  , transition, dirE)*8;
...
3659      if bits <> 15 then
3661        Land^[Y,X].BaseLayer.Terrain  := TRAN_TILES[transition, TILE_ID_INDEX[bits]];
3662        Land^[Y,X].BaseLayer.Rotation := ROT_ID[bits];
```

Key consequence: **the mined tile itself keeps stone edges towards neighbours that still hold stone** (step 0 has
bits <> 0 whenever a 4-neighbour is still a deposit), so a hill mined piece by piece always shows a transition between
the exposed ground and the remaining stone. Water-diagonal tiles 142/143 are special-cased (`:3609-3635`, `:3644`,
`:3655`); not relevant here.

Random draws (`KaMRandom`) choose A/B stage variants, the rotation of plain tiles and the random ground tile: look only
(our D4/D5 already map these to a render hash).

## 2. Ours: where mining reduces the tile, and the causes

### 2.1 Where

- `D:\Projekty\KamReimagined\src\sim\src\stone_dig.cpp:42-67` `digStone`: stage > 1 lowers the deposit byte; stage 1
  clears it and sets **all four corner vertices** of the mined tile to `stoneGroundKind`:

```cpp
52            const TerrainKind ground = stoneGroundKind(terrain, stone);
53            terrain.setDeposit(stone.x, stone.y, kDepositNone);
54            for (const TilePos corner : kCorners) {
...
57                if (terrain.kindAt(x, y) != ground) {
58                    terrain.setVertexKind(x, y, ground);
```

- `stone_dig.cpp:22-40` the ground rule: first of the stand tile's BL, BR, TL, TR vertex kinds that is one of the five
  ground kinds, else Grass:

```cpp
24        for (const TerrainKind kind : {bottomLeft, bottomRight, topLeft, topRight}) {
25            if (isStoneGround(kind)) {
26                return kind;
```

- The same rule picks the stage-1 look in render:
  `D:\Projekty\KamReimagined\src\render\src\terrain_appearance.cpp:479-488` (`stoneGroundOfCorners` over the corners of
  tile `y + 1`).
- Vertex kinds come from the map's `ADDN/TILE` chunk, not from tile ids:
  `D:\Projekty\KamReimagined\src\content\src\original_map.cpp:192-207` (`buildTerrain` copies `map.vertexKinds`), read
  by `D:\Projekty\KamReimagined\src\data\src\map_file.cpp:296-319`. A map without `ADDN` is refused (`original_map.cpp:161-163`).
- Drawing a non-deposit tile: saved original look while its corners equal the load-time snapshot, else blended from
  vertex kinds (`terrain_appearance.cpp:498-524`; Custom corner keeps the saved look, `:506-509`). Deposit tiles always
  draw from the deposit table, never from corners (`:459-494`, `assets_src/terrain/deposits.json:2-10`).
- Design that chose this: `docs/design/economy-g3-production.md:119` (D3: "all four corners take that ground kind, and
  neighbours ... re-blend by our vertex-kind blending, not Remake's transition tiles") and `:204` (Open 2, owner to
  compare). Tables themselves are fine: stone/ground combos `assets_src/terrain/terrain_transitions.json:30-35`
  (274/139/138 for grass etc.), stage-1 ground looks `deposits.json:6-10`, kind numbering matches Remake
  (`src/sim/include/kr/sim/terrain_kind.hpp:10-41` vs `KM_ResTilesetTypes.pas:54-`).

### 2.2 Cause of the sharp edges (verified in code)

**C1. The exhausted tile loses its stone corners even where a neighbour still holds stone.** `digStone` writes the
ground kind to all four vertices unconditionally (`stone_dig.cpp:54-61`). A vertex shared with a neighbour that is still
a stone deposit becomes Grass, but that neighbour is drawn from its deposit as a full stone tile
(`terrain_appearance.cpp:502-504`) and ignores its corners. The mined tile now has four Grass corners, so it is drawn as
plain grass (`lookFromCorners` -> `solidLook`, `:293-296`) right against a full stone tile: a hard edge. Remake instead
gives the mined tile a 139/138/140/141/274 transition towards every neighbour still holding stone (section 1.4).
On a hill mined from the bottom up, nearly every exhausted tile has a stone neighbour, so this shows on most digs.

**C2 (conditional). A neighbour with a Custom corner keeps its stale original look.** `terrain_appearance.cpp:506-509`
returns the saved look when any corner is Custom (a vertex `ADDN` stores as negative or unknown,
`map_file.cpp:63-72`). Such a neighbour that was a stone/grass transition keeps drawing its stone edge against a tile
that is now grass. Only on maps with Custom vertices next to the hill; not verified on the owner's map.

### 2.3 Cause of the snow tiles

**S1 (verified in code). The ground rule differs from Remake's.** Remake falls back to grass unless the stand tile is
purely one ground kind (or its stone transition) (section 1.2). Ours takes the first ground kind among BL, BR, TL, TR,
so a stand tile with mixed ground corners (for example grass top, snow bottom: the edge of a grass clearing in a snowy
map) returns Snow (`stone_dig.cpp:24-28`, BL is tested first), where Remake returns grass (such a tile id is in none of
the lists at `KM_Terrain.pas:3545-3549`). Then it **propagates upward**: the exhausted tile now has four Snow corners,
and it is the stand tile of the next tile up, so every later tile in that column also turns Snow. The stage-1 look uses
the same rule (`terrain_appearance.cpp:485`), so the last stone piece already shows on a snow base (tiles 283/284).

**S2 (inference, not verified on the owner's map). Vertex kinds from `ADDN` can disagree with the drawn tiles.** The
`ADDN` chunk is the map editor's brush data. Remake's manual tile placement `TKMTerrainPainter.EditTile`
(`KM_TerrainPainter.pas:1707-1719`) changes the tile but not `LandTerKind`, and the editor has an explicit repair
command for drift (`FixTerrainKindInfo`, `KM_TerrainPainter.pas:636-653`, rebuilding kinds from tiles). Remake gameplay
does not read these kinds for stone (section 1.2), so a map can play correctly in Remake while its `ADDN` says Snow under
grass tiles. In ours such a vertex (a) wins the ground rule, and (b) shows up as soon as a neighbour re-blends, because
any corner change makes the tile leave its saved look (`terrain_appearance.cpp:512-523`). To confirm: compare, on the
owner's map, the `ADDN` kinds around the hill with the corner kinds the import already derives from tile ids
(`src/content/src/mission_terrain.cpp:757-776`, `cornerKind`).

## 3. Minimal Remake-faithful fix

### 3.1 Change (sim, one file plus its header comment; render follows automatically)

`D:\Projekty\KamReimagined\src\sim\src\stone_dig.cpp` and `src/sim/include/kr/sim/stone_dig.hpp`:

1. **Ground rule (fixes S1).** `stoneGroundOfCorners`: return G only when every corner of the stand tile is Stone or G,
   with G one of the five ground kinds and at least one corner G; otherwise Grass. This is the vertex form of
   `GetStoneTransitionType` (plain ground tile or its stone transition -> that kind; anything mixed, mountain, custom or
   stone-only -> grass). Render's stage-1 look uses the same function, so it changes with it. Known residual difference:
   Remake also falls back to grass for random variants of sand/dirt/snow (only base ids 32/35/46/47 are listed), which
   the vertex model cannot tell apart; recommend not reproducing that quirk (it is a deviation only if the owner wants
   it; list it in deviations.md if kept).
2. **Keep stone corners towards remaining stone (fixes C1).** On exhaustion, for each of the 4 corners, leave the
   vertex as it is when any other tile sharing it (up to 3: the 4 tiles around the vertex minus the mined one) still
   holds a stone deposit; set it to the ground kind otherwise. In vertex terms this reproduces Remake's step-0 tile
   choice: one stone side -> 2 Stone corners (139), two adjacent sides -> 3 (138), diagonal only -> 1 (274); the blend
   picks exactly those tiles from `terrain_transitions.json:30-35`. Neighbouring transition tiles re-blend from the
   changed vertices, which is the vertex form of the 5-step flood fill.
   Optional refinement for Remake parity at the hill rim: also leave a vertex alone when a tile sharing it has a corner
   kind outside Stone and the five grounds (Remake does not rewrite those, `KM_Terrain.pas:3582`).
   Inherent vertex-model limit: Remake's 140 (stone on two opposite sides) and 141 (three sides) have all 4 corners
   Stone in the vertex model, so such a tile blends as plain Stone (it looks like stone but holds no deposit). It turns
   into ground as soon as one of those neighbours is exhausted. A render-side rule could draw 140/141 there later; list
   as a deviation candidate, not part of the minimal fix.
3. Update the D3 row in `docs/design/economy-g3-production.md:119` and Open 2 (`:204`), and the line in
   `docs/architecture/economy/production/deposits.md:14-15` (a doc change, `doc-writer` or the implementer).

S2 and C2 (stale or Custom `ADDN` kinds) are an import question, not part of this fix: see Questions in the return.
Options: correct `ADDN` vertices that contradict the tile-derived corner kinds at import (ADR-0004 point 11 takes `ADDN`
as is today, so it needs an ADR decision), or ignore `ADDN` and always derive kinds from tiles.

### 3.2 State, save, hash

Vertex kinds and deposits are saved and hashed sim state (`src/sim/src/terrain.cpp:132`, `:138`, checked `:145`, `:152`).
The fix changes only which values are written; no field, layout or enum changes. **No save format bump.** Replays or
saves taken mid-mining will diverge from the old build only in values (determinism holds: the rule reads only sim state,
no RNG).

### 3.3 Tests (ADR-0017, scenario first)

Template: `tests/data/scenarios/quarry_dig_last.json` (one stage-1 stone tile at (9,4), mason at (9,12), quarry at
(9,10); cleared by tick 245). Scenario terrain gives vertex (x, y) the kind of the tile whose top-left corner it is
(`tests/data/scenarios/README.md:165-167`); expectation `kind` reads the tile's top-left vertex (`README.md:385`), so
`tile [x,y] kind` checks vertex (x, y).

1. `quarry_dig_stone_edge.json` (C1): legend `S` = tile 128 (stage 1), `T` = tile 132 (stage 5); row 4
   `.........ST.........`. After the dig of (9,4): `tile [9,4] deposit none kind tkGrass` (vertex (9,4) touches no
   remaining stone) and `tile [10,4] kind tkStone` (vertex (10,4) is shared with the stage-5 tile). Today's code sets
   (10,4) to tkGrass: the scenario fails before the fix.
2. `quarry_dig_mixed_stand.json` (S1): rows 4-6 `.........S..........` / `....................` /
   `.........W..........` with `W` = tile 46 (`tkSnow`, raw ids work without the palette, `README.md:181`). The stand
   tile (9,5) then has corners TL (9,5) Grass, TR (10,5) Grass, BL (9,6) Snow, BR (10,6) Grass. Expect
   `tile [9,4] deposit none kind tkGrass` after the dig; today BL is tested first and gives tkSnow, so it fails before
   the fix. Keep the mason's path off the snow tile or check it is walkable (snow is).

Missing vocabulary: none for these two. Nice to have: a legend field to set a vertex kind independently of the tile
(to reproduce stale `ADDN`, S2) only if the import question is decided towards keeping `ADDN`.

Unit test `tests/sim/stone_dig_test.cpp:73-93`: its stand tile (3,4) has corners TL Stone, TR Stone, BL Stone, BR Dirt
(`:76-81`), i.e. only Stone and Dirt, so the new rule still gives Dirt and the case passes unchanged; only its comment
(`:79`, "bottom-left is Stone, so bottom-right decides") describes the old rule and should be reworded. The 4-corner
expectations (`:86-89`) still hold because the 8x8 test terrain has no other deposit. Remove nothing.

### 3.4 Size (contract Mapping)

| Item | Lines |
|---|---|
| Read beyond this note | `stone_dig.cpp` 70, `stone_dig.hpp` 29, `stone_dig_test.cpp` ~130, `terrain_appearance.cpp:479-488`, `quarry_dig_last.json` 40, scenario README terrain + expect rows ~60, D3/deposits rows ~10: ~350 |
| Write | `stone_dig.cpp` ~35, header comments ~10, unit test ~30, 2 scenarios ~80, docs ~10: ~165 |

Size `350/165`. Fits one `opus` sim slice: ~128k fixed + ~12k lines + build/test cost within 150k. No split needed.

## 4. Direction: multi-layer terrain (phases 9/11)

The fix as shaped in 3.1 is already the two-layer model computed on the fly: the **stone layer** at a vertex is "some
tile around it holds a stone deposit", and the **base layer** is the ground kind written where the stone layer is gone.
Shape it so the later format slots in:

- Put the ground choice behind one function (`exposedGroundKind(terrain, stone)`, today the vertex form of Remake's
  tile-below rule). The existing seam comment (`stone_dig.hpp:25`, "a map format with ground under stone gets its own
  one behind this seam") already reserves this; a layered format replaces the function body with "read the stored base
  kind of these vertices".
- Put the "vertex still under stone" test in its own function (deposit adjacency). In a layered format it becomes the
  stone layer's coverage, and the drawn kind becomes base-or-stone, so `digStone` would only clear the deposit and no
  longer write vertex kinds at all.
- Do not add a stored base layer now: no new state, no format bump.
