# Runtime packs and asset provenance (A1, importer stage 1)

Design note before the review and the ADR. Input: [A1 mapping](../recon/a1-importer-recon/mapping.md) (inventory §1,
spec rows §2, slices §4), [ADR-0003](../decisions/0003-asset-pipeline.md), [ADR-0033](../decisions/0033-releases-and-asset-provenance.md)
Decision 2, [asset-provenance.md](../research/kam-remake/asset-provenance.md). Owner decisions Q1–Q6 of 2026-12-08 are
folded in below.

**Goal.** The game reads nothing from the Remake install at runtime. The importer turns rows 1–16 of the mapping
inventory into packs under the build's data dir; the runtime reads only those. Every emitted item has a provenance in
one generated manifest. Maps and campaigns (`cmake/KrMaps.cmake`, `Campaigns/*/images.rxx`) stay as they are: out of
A1.

## Layout on disk

`packDir = dataDir / "packs"`, derived in code, no new option or flag. Built by the `kam_reimagined_data` target and
installed with `data/`.

| Path under `packs/` | Content | Slice |
|---|---|---|
| `defines.krpk` | entries `palette` (S1); `mapelem`, `houses`, `units`, `tiles` (S2) | S1, S2 |
| `sprites/{tileset,trees,units,houses,gui,guimain}.krpk` | entry `sprites` each | S3 |
| `fonts.krpk` | per font `<name>` and `<name>/atlas/<n>` (6 fonts used today; `arial`, `consolas8` not imported) | S4 |
| `texts/locales.json`, `texts/game_texts.json` | own JSON, all 30 languages | S4 |
| `sounds.krpk` | entry `effects` (the `sounds.dat` bank, props rates applied) | S5 |
| `speech/eng/...`, `sounds/...`, `music/...` | WAV, MP2, MP3 copied byte for byte (standard formats) | S5 |
| `manifest.json` | provenance of everything above | S1, grows per slice |

## Container format `KRPK`

One generic container for every binary pack (Q1). All integers in `core::BinaryWriter`'s wire format.

**Header.** `char[4] "KRPK"`, `u16 formatVersion` (`kPackFormatVersion`, starts at 1), `u32 entryCount`.

**Entry table**, right after the header, in the order written: `u16 nameLength`, UTF-8 name, `u16 kind`,
`u64 offset` (from file start), `u64 storedSize`, `u64 rawSize`. Names are unique within a pack.

**Payloads.** Each entry is zlib-compressed on its own (so a loader decompresses only the entries it needs, e.g. atlas 0
of a font). The raw payload is the `SaveArchive` stream of one `visit()` type; the `kind` names that type:

| kind | Payload type (`kr::data`) |
|---|---|
| 1 | `std::vector<RxxSprite>` (1-based `index` kept, `bodyBounds` only in `units`) |
| 2 | `MapElements` |
| 3 | `HouseDatFile` |
| 4 | `UnitDatFile` |
| 5 | `std::vector<TileDefinition>` (already resolved against `terrain_kinds.json` at import) |
| 6 | `Palette` |
| 7 | `FntxFont` without atlases |
| 8 | one font atlas (RGBA bytes; size from the font entry) |
| 9 | `SoundBank` |

**Versioning.** One `formatVersion` covers the container and every payload layout: any change to a `visit()` used here
bumps it. Packs are build products, so the runtime does not migrate: a wrong magic or version is a load error telling to
rebuild the data (`kam_reimagined_data`).

**Reader checks.** Magic, version, every `offset + storedSize` inside the file, `rawSize` under a cap (the
implementer sets it above the largest real entry), inflated size equal to `rawSize`, the archive stream consumed exactly
with no reader error, a requested entry present with the expected kind. A failure is an error value, never a crash.

**Reproducible output.** Entries in a fixed order (the order the importer writes them, not hashed-container order), a
fixed zlib level, no timestamps, paths or build ids anywhere in a pack or the manifest. The same inputs give
byte-identical packs and manifest.

## Provenance

