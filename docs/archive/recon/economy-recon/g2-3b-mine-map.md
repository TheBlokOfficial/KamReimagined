<!-- Code map pinned to main 8c5ca5d (2026-11-05). Not updated. Shared placement parts: g2-3-placement-map.md. -->
# G2-3b mine placement: rule and code places

Remake refs: `T` = `D:\Projekty\kam_remake_ref\src\terrain\KM_Terrain.pas`, `H` = `src\hands\KM_Hand.pas`. No changelog entry after r16397 touches mines or ore (grep of `Changelog.txt` for mine/ore/corner: only market ratios, a TSK04 gold mine count, the old tiles.json refactor at line 741, none about this rule). Treat as r16397 behaviour.

## 1. The rule (Observable unless marked)

Only `htIronMine` and `htGoldMine` are special (`T:4775-4778`, `T:3080-3084`); coal mine and every other house use the normal `tpBuild` rule (our `type.mine == MineKind::None`). Rule applies to **every footprint tile** (`HA<>0`, entrance tile included, `T:4768`).

| # | Per footprint tile, all must hold | Source |
|---|---|---|
| 1 | inset 1: `TileInMapCoords(X,Y,1)` (ours: 1..W-2, 1..H-2) | `T:4773`; gold has no inset in `CanPlaceGoldMine`, the caller adds it |
| 2 | ore (below) | `T:1226-1272` |
| 3 | `Obj = none` or `gMapElements[Obj].CanBeRemoved` | `T:1248`, `T:4749` |
| 4 | no `TileLock` Fenced/Digged/House on the tile or its 8 neighbours (`HousesNearTile`) | `T:4734-4743` |
| 5 | `TileLock = None` on the tile itself | `T:1251` |
| 6 | slope `hpBuildingMines`: `TestHeight(25)` (houses 18), same 25 as walking | `T:4917`; sides/diagonals `<25`, right side and anti-diagonal `<50` (PL §1, `T:4866-4919`) |

Not tested: `tpBuild` / Roadable of the tile itself, fields, fog is a hand rule (rows 3-5 of PL §1 still apply: revealed, no allied field/road plan on the tile, no allied house plan in 3x3).

**Ore, per mine type** (Internal wording, Observable result). A tile is good when A or B:
- A: `tileset[BaseLayer.Terrain].IronMinable` (gold: `GoldMinable`) **and** `BaseLayer.Rotation mod 4 = 0` (horizontal mountain edge only).
- B: corner kinds c0,c1 in `{tkIron, tkIronMount}` (gold: `{tkGold, tkGoldMount}`) **and** `tileset[BASE_TERRAIN[c2]].Roadable` **and** the same for c3. Corner kind `TileCornerTerKind` (`T:1824-1844`): the base tile's `TerKinds[(corner+4-Rotation) mod 4]` if the base layer owns the corner, else the first transition layer owning it, else tkCustom. Roadable here is the tile flag of the kind's base tile, not the strict terrain Roadable of P6.

**Marker** (Observable): a failing non-entrance footprint tile gets `TC_BLOCK_MINE` (480), the entrance tile `TC_BLOCK_ENTRANCE`, both in the terrain pass (`T:3105-3114`) and for hand-level plan overlap (`H:1940-1947`); `MarkPoint` keeps the first non-outline mark per tile. Neighbour marks (Fenced/Digged/House in 3x3 get `TC_BLOCK`, `T:3086-3095`) are the same as for houses. Failing tiles outside inset 1 get `TC_BLOCK` only if inside the map (`T:3116-3118`).

## 2. Our import and what sim has

| Fact | Place |
|---|---|
| Mission import already implements the whole ore rule: `isGoodForMine(t, MineKind)`, private to `MissionTerrain`, using `cornerKind` (same TileCornerTerKind), `m_baseCorners`, `tileDefinition().ironMinable/goldMinable/roadable`, `tileLook.rotation % 4`; used only by `placeProblem` (script SET_HOUSE) | `src/game/src/mission_terrain.cpp:597-613`, `:660-682`, `:358` |
| `TileDefinition` has `ironMinable`, `goldMinable`, `roadable`, `cornerKinds` (tiles.json `IronMinable`, `GoldMinable`; 96 `true` entries in the r16397 `data/defines/tiles.json`) | `src/data/include/kr/data/kam_tiles.hpp:28-47`, `src/data/src/kam_tiles.cpp:111-112` |
| Per-tile look (`TileLook`: baseTile, rotation, layers) is import-only; sim `Terrain` keeps per-vertex kind, per-tile object/overlay/lock/`tileBase` (kinds flags + Layered), no rotation, no ore | `terrain.hpp:46-53`, `:194-199` |
| `tileBase` byte has no free bit pair: 0x1F flags, 0x20 forbidden by `isValidTileBase`, 0x40 layered, 0x80 set | `terrain.hpp:50-57` |
| Order in `loadMissionMap`: `applyMissionTerrain` (fields replace base tiles) then `setTileBases(terrain, looks, tiles)` then heights | `src/game/src/original_map.cpp:153-169`, `setTileBases` `:102-112` |
| `tileBaseOf` (mission_units.cpp:59) is the scratch/passability path (`copyToScratch` `:121`), not needed for ore | |
| `SetVertexKind` command (World::apply `world.cpp:1098-1108`) changes corner kinds in game; `Terrain::setVertexKind` clears `tileBase` of the 4 tiles (`terrain.cpp:33-47`) because the original tile no longer matches | |
| Terrain save/hash: `visitFields` writes each array with `ar.bytes`, validates on load; `kWorldSaveVersion = 33` | `terrain.cpp:73-103`, `world_save.hpp:20` |

