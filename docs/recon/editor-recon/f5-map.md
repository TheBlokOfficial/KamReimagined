# F5 map: `ground` and `target` in the simulation's terrain

Pinned to `b100c448` (main). Design: [map-format.md](../../design/map-format.md) "Sim layers", "Layer file", "Slices";
[ADR-0058](../../decisions/0058-ground-under-every-mountain.md), [ADR-0059](../../decisions/0059-mining-reveals-the-ground.md).
"Verified" means read in the code at that commit; "inferred" and "unmeasured" are marked. Nothing was built or run.

## Goal and done

`Terrain` holds two more per-vertex arrays: `ground` (TerrainKind under a mountain or deposit) and `target` (height
under a mountain). Elsewhere `ground == kind` and `target == height` when the terrain is made; no write in a match
maintains them. Nothing reads them in a match (F6 adds the readers).

Done when:
- save, load, state hash and schema fingerprint carry both arrays; `kWorldSaveVersion` is 95 with a `kSaveVersions` row;
- imported Remake maps derive them (below); our map format writes the layers `ground` and `target`, and reads a file
  without them by deriving;
- the three golden files are re-recorded after the proof under "Proving the hashes";
- load time on the installed map with the most stone is measured and reported;
- formatted, warning-free, full quick suite green, the `[slow]` golden cases run and not skipped.

## Signatures and fields

`src/sim/include/kr/sim/terrain.hpp` / `src/sim/src/terrain.cpp`:

```cpp
std::vector<std::uint8_t> m_ground;  // per vertex, TerrainKind
std::vector<std::uint8_t> m_target;  // per vertex, height
[[nodiscard]] TerrainKind groundAt(std::int32_t x, std::int32_t y) const noexcept;
[[nodiscard]] std::uint8_t targetAt(std::int32_t x, std::int32_t y) const noexcept;
void setVertexGround(std::int32_t x, std::int32_t y, TerrainKind ground) noexcept;
void setVertexTarget(std::int32_t x, std::int32_t y, std::uint8_t target) noexcept;
[[nodiscard]] std::span<const std::uint8_t> ground() const noexcept;
[[nodiscard]] std::span<const std::uint8_t> target() const noexcept;
void resetGround() noexcept;  // ground = kinds, target = heights, over the whole map
```

- Constructor: `ground` all Grass, `target` all 0, which matches the flat terrain.
- No journal entry (`VertexWrite` is the fog memory; the player never sees these) and no side effects.
- `visitFields`: `ar.bytes` for both right after `m_kinds` (vertex arrays together), both in the size check, and
  `isValidTerrainKind` on `m_ground` when loading. `target` takes every byte. Do not check "ground == kind where there is
  no mountain": later writes break it legitimately.
- `TerrainView` is unchanged (F6 adds `ground` with its reader).

`terrain_state.hpp/.cpp`: `bool setGround(x, y, TerrainKind)` and `bool setTarget(x, y, std::uint8_t)`, return whether
changed, **mark nothing** (design silent; no consumer exists, and `TerrainDirtyMask` has no bit for them). Say so in the
header comment, as the class contract says every mutator records something (`terrain_state.hpp:15-20`).

New `src/sim/include/kr/sim/ground_derive.hpp` + `src/sim/src/ground_derive.cpp` (add to `src/sim/CMakeLists.txt`):

```cpp
// Sets ground and target of the whole of `terrain` from its visible state. Deterministic.
void deriveGround(Terrain& terrain, const PassabilityRules& rules);
```

A sim function (design silent on placement) because both `original_map.cpp` and the own-map path need it, it is built
on `digStone`, and F6 then has one place that must keep today's dig rule.

## Every place that touches terrain

### Must change (verified)