**Classes** (Q4): `original` (made by the original game's authors, including Remake's conversions of it), `remake`
(made by Remake's authors), `ours` (made in this project). Anything not verified is `remake`.

**Classification table** `assets_src/import/provenance.json`, hand-kept (Q3):

```json
{
  "format": 1,
  "rules": [
    {
      "source": "data/Sprites/Tileset.rxx",
      "provenance": "remake",
      "ranges": [{ "from": 1, "to": 256, "provenance": "original" }],
      "basis": "asset-provenance.md: tiles 257+, masks and animation frames are Remake-made"
    }
  ]
}
```

`source` is a path relative to the Remake install, or a folder ending in `/` for copied trees. `provenance` is the
default for the whole source; `ranges` override it for inclusive sprite-id ranges and must not overlap. `basis` is
free text citing the research. The importer fails when a source it emits has no rule, when a value is not one of the
three classes, or when ranges overlap; so the table is always complete and an unverified source is written down as
`remake` on purpose. The initial classifications are the Provenance column of mapping §2; ranges marked approximate
there stay `remake` (the conservative default) until verified.

**Manifest** `packs/manifest.json`, generated, one row per pack entry, per id range of an entry, or per copied file
or folder; rows sorted by `path`, `entry`, `from`:

```json
{
  "format": 1,
  "input": "KaM Remake r16397",
  "rows": [
    { "path": "sprites/houses.krpk", "entry": "sprites", "from": 1, "to": 2050, "source": "data/Sprites/Houses_a.rxx", "provenance": "original" },
    { "path": "sprites/houses.krpk", "entry": "sprites", "from": 2051, "to": 2079, "source": "data/Sprites/Houses_a.rxx", "provenance": "remake" },
    { "path": "music/", "source": "Music/", "provenance": "remake" }
  ]
}
```

`entry`, `from` and `to` are omitted where they do not apply. Range rows cover the ids actually present in the entry.
Packs carry no provenance bytes; the runtime never reads the manifest (Q3).

**Ids** (Q5). Sprites keep Remake's 1-based numeric ids; semantic names (ADR-0003 point 4) come in a later stage.

## Split per module

Within [overview.md](../architecture/overview.md); no new dependency edge.

| Module | Gets |
|---|---|
| `data` | the container (`kr/data/pack_file.hpp`: writer, reader, kinds, errors); `visit()` on each payload type; pack readers returning the same neutral structs as today. Remake-format readers stay here as the importer's input side. |
| `tools/asset_import` | `--packs <kamDir> <assetsSrc> <outDir>` mode: Remake readers → packs, file copies, provenance table parser, manifest writer. Links `core`, `data` only. |
| `content` | `loadImportData` / `loadSimData` take `packDir` instead of reading the install; `rulesFingerprint` over the pack (below). |
| `game` | `startup_assets`, `game_ui`, `shell`, `application` read from `packDir`; `audio` unchanged (gets PCM and paths from `game`). |
| `app` (CMake) | custom command and stamp after `src/app/CMakeLists.txt`'s existing import step, outputs appended to `KR_GAME_DATA_OUTPUTS`; `DEPENDS` on the importer, `provenance.json` and the Remake input files. |

A missing pack keeps the policy of the file it replaces: fatal where the Remake file was fatal (tileset), optional where
it was optional (trees, palette).

**Rules fingerprint** (Q2, S2): a hash of the raw (uncompressed) payloads of `mapelem`, `houses`, `units` in that order,
so a change of zlib level does not change it. It changes once in S2; saves made before S2 show as incompatible, which is
accepted.

## Slices

Scope, size and model per slice are in mapping §4; what each delivers:

| Slice | Delivers |
|---|---|
| S1 | Container + kinds 6; `provenance.json` with the palette and every later source's rule; importer `--packs`; manifest; build step; palette from `defines.krpk`; `KrPackage.cmake` no longer ships `pal0.bbm`. End to end visible: `SET_MAP_COLOR` colours in missions that use it. |
| S2 | Kinds 2–5; `loadSimData(dataDir, packDir)`; new fingerprint; tests of kind (b) in mapping §1 moved to `KR_GAME_DATA_DIR`; `.dat` and `tiles.json` no longer shipped. |
| S3 | Kind 1; six sprite packs with id-range manifest rows; sprite loaders on `packDir`; `.rxx` no longer shipped. |
| S4 | Kinds 7–8; `locales.json`, `game_texts.json` in the own-texts shape (`parseOwnTexts` gets a minimum-id parameter, 0 for game texts); font and language loading on `packDir`; `.fntx`, `.libx`, `locales.txt` no longer shipped. |
| S5 | Kind 9; WAV and music trees copied with folder rows; `Shell` sounds and music on `packDir`; the rest of `KrPackage.cmake`'s Remake list dropped. |
| S6 | `resolveKamDir`, `--kam-dir`, `ApplicationOptions::kamDir` and the "no KaM Remake directory" error removed; README and tools docs updated; ADR-0003 point 7 marked superseded (see the ADR below). |
| S7 (opt.) | ADR-0003 point 3: size and hash list of the read input files in `assets_src/import/`; the importer refuses another version. |

S3, S4, S5 are independent after S1; S6 last. Each slice moves the tests that pass `KR_ASSETS_DIR` or the Remake dir
to a runtime loader for its category onto the built pack dir in the same slice.

## Tests to pin

Critical only (CLAUDE.md Tests):

- **Container** (`tests/data/pack_file_test.cpp`): round trip of a small pack with several entries and kinds; each
  reader check above rejects a crafted bad file (magic, version, truncated table, offset out of range, `rawSize`
  mismatch, unknown entry, wrong kind).
- **Round trip per kind**, in the slice that adds it: write, read, compare equal on real data.
- **Transformation equivalence**, per slice on real data (`KR_KAM_REMAKE_DIR`, `[slow]` when over ~1 s): the struct
  read from the pack equals the struct the Remake reader returns from the install.
- **Import determinism**: two imports into two directories give byte-identical packs and manifest.
- **Provenance table parser**: missing rule, unknown class and overlapping ranges are errors; a range override wins
  over the source default in the manifest.
- **Fingerprint** (S2): stable across two imports; save and load tests pass against the pack dir.

Not tested: the contents of `provenance.json`, manifest row counts, copied file bytes.

## Gaps

- `TODO` pack sizes and start time (largest: `units.krpk`) unmeasured; S3 compares against the `startup:` log lines.
- `TODO` GUI ids and music provenance unverified; they stay `remake` until research settles them.
