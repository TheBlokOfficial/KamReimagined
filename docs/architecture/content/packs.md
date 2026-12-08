# Runtime packs

Part of the [content architecture](README.md). The importer turns the Remake install into packs under `data/packs/` at
build time; the game reads only those. The design is [runtime-packs.md](../../design/runtime-packs.md) and the decision
[ADR-0035](../../decisions/0035-runtime-packs-and-provenance-manifest.md); this file describes the built reader side
(`src/data/src/pack_file.cpp`, `locales_json.cpp`), who reads which pack, and the provenance table the importer checks.
The importer's run is in [tools/README.md](../../../tools/README.md).

## Files and readers

| Under `packs/` | Read by | When a read fails |
|---|---|---|
| `defines.krpk`: `palette`, `mapelem`, `houses`, `units`, `tiles` | `loadSimData`, `loadImportData`, `rulesFingerprint` | an error value returned to startup |
| `sprites/<set>.krpk` (one entry, `sprites`) | `readSpritePack` in `startup_assets.cpp`, `game_ui.cpp` | the message names the file |
| `fonts.krpk`: `<name>` and `<name>/atlas/<n>` | `readFontFromPack` in `game_ui.cpp` | the UI is not loaded |
| `sounds.krpk` (`effects`) | `readSoundPack` in `shell.cpp` | no effects bank is loaded |
| `texts/locales.json`, `texts/game_texts.<code>.json` | `game_ui.cpp` | see Locales |
| `manifest.json` | nobody at runtime | not applicable |
| `speech/`, `sounds/`, `music/` | copied WAV and MP2/MP3, read as plain files | per file |

Packs are build products: a missing one is a broken build, not an optional file. The importer runs only when
`KR_KAM_REMAKE_DIR` is set (a CMake warning otherwise), and tests that need packs skip when `manifest.json` is absent.

## Container KRPK

Header `KRPK`, `u16` version, `u32` entry count; then the entry table (name, kind, offset, stored size, raw size); then
the payloads, each zlib-compressed alone. Layout and kinds are in `pack_file.hpp` and the design note; the rules the
code enforces:

- `parsePack` checks the header and table only: magic (`BadMagic`), version equal to `kPackFormatVersion`
  (`UnsupportedVersion`), entry count at most `kPackMaxEntries`, a name of 1 to `kPackMaxNameLength` bytes, unique
  names, `offset + storedSize` inside the file (`EntryOutOfRange`), raw size at most `kPackMaxRawBytes`
  (`EntryTooLarge`). Both version and magic errors tell the user to rebuild the data (`kam_reimagined_data`).
- `readPackPayload` finds the entry by name, requires the expected kind (`MissingEntry`, `WrongKind`) and inflates with
  a budget of raw size plus one byte, so a payload that ends early and one that runs long are both `SizeMismatch`;
  zlib damage is `Corrupt`.
- `readPackValue<T>` decodes the payload through `PackPayload<T>::visit` and requires the stream consumed exactly,
  else `BadPayload`. Failures are error values with a message that names the entry, never a crash or an assert.
- Each payload type bounds its counts and byte arrays with a named constant (`kPackMaxSprites`, `kPackMaxTiles`,
  `kPackMaxGlyphs`, `kPackMaxSoundClips`, and so on) and checks its invariants in `visit` with `ar.check`: sprites keep
  slot order (`index == position + 1`) and their pixel arrays match the size; tile `i` has id `i`; glyphs ascend by code
  point, name an existing atlas and lie inside it.
- `PackWriter` collects entries in the order added and lays them out with one fixed zlib level
  (`kPackZlibLevel`), so equal input gives equal bytes. Its misuse (empty or duplicate name, oversize payload, too many
  entries) asserts: the importer is the only caller.
- One `kPackFormatVersion` covers the container and every payload layout. A change to any `visit` bumps it; the test
  below pins each kind's `SchemaArchive` fingerprint to force that. Packs are rebuilt, never migrated.

Tile corner kinds inside the `tiles` entry are indices into `terrain_kinds.json` as it was at import. `loadImportData`
rejects the entry when a corner names a kind past the running table, so a pack built from another table fails at load,
not as a bad index later.

