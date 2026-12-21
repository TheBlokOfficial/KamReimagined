# Runtime packs and asset provenance (A1, importer stage 1)

Design note before the review and the ADR. Input: the A1 mapping (`docs/recon/a1-importer-recon/mapping.md`, removed
when A1 closed; in git history before commit `docs: session 169 end`), [ADR-0003](../decisions/0003-asset-pipeline.md), [ADR-0033](../decisions/0033-releases-and-asset-provenance.md)
Decision 2, [asset-provenance.md](../research/kam-remake/asset-provenance.md). Owner decisions Q1–Q6 of 2026-12-08 are
folded in below.

**Goal.** The game reads nothing from the Remake install at runtime. The importer turns rows 1–16 of the mapping
inventory into packs under the build's data dir; the runtime reads only those. Every emitted item has a provenance in
one generated manifest. Maps and campaigns (`cmake/KrMaps.cmake`, `Campaigns/*/images.rxx`) stay as they are and still
read from the install at build time (they move to our own map format in phase 10); A1 only gives them manifest rows
(see Provenance).

## Layout on disk

`packDir = dataDir / "packs"`, derived in code, no new option or flag. Built by the `kam_reimagined_data` target and
installed with `data/`.

| Path under `packs/` | Content | Slice |
|---|---|---|
| `defines.krpk` | entries `palette` (S1); `mapelem`, `houses`, `units`, `tiles` (S2) | S1, S2 |
| `sprites/{tileset,trees,units,houses,gui,guimain}.krpk` | entry `sprites` each | S3 |
| `fonts.krpk` | per font `<name>` and `<name>/atlas/<n>` (6 fonts used today; `arial`, `consolas8` not imported) | S4 |
| `texts/locales.json`, `texts/game_texts.<code>.json` | own JSON, one texts file per language, all 30 (see Texts) | S4 |
| `sounds.krpk` | entry `effects` (the `sounds.dat` bank, props rates applied) | S5 |
| `speech/<loc>/...`, `sounds/...`, `music/...` | WAV, MP2, MP3 copied byte for byte (standard formats); `speech/` holds all 9 locales of the install (about 111 MB), the game picks one by the text language ([ADR-0028](../decisions/0028-sound.md)) | S5 |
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
| 7 | `FntxFont` without atlases, all glyphs |
| 8 | one font atlas (RGBA bytes; size from the font entry) |
| 9 | `SoundBank` without `headerRates` (dropped from the struct's payload; only data tests use it) |

**Encoding rules** (what `SaveArchive` cannot express directly):

- `std::optional` (`RxxSprite::bodyBounds`, the `HouseDatFile::records` slots): a presence bool, then the value if set.
- `SoundClip::samples`: a `u32` count, then each `int16` sample.
- Every count and byte array has a named `maxCount` / `maxSize` constant in `pack_file.hpp`, set above the largest real
  data; `SaveArchive` asserts them.
- Fonts: the pack keeps every glyph; for `FirstOnly` the pack reader keeps only glyphs with `atlasIndex == 0` and
  inflates atlas 0 only, as the Remake reader does.
- Each payload struct gets `friend bool operator==(const T&, const T&) = default;` in the slice that adds its kind.

**Versioning.** One `formatVersion` covers the container and every payload layout: any change to a `visit()` used here
bumps it. A per-kind `SchemaArchive` layout fingerprint pinned in `tests/data/pack_file_test.cpp` enforces this. Packs
are build products, so the runtime does not migrate: a wrong magic or version is a load error telling to rebuild the
data (`kam_reimagined_data`).

**Reader checks.** Magic, version, every `offset + storedSize` inside the file, `rawSize` at most 1 GiB (as
`RxxLimits::maxDecompressedBytes`), inflated size equal to `rawSize`, the archive stream consumed exactly with no reader
error, a requested entry present with the expected kind. A failure is an error value, never a crash.

**Reproducible output.** Entries in a fixed order (the order the importer writes them, not hashed-container order),
copied files sorted by generic path, manifest `path` and `source` with forward slashes (`generic_string()`), a fixed zlib
level, no timestamps, paths or build ids anywhere in a pack or the manifest. The same inputs give byte-identical packs,
copied trees and manifest.

**Texts.** `texts/game_texts.<code>.json` holds one language in the own-texts shape (`{"<id>": {"<code>": "..."}}`),
ids in numeric order, strings UTF-8; the importer fails on a `.libx` string that is not valid UTF-8. The language chain
reads 1–3 files, as today with `.libx`. `texts/locales.json` is `{"format": 1, "locales": [...]}` in `locales.txt` order,
each object with the `LocaleInfo` fields `code`, `title`, `codepage`, `needsFullFonts`, `flagSpriteId`, `fallbackCode`
(empty string when none), `translatorCredit`.

## Provenance

**Classes** (Q4): `original` (made by the original game's authors, including Remake's conversions of it), `remake`
(made by Remake's authors), `ours` (made in this project). Anything not verified is `remake`.

**Classification table** `assets_src/import/provenance.json`, hand-kept (Q3):

```json
{
  "format": 1,
  "rules": [
    {
      "source": "data/Sprites/Houses_a.rxx",
      "provenance": "original",
      "ranges": [{ "from": 2051, "to": 2079, "provenance": "remake" }],
      "basis": "asset-provenance.md: snow houses 2051-2079 are Remake-made"
    }
  ]
}
```

`source` is a path relative to the Remake install, or a folder ending in `/` for copied trees. `provenance` is the
default for the whole source; `ranges` override it for inclusive sprite-id ranges and must not overlap. `basis` is
free text citing the research. The importer fails when a source it emits has no rule, when a value is not one of the
three classes, or when ranges overlap; so the table is always complete and an unverified source is written down as
`remake` on purpose. `original` needs a `basis` citing a verification. The initial classifications are the Provenance
column of mapping §2, except that Tileset 1–256, `speech/` (every locale) and `trees` are `remake` with the basis "unverified:
Remake edits/derivation possible" (asset-provenance.md: tiles 3, 9, 13, 108 edited, conversion unverified, shadows
derived); ranges marked approximate there stay `remake` until verified.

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

`provenance.json` and the manifest also hold folder rows `Maps/` and `Campaigns/` with provenance `remake` (rows only,
no change to how maps and campaigns are built or shipped), so the publication-blocker list covers them.

`entry`, `from` and `to` are omitted where they do not apply. Range rows cover the ids actually present in the entry:
an absent id (`present == false`) splits a row, and a `ranges` entry that matches no present id is an importer error.
`input` comes from one constant in the importer, not from the table, so a change of input does not touch the format.
The importer writes the manifest with `format: 1`, and its provenance table parser rejects a table whose `format` is
not 1. Packs carry no
provenance bytes; the runtime never reads the manifest (Q3).

**Ids** (Q5). Sprites keep Remake's 1-based numeric ids; semantic names (ADR-0003 point 4) come in a later stage.

## Split per module

Within [overview.md](../architecture/overview.md); no new dependency edge.

| Module | Gets |
|---|---|
| `data` | the container (`kr/data/pack_file.hpp`: writer, reader, kinds, errors); `visit()` on each payload type; pack readers returning the same neutral structs as today. Remake-format readers stay here as the importer's input side. |
| `tools/asset_import` | `--packs <remakeDir> <assetsSrc> <outDir>` mode: Remake readers → packs, file copies, provenance table parser, manifest writer. Links `core`, `data` only. |
| `content` | `loadImportData` / `loadSimData` take `packDir` instead of reading the install; `rulesFingerprint` over the pack (below). |
| `game` | `startup_assets`, `game_ui`, `shell`, `application` read from `packDir`; `audio` unchanged (gets PCM and paths from `game`). |
| `app` (CMake) | custom command and stamp after `src/app/CMakeLists.txt`'s existing import step, inside the same `KR_KAM_REMAKE_DIR` guard (a CMake warning when it is absent), outputs appended to `KR_GAME_DATA_OUTPUTS`; `DEPENDS` on the importer, `provenance.json`, `assets_src/terrain/terrain_kinds.json`, the Remake input files and every copied file (speech, music, loose WAVs, listed by a configure-time glob). |

A missing pack keeps the policy of the file it replaces (fatal for the tileset), except that `defines.krpk`, its
`palette` entry and the houses and trees sprite packs become fatal too: packs are build products, so a missing one is a
broken build, not a legitimate absence.

**Rules fingerprint** (Q2, S2): `rulesFingerprint(dataDir, packDir)` keeps `rulesInputs`' order, its 15 JSON paths and
the length-prefix-then-bytes scheme. The three `defines/*.dat` entries are replaced, in the same positions, by the raw
(uncompressed) payloads of `mapelem`, `houses` and `units` from `defines.krpk`, so a change of zlib level does not
change it; the raw `tiles` payload is added as a new entry (`tiles.json` was never hashed). It changes once in S2; saves
made before S2 show as incompatible, which is accepted.

## Slices

Scope, size and model per slice are in mapping §4; what each delivers:

| Slice | Delivers |
|---|---|
| S1 | Container + kinds 6; `provenance.json` with the palette and every later source's rule, including `Maps/` and `Campaigns/`; importer `--packs`; manifest; build step; palette from `defines.krpk`; `KrPackage.cmake` no longer ships `pal0.bbm`. End to end visible: `SET_MAP_COLOR` colours in missions that use it. |
| S2 | Kinds 2–5; `loadSimData(dataDir, packDir)`; new fingerprint `rulesFingerprint(dataDir, packDir)`; tests of kind (b) in mapping §1 moved to `KR_GAME_DATA_DIR`; `.dat` and `tiles.json` no longer shipped. |
| S3 | Kind 1; six sprite packs with id-range manifest rows; sprite loaders on `packDir`; `.rxx` no longer shipped. |
| S4 | Kinds 7–8; `locales.json`, `game_texts.<code>.json` in the own-texts shape (`parseOwnTexts` gets a minimum-id parameter, 0 for game texts); font and language loading on `packDir`; `.fntx`, `.libx`, `locales.txt` no longer shipped. |
| S5 | Kind 9; WAV and music trees copied with folder rows; `Shell` sounds and music on `packDir`; the rest of `KrPackage.cmake`'s Remake list dropped. |
| S6 | `resolveKamDir`, `--kam-dir`, `ApplicationOptions::kamDir` and the "no KaM Remake directory" error removed; README and tools docs updated; ADR-0003 point 7 marked superseded (see the ADR below). |
| S7 | ADR-0003 point 3: `assets_src/import/input_files.json` records size and FNV-1a 64 hash of the importer's single input files (23 fixed files plus `data/text/*.libx`; the copied `speech`, `Music`, `Maps`, `Campaigns` are not covered). `--packs` refuses an install whose files differ, naming the file. `asset_import --record-inputs <kamDir> <assetsSrc>` regenerates the record for a new Remake version (see [tools/README.md](../../tools/README.md)). |

S3, S4, S5 are independent after S1; S6 last. Each slice moves the tests that pass `KR_ASSETS_DIR` or the Remake dir
to a runtime loader for its category onto the built pack dir in the same slice; every moved test skips (`SKIP`) when
`$KR_GAME_DATA_DIR/packs/manifest.json` is missing, as the `KR_KAM_REMAKE_DIR` tests skip today.

## Tests to pin

Critical only (CLAUDE.md Tests):

- **Container** (`tests/data/pack_file_test.cpp`): round trip of a small pack with several entries and kinds; each
  reader check above rejects a crafted bad file (magic, version, truncated table, offset out of range, `rawSize`
  mismatch, unknown entry, wrong kind); the per-kind layout fingerprint constants.
- **Round trip per kind**, in the slice that adds it: write, read, compare equal on real data.
- **Transformation equivalence**, per slice on real data (`KR_KAM_REMAKE_DIR`, `[slow]` when over ~1 s): the struct
  read from the pack equals, by its defaulted `operator==`, the struct the Remake reader returns from the install; never
  a comparison of encoded bytes. Fonts include a `FirstOnly` case; the sound bank compares every clip's `sampleRate`
  after props and its sample count.
- **Texts equivalence** (S4, `[slow]`, `KR_KAM_REMAKE_DIR`): for every language and id, `loadLocalizedTexts` from the
  install equals the text loaded from the JSON files, including empty entries and the "~~~String N out of range"
  fallback.
- **Import determinism**: two imports into two directories give byte-identical packs and manifest, and from S5 the
  copied music and speech trees.
- **Provenance table and manifest**: missing rule, unknown class, overlapping ranges, a range matching no present id and
  `format != 1` are errors; a range override wins over the source default in the manifest.
- **Fingerprint** (S2): stable across two imports; changes when any one of the 15 JSON files, the three define
  payloads or `tiles` changes; save and load tests pass against the pack dir.

Not tested: the contents of `provenance.json`, manifest row counts, copied file bytes.

## Sprite notes

- Unit sprites with no reference in the tables the game uses, siege machines included (`unit.dat` slots 28-29, ids
  8001..9270), are named `units/unreferenced/<id>` by the importer; the game does not use them.
- Map-object sprites shared between species are aliases in the definition JSON, not duplicated PNGs.
- Sprites sit on a 1/40-tile grid (a full pixel at zoom 1); at other zooms an object's foot can differ from the terrain
  by 1 px.
- Units are drawn from `Units_a.rxx`; its geometry equals `Units.rxx`, which a test pins.

## Gaps

- `TODO` pack sizes and start time (largest: `units.krpk`) unmeasured; S3 compares against the `startup:` log lines.
- `TODO` GUI ids and music provenance unverified; they stay `remake` until research settles them.