| Place | What |
|---|---|
| `terrain.hpp:236-305`, `terrain.cpp:18-27`, `:118-154` | members, constructor, setters, `visitFields`. Save, load, hash and schema all come from it (`terrain.cpp:168-176`) |
| `terrain_state.hpp:37-54`, `terrain_state.cpp:97-104` | two setters |
| `terrain_generator.cpp:222-229` | `resetGround()` before return (used by `match_assembly.cpp:156` for generated matches) |
| `original_map.cpp:277-292` | `resetGround()` after `buildTerrain` (maps without mission or rules; they get no deposits) |
| `original_map.cpp:326-338` | after the final heights (`:334-338`), `deriveGround`. It must be the last terrain write of the import |
| `original_map.cpp:31-49` (`loadOwnMap`) | derive when the file had no layers |
| `kr_map.cpp:31-61` | layers `kGround`, `kTarget` after `kKind`, both `{perVertex, 1 byte, required=false}` (enum order is write order) |
| `kr_map.cpp:117-140` | `ground` validates as `kind` does (`Custom` only with a look); `target` takes any byte |
| `kr_map.cpp:191-204` | `encodeLayers`: always write both (this also feeds `validateMap`, `:560-567`) |
| `kr_map.cpp:221-253` | `decodeTerrain`: set both after kinds and heights; absent: `resetGround()` here, derivation in `loadOwnMap` |
| `kr_map.cpp:427-435` | exactly one of the two present is `MissingLayer`, like `look`/`lookKinds` |
| `kr_map.hpp:63-68` | `KrMapReadResult` gets `bool groundMissing = false;` |
| `world_save.hpp:20` | 94 -> 95 |
| `tests/sim/world_save_test.cpp:404` | append `SaveVersion{95, ...}` (value from the failing fingerprint test) |
| `tests/sim/state_archive_test.cpp:49-66` | `rawTerrain` hand-writes the stream: add the two arrays |
| `tests/content/kr_map_test.cpp:268-285` | `checkSame` compares `ground()` and `target()` |