Fonts: `addFontToPack` writes the font entry without pixels, then one entry per atlas. `readFontFromPack` with
`FirstOnly` inflates atlas 0 only and drops glyphs of other atlases, as Remake's reader does; each atlas must be exactly
`atlasWidth * atlasHeight * 4` bytes.

## Locales and texts

`locales.json` is `{"format": 1, "locales": [...]}`. `parseLocalesJson` is strict: unknown keys, a `format` other than
`kLocalesJsonFormat`, a code that is not three lower-case letters (also the fallback code, when set) and a repeated code
are errors with file, line and column. Array order is the file order. `title`, `fallbackCode` and `translatorCredit`
may be empty; an empty fallback means none. The code becomes part of a file name, hence the strict form.

`loadUiLanguage` (`game_ui.cpp`): an unknown language falls back to `eng` with a warning; no `eng` entry, or an unreadable
`locales.json`, means no UI. The language chain (`languageChain`) names the chosen language and its fallbacks; each is read from
`game_texts.<code>.json`, and only the chosen language's file is required. The language list offered in the options is
the locales whose texts file exists. All atlases of a font load when the locale has `needsFullFonts` or the player
asked for full fonts; otherwise atlas 0.

## Provenance (importer side)

Every item the importer emits needs a class: `original`, `remake` or `ours`, from the hand-kept
`assets_src/import/provenance.json` (rules per source path or folder, with sprite-id range overrides). The importer
(`tools/asset_import`, `parseProvenanceTable`, `classifyItems`) refuses, with a message, a `format` other than 1, an
unknown class, inverted or overlapping ranges, a repeated source, an `original` without a `basis`, an emitted source
with no rule, and a range that matches no present id. It then writes `packs/manifest.json`: rows sorted by path, entry
and `from`, one per entry, id range or copied file or folder, with the input name from `kImportInput`. Unverified
content is `remake` on purpose. Packs carry no provenance bytes and the game never reads the manifest.

## Rules fingerprint

`rulesFingerprint` reads `defines.krpk` and hashes the raw payloads of `mapelem`, `houses`, `units` and `tiles`; the
mechanics are in [save-file.md](save-file.md).

## Deviations from Remake

The runtime does not parse Remake's `.dat`, `.rxx`, `.fntx`, `.libx` or `locales.txt`: they are converted at build time
(ADR-0035). The importer, not the runtime, reads those formats. Maps and campaigns are still read from Remake's files
at runtime; see [data-files.md](data-files.md). None numbered in [deviations.md](../../design/deviations.md).

## Gaps

- `readPack` reads a whole pack file into memory, then inflates entries on request; the largest packs (units) are
  loaded in full even when one entry is needed. Pack sizes and start time are unmeasured (design note TODO).
- `parsePack` does not check that payload ranges avoid the table or each other; a damaged table that overlaps entries
  fails at inflate or decode instead.
- The `kind` field is not validated at parse time, only against the requested kind at read time.
- GUI ids and music provenance are unverified and stay `remake` until research settles them.
- Own map format: proposed, not built. Maps and campaigns stay outside the packs (ADR-0035 point 6).

## Tests

`tests/data/pack_file_test.cpp`: round trip in write order, each bad-file rejection as an error value, the per-kind
layout fingerprints pinned to the format version, and round trips with bound checks for fonts (`FirstOnly` included),
define payloads, sprites and the sound bank.
`tests/asset_import/pack_import_test.cpp`: a bad provenance table, manifest classification, byte-identical output of two
imports, and equality of the pack content with what the Remake readers return for palette, defines, texts, fonts, sprites
and sounds (the last group needs `KR_KAM_REMAKE_DIR`).
`tests/data/own_texts_test.cpp`: locales JSON round trip, rejected forms and an unreadable file.
`tests/content/save_file_test.cpp`: the fingerprint over the define payloads.
No dedicated test for `loadUiLanguage`'s fallback to `eng` or for the tile-kind range check in `loadImportData`.
