# 2026-11-05: session 66, G2 implementation 1 (G2-1, G2-2)

## Scope

- In scope: roadmap slices G2-1 (data) and G2-2 (tile locks, site state, field registry), and the mapping and
  research for G2-3.
- Out of scope: G2-3 onwards; the session stopped at the main-context notice point.

## Done

- **G2-1** (`b9f83a2`, `08b5bbe`): `maxBuilders` and `releasedBy` in `houses.json` with parser validation (unknown
  key, self-reference, cycle, unreachable type, no start type), `UnitTypeTable::idOfKey`, and the footprint helper
  `kr/data/house_footprint.hpp` (`forEachFootprintTile`, `entranceTile`, `tileBelowEntrance`, `footprintBounds`,
  `anchorOfEntrance`). Sim `houseCells` and the other footprint duplicates are unchanged.
- **G2-2a** (`9579317`, `f167ed4`): `TileLock` Fenced, Digged, RoadWork, FieldWork (Digged blocks units like House,
  the others keep passability); `House::buildState`, `progress`, `entranceHadRoad`, saved; per-state load invariant;
  `houseAt` through Fenced, Digged and House. Save version 32.
- **G2-2b** (`3ff09e4`): field registry `{tile, FieldKind, stage}` in `World`, filled from the mission import after
  roads and houses, saved, hashed and checked on load. Save version 33.
- Quick suite 881/881 after the last merge.

## Decisions

- No tile → house index: ADR-0018 §5 keeps the linear `houseAt` scan; the roadmap row that named one was wrong.
- A Stone site may still carry Digged tiles: the tiles turn House at the first hit in Stone, not at the switch (S2,
  S15), so the invariant allows Digged or House in Stone.
- The registry stores `stage` (index in the field stage table), not `age`; corn has no object check on load. ADR-0018
  §10 updated.
- `TileSurroundings::cropField` is not fed from the registry: it would stop wolves crossing fields on real maps.
  Backlog item.
- K2 is Internal: Remake has no lock check on the command path, only the disabled button.
- P13 marker rule corrected from the Remake source (below).

## Inputs for G2-3 (researched, not yet in code)

- **Roadable.** Remake: a plain tile uses its tile id's flag; a layered tile is vetoed by any lava or abyss corner
  and, strictly, by any grassyWater, swamp, ice, water or fastWater corner, then needs ≥ 3 roadable corners (no
  2-corner allowance) (`KM_Terrain.pas:1547-1620`). Plan for G2-3a: `kKindRoadable = 0x10` in `KindFlags`,
  `kTileBaseFlagsMask = 0x1F`, `isValidTileBase` forbids only 0x20, optional `roadable` key in `terrain_kinds.json`
  (true on every walkable kind except sand and ice), the import's `tileBaseOf` (`mission_units.cpp:59-69`) sets the
  bit from `TileDefinition::roadable`, `tileHas` gets a strict veto. Not added to `lockAllowsUnits`. Save version
  bump.
- **Placement code map.** No query exists. `PassabilityRules` lacks `canBeRemoved` (only `TreeRules` has it; add it
  from the same `MapElement` span); `heightAllowsWalking` hard-codes 25/50, so a parameterised slope check serves 18
  (with 36 on the right side and anti-diagonal) and 25/50. Proposed files `kr/sim/build_query.hpp` and
  `src/build_query.cpp` (not `placement.hpp`, which is the unit spiral). Seams: a plan lookup that defaults to "no
  plans" until G2-4, a hand-lock check that defaults to "unlocked" until G2-5, `revealed()` constant true. Mission
  `placeProblem` stays separate (looser script rules).
- **Mines.** The ore rule needs tile rotation and ore flags that sim lacks: G2-3b passes static per-tile mine data from
  the import.

## Open

- `maxBuilders` original values, per-id `canBeRemoved`/`allBlocked` dump, X7, S13 as in the previous note.
- Backlog: wolves on fields; lock checks that block every lock (step-aside, tree planting, march).

## Next sessions

1. **G2 implementation**, from G2-3a: mapping is done for G2-3a and G2-3 (above), so G2-3a can start directly; G2-3
   needs only a short mapping refresh after G2-3a lands. Read: ADR-0018, the construction note §2, this note.
2. **Owner check of G1 in game** and the review session `c45fb84..main`, when the owner picks them.

## State

- Branch: `main`, pushed.
- Tests: quick suite 881/881.
- Not reviewed: `c45fb84..main`, grown by this session's ~775 added lines in 29 files.
