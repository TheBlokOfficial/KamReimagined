# 2026-11-11: session 84, G3 implementation 2 (slices #3b and #4)

## Scope

- In scope: G3 slice #3b (the Cost block) and slice #4 (the deposit byte), the latter split into 4a to 4d.
- Out of scope: #5 onward. The session stopped at the main-context notice point.

## Done

- **#3b** (`d76356c`, merged `2085b9f`): the "Cost:" block under the order rows of the four order houses of the
  local hand. The caption is text 154, "Cost:" (there is no "Costs" text). One row per output, with the ware name and
  up to two ingredient icons, 20×21 at width−40 and width−20. A recipe count of 2 shows the ware twice, which is how
  Remake's pair of cost slots encodes it. Rows are packed `2*I + 6` px above their line slot, as Remake does. Costs live
  in their own model array (`HousePanelModel::costs`), so `kHouseLineSlots` stays 10.
- **Design amendment** (`1c587e5`): in Remake r16397 mine placement never reads ore. A mine stands on a
  mountain-edge tile with no ore (`TileGoodForIronMine`, `KM_Terrain.pas:1226-1242`: the tile flag at rotation 0, or
  two ore or mount corners plus two roadable ones). So the import's mine-site bits stay a separate array, and only the
  miner reads the deposit. ADR-0019 point 8 and note D1 are amended, together with the D1 import test sentence in §11.
- **4a** (`2a901f9`): `assets_src/terrain/deposits.json` and the `data::DepositTable` loader (`fromTile`, `tiles` per
  ground, `flags`). Its 26 entries come from research TR Q1. A real-data test checks that every listed tile's flags
  and amount match tiles.json. There are no disagreements: stone, iron and gold tiles are unwalkable, and coal is
  walkable and roadable but not soil.
- **4b** (`cb728f8`): `Terrain::m_deposits`, laid out as bits 0-2 stage, 3-4 resource and 5 exhausted (exhausted is
  allowed for iron and gold only). It is saved and hashed, and the save version is now 45. A corner-kind change keeps
  the deposit. `PassabilityRules` takes the table as a defaulted third argument, and a deposit the rules know replaces
  the tile base through `effectiveBase`. The golden terrain hash in `terrain_generator_test.cpp:177` was re-pinned.
- **4c** (`255a7cc`): the import sets deposits from the base tile id of tiles without layers, through a lookup built
  once. `m_ores` became `m_mineSites` (`kMineSite*`, `mineSiteAt`, `setMineSite`). The campaign test (`[slow]`) checks
  both directions over 148 missions and finds 363,707 deposit tiles.
- **4d** (`50d0334`): `TerrainView::deposits`, `TerrainStyle` with the table, and `TerrainDirtyMask::Deposit`, which
  triggers a full appearance refresh. A deposit tile keeps the map's saved look while that look shows the same deposit
  state. Otherwise it draws a variant and rotation picked by `tileVariantHash(x, y, mapSeed ^ salt(resource, stage))`.
  The stage-1 stone ground comes from tile (x, y+1) when its four corners are one kind.
- Quick suite: 989/989 on the last slice.

## Next sessions

1. **#5**: general target kinds, the path-based search area, the stonemason and the stone dig with flatten (note §4,
   D3). The dig lowers the deposit through `encodeDeposit`, clears it at exhaustion and sets the corners to the ground
   below, and reports `TerrainDirtyMask::Deposit`. A fresh mapping slice comes first.
2. Optional cleanup, left over from 4c: the local variables still named `ore` in `build_query.cpp:146` and in the
   `state_archive_test` helper. A test of the stage-1 stone ground pick in render is also missing.

## Ground under stone (owner direction, end of session)

**The direction.** New maps (our own format, editor and generator) keep the height and terrain kind of the ground
under a stone deposit. The stone mountain overrides those heights rather than adding to them, so a fully dug mountain
reveals the designed plain. Old maps have no such layer and keep the Remake mechanic: each dig flattens the tile with
the elevation rule ignored, and at exhaustion the corners take the ground kind of the tile below (note D3). This is
recorded in `docs/design/product-directions.md`.

**Model sketch, for the future ADR.** Each vertex of a map that has the layer carries a ground height and a ground
kind. These form a sparse or optional array in `sim::Terrain`, because heights and kinds drive passability and
building placement, so the layer is sim state and is saved when present. The mountain's surface heights stay the
existing height array, as absolute values. A dig moves a vertex height from the mountain toward the ground height by
the stage in integer steps. Linear interpolation over the 5 stages is the natural choice; the owner decides it with
the format. At exhaustion the ground heights and kinds are restored exactly, so the look re-blends from the corners and
needs no transition table. A heuristic ground layer for old maps, estimated from the surrounding terrain, would be
possible later but is not planned.

**Effect on the G3 queue.** Nothing can supply the layer until our own map format exists (phase 5 or the editor). So
#5 and #6 implement the legacy mechanic, which every current map needs. They do it with one constraint: the dig's
effect on terrain (lowering the deposit, changing heights, the corners at exhaustion) sits in one function behind one
seam, so the ground-layer path can later be added as a second strategy without touching the stonemason's cycle or the
search. #6's transition work then applies only to legacy maps, because a map with the layer re-blends from the
restored corners. Ore deposits (#7) change no heights and are not affected. The save gains the layer only with the
format, with a version bump then. When the map format is designed, the ADR has to settle: the deviation entry in
`deviations.md`, the stage → height rule, and editor and generator support. The layer covers stone only (owner):
coal does not change passability and simply fades, and gold and iron sit in mountains with static height.

## State

- Branch `main` pushed; the session branches are merged and pushed.
- Not reviewed: `c45fb84..main`, 17,662 added lines in `src`.
- Owner checks in game: the Cost block, and that stone and ore look unchanged on a loaded map.