**Design gap, recommended choice.** "A version 1 file without `ground` and `target` gets the import derivation", but
`readKrMap` has no passability data (`KrMapRules`, filled at `original_map.cpp:35-40`). Use the `groundMissing` flag and
derive in `loadOwnMap`, which has `MissionTerrainRules`. It is the only caller of `readKrMap` in `src/` (verified) and
the editor opens maps through it (`editor_screen.cpp:77`). Rejected: a `KrMapRules` member (changes aggregate inits in
`kr_map_test.cpp:43,663`, `match_assembly_test.cpp:72`, `mapdoc/history_test.cpp:32`, one of them F3b's test file).

**Building the rules** (one helper in `original_map.cpp`, used by both call sites):
`sim::PassabilityRules(rules.kinds, rules.elements.first<data::kMapElementCount>(), *rules.deposits)`.
`MissionTerrainRules::elements` is a dynamic span (`original_map.hpp:261`), the constructor wants the fixed extent
(`passability.hpp:76-78`), and `deposits` may be null (`original_map.hpp:268`; then pass `{}` for an own map, and the
import has no deposits anyway). Call it only when the terrain has a stone or coal deposit, so tests with partial data
never reach `first<>`. These are the same sources as the match's rules (`world_assembly.cpp:38`, `:483-495`).

### Carried automatically (verified)

- `Terrain` copy and move: `mapdoc/src/display_world.cpp:19`, `OriginalMap`, `TerrainState`.
- World save, load, start snapshot and rejoin: `world_save.cpp:297`; temporary worlds `:41`, `:545`.
- Scenarios go through the mission overload (`scenario_build.cpp:416-417`), so their stone tiles are derived.
- Editor document from an imported map (`editor_screen.cpp:77`); flat document (`mapdoc/src/document.cpp:138-149`).

### No change in F5 (verified), but F6 or a later editor slice must know

- `setHeight`/`setKind` paths: `terrain_flatten.cpp:97`, `stone_dig.cpp:86`, `ore_dig.cpp:76`, debug commands
  `world_commands.cpp:293-297`.
- `display_world.cpp:53-62` mirrors only height and kind. Equal today because no stroke writes `ground`/`target`; the
  slice that does (A3 in `editor.md`) must add the mirroring and put both into `VertexState` (`stroke.hpp:28-33`).
- `Stroke::setHeight` (`mapdoc/src/document.cpp:36`) leaves `target` stale. Only tests call it (inferred from the
  search: the editor has only the object brush).
- Hand-built worlds in C++ tests keep the constructor values after `setVertexHeight`; F6 tests must call `resetGround`.
- Read-only users (gizmo, `map_stats`, renderer, `SeenTerrainView`): nothing to do.

## Derivation rule for imported maps

```
resetGround
coal pass: every vertex of a coal tile: ground = Dirt          // stone overwrites below
scratch = TerrainState(copy of terrain, rules)                  // no rebuild() needed by digStone
for y = height-1 .. 0, x = 0 .. width-1:                        // south (large y) to north, west to east
    while digStone(scratch, {x, y}): scratch.clearJournals()    // returns false once spent
for every vertex of a tile that held stone before the run:
    ground = scratch.kindAt, target = scratch.heightAt
```

- The order matters twice (verified): the ground is read from the stand tile `y+1` (`stone_dig.cpp:57-65`), already
  mined when going south to north; and the last spent tile around a shared vertex decides its kind.
- Only vertices touching stone take the scratch height. The flatten also moves vertices further out
  (`terrain_flatten.cpp:100-113`); those keep `target = height`.
- Iron, gold, barren rock: `ground = kind`, `target = height`. A `Stone` vertex with no stone deposit around it (layered
  transition tiles get no deposit, `original_map.cpp:268`) keeps `ground = Stone`. As designed.

Edge cases (from `stone_dig.cpp`, verified):
- Stone tile in the bottom row: no stand tile, ground is **Grass**, also on a snow map.
- Stand tile with water, lava, mixed snow and grass, or anything outside Grass, CoastSand, Dirt, Snow, SnowOnDirt:
  **Grass** (`:16-19`, `:39-55`). "No plain ground nearby" therefore also means Grass. A stand tile whose non-stone
  corners share one of these kinds gives that kind.
- Map edge: `factorable` excludes border vertices from the average (`terrain_flatten.cpp:35-39`) but corners still
  move; no out-of-bounds access (`holdsStone` checks `containsTile`).
- Water next to a deposit: water vertices are not factorable (inferred from the terrain kind data) and only corners of
  stone tiles are written.
- These are today's mining results, not new choices; do not "improve" them here.

Determinism (inferred from code): integer only, fixed iteration order, no containers with hashed order, inputs are the
map and rule files that the rules fingerprint already covers. House locks do not exist at import time and `digStone`
ignores them (`stone_dig.cpp:89`). F6 changes `digStone` for matches; it must keep the old dig and flatten for this
function, or every imported map's `target` changes.

Cost: each dig may recurse through `flatten` (depth up to 32 over 3 x 3). Unmeasured; see step 6.

## Old saves and old maps

- Version 94 saves, replays in them and snapshots: rejected (`world_save.cpp:35-37`), listed as `Incompatible`
  (`save_file.cpp:426`). No migration. `kSaveContainerVersion` stays. Rules fingerprint and network check change with
  the version (`save_file.cpp:477`, `guest_start.cpp:22`).
- Own maps written before F5: still `formatVersion` 1; read, derived in `loadOwnMap`. No `.krmap` or save fixture is
  checked in (verified by glob), and no game code writes maps yet.
- An older build reading a new map reports an unknown layer. Accepted by the design (version 1 may change).

## Behaviour or only the hash

Only the hash and the save bytes. No match code reads the arrays; derivation works on a scratch copy and writes only
`ground`/`target`. A slip in the second point is the one way F5 changes behaviour, and the proof below catches it.

## Proving the hashes

`HashArchive::bytes` adds a length and the bytes (`core/archive.hpp:185-188`), so omitting both calls restores the exact
old stream (inferred: the version number is not part of `World::visit`; the run confirms it). Temporary, uncommitted,
in `Terrain::visitFields`:

```cpp
if constexpr (!std::is_same_v<Ar, core::HashArchive>) {
    ar.bytes(self.m_ground, vertexCount);
    ar.bytes(self.m_target, vertexCount);
}
```

1. With the whole slice done and this edit in, all golden cases pass with the **old** values: terrain edit, terrain work
   `[slow]`, mission `[slow]` (needs `KR_KAM_REMAKE_DIR`; check that none reports skipped).
2. Stronger, cheap: `tests/content/state_hash_dump_test.cpp` (`[.hash-dump]`, `KR_HASH_DUMP=<file>`) on base and on the
   slice with the edit, then `fc`: covers every scenario and TSK04, also after load. Must be identical.
3. Remove the edit, re-record. The tests print no values (`scenario_run_test.cpp:218,347`,
   `mission_determinism_test.cpp:91`): add a temporary print, take values from two identical runs, update the "Recorded
   with world save version" line in each file, remove the print.

## Cost at 256 x 256

- +2 bytes x 257 x 257 = **132,098 B** per `Terrain` (arrays 525,314 B -> 657,412 B, +25%); 2,101,250 B at 1024.
- Each save and snapshot grows by the same before compression; each state hash walks 132 KB more (about 0.1-0.2 ms if
  FNV runs near 1 ns per byte: inferred, unmeasured).
- Import: one extra terrain copy (under 1 MB at 256, temporary) plus journals, cleared per dig; time unmeasured.

## Steps (each leaves the build green)

1. `Terrain` members, accessors, `resetGround`, `visitFields`; generator and basic import call `resetGround`; version
   95, `kSaveVersions` row, `rawTerrain`. Golden tests are red from here: record them only at step 7.
2. `TerrainState` setters.
3. `ground_derive` with its test.
4. Call it from the mission import; rules helper.
5. `kr_map` layers, `groundMissing`, derivation in `loadOwnMap`, `kr_map_test` changes.
6. Load time: temporary local timing around `deriveGround` over the installed maps; pick the one with most stone tiles.
   Report map, tile count and ms (debug and release differ a lot; prefer release).
7. Proof and re-record; `tools/kr.ps1 format`; `tools/check.ps1`, then the slow golden cases (`-Full` or `-Filter`).

If steps 1-6 are committed separately on the branch, `main` gets them only together with step 7.

## Critical tests

- `tests/sim/ground_derive_test.cpp` (register beside `tests/CMakeLists.txt:124`): two stone tiles sharing a vertex
  with different ground below; expected values equal to mining in that order on a `TerrainState`; a coal vertex beside
  stone and one without; a bottom-row stone tile; heights and kinds of the input unchanged.
- `state_archive_test.cpp`: round trip with `ground != kind`, `target != height`; hash differs when either differs;
  invalid `ground` byte rejected.
- `kr_map_test.cpp`: sample document with values differing from kind and height; both layers removed -> `groundMissing`
  (this is the migration case); one removed -> `MissingLayer`; bad `ground` value -> `BadValue`.
- `match_assembly_test.cpp:65` (unchanged) already compares Remake map against own copy by state hash: run it.
- Own map without layers through `loadMapFile` equals the import (critical for the `loadOwnMap` wiring).
- Save and load in the middle of mining: covered by the scenario save/load pass; add nothing unless none mines stone.

## Size

Read about 1700 lines, write about 500 (about 110 of them golden values). 2200 x 13 + 40k = about 70k: **one agent, do
not split.** The only possible seam (sim and save, then the format layers) would make the goldens and the version
change twice.

## Next to F3b

F3b: `match_assembly.cpp`, `lobby_session.cpp`, `map_catalog.cpp` (`mapContentHash` returns nothing for our maps,
`:146`), its tests. F5 touches none of them. **They can run in parallel.** One possible overlap (inferred): if F3b drops
disabled locations inside `loadOwnMap` (`original_map.cpp:31-49`), both edit that function, a small merge. F3b's hash
covers the layer file's bytes, so F5 needs nothing in it. Merging F5 moves every state hash; F3b tests only compare
runs with each other (inferred).

## Open against the design

1. The design does not say how `readKrMap` derives (no passability data); resolved above with `groundMissing`.
2. `editor.md` gives `ground`/`target` upkeep to A3, but the kind brush A1 is queued before it (`status.md:56,62`). A1
   would save maps with stale `ground` and break "equal maps give equal files" (map-format.md "Sim layers"). Recommend:
   A1 adds `ground` to the stroke (undo and `DisplayWorld::mirror` included), or runs after that part of A3.