## 3. Proposed representation (smallest)

A per-tile byte `m_mineOre` in `Terrain` (bit0 iron-good, bit1 gold-good = result of A or B for that mine type), beside `m_tileBases`.
- `Terrain`: `kOreIron = 1`, `kOreGold = 2`; `std::uint8_t oreAt(x,y)`, `void setTileOre(x,y,bits)` (bits <= 3), `std::span<const std::uint8_t> ore()`; init 0 in ctor (`terrain.cpp:18-26`); cleared on the 4 tiles in `setVertexKind` next to the `m_tileBases` clear (same reason: ADR-0004 point 8); `visitFields`: `ar.bytes(self.m_mineOre, tileCount)`, size check, load check `v <= 3` (`terrain.cpp:86-101`).
- **Saved and hashed: yes.** The sim never writes it, but `SetVertexKind` can clear it and a save loads without the mission import, so the load cannot rebuild it; being in `visitFields` also puts it in the state hash. Bump `kWorldSaveVersion` to 34 (`world_save.hpp:20`) and fix the save tests that pin the version. Cost: 1 byte per tile.
- Not in `TerrainView` (render does not need it).
- Import: expose a free function (or `MissionTerrain::mineOre(t)` returning the 2 bits via `isGoodForMine` for both kinds) and fill in `applyMissionTerrain` at its end, or in `original_map.cpp` after `setTileBases` (`:164`), so fields that replaced base tiles are seen, as `setTileBases` is. `isGoodForMine` reads `m_looks` and `m_baseCorners`, so the compute belongs in `mission_terrain.cpp` (add an output `std::vector<std::uint8_t> mineOre` to `MissionTerrainResult`, `mission_terrain.hpp:36`; copy via `setTileOre`). Plain `loadOriginalMap` without a mission has no `applyMissionTerrain`; either fill there too (needs the same helper over `look.looks` without `m_baseCorners`: base-corner mask is derivable from layers) or accept ore = 0 for non-mission maps (flag to the orchestrator). Generated maps (`terrain_generator.cpp`) get 0 = no mines.
- Sim use (in the `build_query` mine seam from `g2-3-placement-map.md`, rows 22/46/76): `type.mine != None` -> per footprint tile require `(oreAt & (Iron ? 1 : 2))`, plus rows 1, 3-6 above; failing non-entrance tile -> marker BlockMine, entrance -> BlockEntrance. Rows 4-5 (`lockAt` Fenced/Digged/House in 3x3, lock None) and the `canBeRemoved` object check are the same helpers the house rule needs, only the ore test replaces `tpBuild` and the slope limit becomes 25/50.

Touch list: `terrain.hpp`, `terrain.cpp`, `world_save.hpp` (+ save-version tests), `mission_terrain.cpp/.hpp`, `original_map.cpp`, `build_query.cpp` (mine branch). About 100 lines as the roadmap says.

## 4. Critical test

- Terrain save/load/hash round trip with a non-zero ore byte, plus `setVertexKind` clears the 4 tiles' bits (no real data needed, `tests/sim/` terrain/save test).
- Import: hand-built `MapFile` as `tests/game/mission_houses_test.cpp:41`, `:107`, `:210-219` (`flatMap()`, tile 101 forced `ironMinable`, `rotation = 1` fails): assert `terrain.oreAt` bit0 for tile 101 at rotation 0 and 0 at rotation 1; one case for rule B (c0,c1 Iron kinds, c2,c3 roadable) and the gold bit independence. Hand-built is enough for the rule.
- Real data (`KR_KAM_REMAKE_DIR`, pattern of `tests/game/original_map_test.cpp`): load a mission that has `SET_HOUSE` iron/gold mines and check every plan tile of each placed mine has the matching ore bit (invariant: the script check passed on the same rule). I did not pick a mission with mines; the implementer finds one by grepping the missions for the house ids of iron/gold mines.
