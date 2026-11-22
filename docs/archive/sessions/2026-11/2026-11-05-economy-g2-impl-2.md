# 2026-11-05: session 67, G2 implementation 2 (G2-3a, G2-3, G2-3b)

## Scope

- In scope: roadmap slices G2-3a (Roadable flag), G2-3 (placement query), G2-3b (mine rule), and the mapping for G2-4.
- Out of scope: G2-4 onwards; the owner ended the session for budget after the G2-4 mapping.

## Done

- **G2-3a** (`2ac3673`): `kKindRoadable` in `KindFlags`, `kTileBaseFlagsMask` 0x1F, `roadable` and `noRoadCorner` keys
  in `terrain_kinds.json` (roadable on every walkable kind except sand and ice; noRoadCorner on grassy water, swamp,
  ice, water, fast water), import sets the bit, `sim::tileRoadable` applies the strict corner rule (veto, then ≥ 3
  corners).
- **G2-3** (`fd6b52a`): `kr/sim/build_query.hpp`: `checkHousePlan` (validity plus one marker per tile, row-major,
  first mark wins, hand pass replaces), `canPlanField`, `planAt`, `houseAt`. Seams in the virtual `BuildQueryInputs`:
  `plansAt` (no plans until G2-4), `houseUnlocked` (true until G2-5), `revealed` (true until phase 4). Passability
  gained `canBeRemoved`, `slopeBelow(corners, scale, limit)` (`heightAllowsWalking` delegates, unchanged) and
  `tileIsSoil`.
- **G2-3b** (`fef7205`): per-tile ore byte in `Terrain` (`kTileOreIron`, `kTileOreGold`), saved, hashed, cleared by
  `setVertexKind`; filled from the existing `MissionTerrain::isGoodForMine` (one rule, in game) and copied after
  `setTileBases`. Mine types come from `HouseTypeDefinition::mine`. Save version 34.
- Code maps: `docs/archive/recon/economy-recon/g2-3-placement-map.md`, `g2-3b-mine-map.md`, `g2-4-plans-map.md`.
- Quick suite 888/888 after the last merge.

## Decisions

- `noRoadCorner` is a data key, like `impassableCorner`, not hard-coded kind numbers.
- G2-3a did not bump the save version: the layout fingerprint did not change and the test forbids an empty bump. Saves
  from before it load with no Roadable bit; G2-3b's bump (34) ended that.
- A map loaded without a mission has neither tile bases nor ore; mines cannot be planned there. Kept, because the
  mission-less path has no tile definitions; changing it changes passability of such maps.
- The doubled slope limit on the right side and anti-diagonal (36) can only bind when two narrow pairs sit at 17
  (integer heights); the test pins that.
- An entrance tile with a lock marked earlier by another tile keeps Block, not BlockEntrance (Remake order).
- For G2-4: erase hits a house plan only on its footprint tiles (the index of ADR-0018 §3), not on every cell of the
  4x4; a remove with nothing to remove emits no event; `PlanKind` moves to a small header of its own so `command.hpp`
  can name it without an include cycle.

## Open

- The real-data ore check was skipped: add "some tile has non-zero ore" to the `[slow]` all-campaigns test in
  `tests/game/original_map_test.cpp`.
- Per-id `canBeRemoved`/`allBlocked` values are still unverified (tests set them synthetically); `maxBuilders`, X7,
  S13 as before.
- Scenarios cannot express plan commands (orders are group-only); the vocabulary is G2-14, so G2-4 tests are C++ unit
  tests.

## Next sessions

1. **G2-4** from `docs/archive/recon/economy-recon/g2-4-plans-map.md` (pinned to `9dbfe99`; G2-3b since moved the save version
   to 34, so G2-4 goes to 35). It adds only the four plan commands (`SetRepair` is G2-10, `DemolishHouse` G2-9), the
   pools after `Pool<Unit>` in `visitFields`, the tile index rebuilt in `rebuildCaches`, and the load check
   `builder.empty()` until G2-6. Then G2-5.
2. **Owner check of G1 in game** and the review session `c45fb84..main`, when the owner picks them.

## State

- Branch: `main`, pushed.
- Tests: quick suite 888/888.
- Not reviewed: `c45fb84..main`, grown by this session's ~907 added lines in 27 files.
