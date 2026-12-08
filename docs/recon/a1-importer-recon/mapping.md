# A1 mapping: asset importer stage 1 (runtime packs + provenance manifest)

Read-only mapping. Excerpts are verbatim; `...` marks omissions. Builds on
[p1 mapping](../p1-package-recon/mapping.md) §3, which is verified and completed here.

## 1. Inventory of runtime reads of the Remake install

All go through `kamDir`, resolved in `src/game/src/startup_assets.cpp:105-117`:
```cpp
    std::filesystem::path resolveKamDir(const ApplicationOptions& options) {
        if (!options.kamDir.empty()) {
            return options.kamDir;
        }
        const char* fromEnvironment = std::getenv("KR_KAM_REMAKE_DIR");
        ...
        const std::filesystem::path packaged = options.dataDir.parent_path() / "kam";
        return std::filesystem::is_directory(packaged, ignored) ? packaged : std::filesystem::path();
    }
```
Callers of `resolveKamDir`: `startup_assets.cpp:147-151` (fatal "no KaM Remake directory" error), `application.cpp:82,188`,
`shell.cpp:169,289,525`. Option: `application.hpp:46-49` (`kamDir`), flag `command_line.cpp:189-196` (`--kam-dir`).
Grep of `src/` for `getenv|"data" /|kamDir` found no other runtime read (verified).

| # | Category | File(s) in install | Loader (module) | Reader (`kr::data`) | Place |
|---|---|---|---|---|---|
| 1 | Tileset sprites | `data/Sprites/Tileset.rxx` | `loadStartupAssets` (game) | `readRxx` Standard | `startup_assets.cpp:182-188` (fatal) |
| 2 | Tree sprites | `data/Sprites/Trees_a.rxx` | `loadMapObjectAssets` (game) | `readRxx` Standard | `startup_assets.cpp:21-30` (optional) |
| 3 | Unit sprites | `data/Sprites/Units_a.rxx` | `loadUnitSprites` (game) | `readRxx` WithBodyBounds | `startup_assets.cpp:34-43` |
| 4 | GUI sprites (world) | `data/Sprites/GUI_a.rxx` | `loadGuiSprites` (game) | `readRxx` | `startup_assets.cpp:48-57` |
| 5 | GUI sprites (UI) | `GUI_a.rxx`, `GUIMain.rxx` | `loadUiAssets` (game) | `readRxx` | `game_ui.cpp:45-67` |
| 6 | House sprites | `data/Sprites/Houses_a.rxx` | `loadHouseSprites` (game) | `readRxx` | `startup_assets.cpp:119-128` |
| 7 | Defines | `data/defines/mapelem.dat`, `houses.dat`, `unit.dat` | `loadSimData` (content) | `readMapElements`, `readHouseDat`, `readUnitDat` | `world_assembly.cpp:142-148,165-171,187-193` |
| 8 | Tile table | `data/defines/tiles.json` | `loadImportData` (content) | `readKamTiles(path, terrainKinds)` | `world_assembly.cpp:411-416` |
| 9 | Palette | `data/gfx/pal0.bbm` | `loadImportData` (content) | `readPalette` (optional) | `world_assembly.cpp:443-449` |
| 10 | Rules fingerprint | the 3 `.dat` of row 7 (bytes hashed) | `rulesFingerprint` (content) | `readTextFile` | `save_file.cpp:30-49,317-329` |
| 11 | Locales + texts | `data/locales.txt`, `data/text/text.<code>.libx` (30 langs) | `loadUiLanguage` (game) | `readLocales`, `loadLocalizedTexts(dataDir, code)` | `game_ui.cpp:95-140`; language switch `shell.cpp:525` |
| 12 | Fonts | `data/gfx/fonts/{outline,grey,metal,game,mini,antiqua}.fntx` | `loadUiLanguage` (game) | `readFntx(path, atlasSet)` | `game_ui.cpp:17-18,142-154` |
| 13 | Effects bank | `data/sfx/sounds.dat` | `Shell::loadClickSounds` (game) | `readSoundBank` | `shell.cpp:288-298` |
| 14 | Unit speech | `data/sfx/speech.eng/<unit>/<name><n>.wav`, alerts `<name>NN.wav` (455 files, glob) | `SoundDirector` (game) | `readWavFile` lazily | `shell.cpp:302`; `sound_director.cpp:184-231` |
| 15 | Loose WAVs | `Sounds/UI/ButtonClick.wav`, `Sounds/Misc/{Victory,Defeat}.wav`, `Sounds/Buildings/MarketPlace/Trade.wav` | `Shell::loadClickSounds` | `readWavFile` | `shell.cpp:323-338` |
| 16 | Music | `Music/*` (22 `.mp2`, 2 `.mp3`, glob) | `startMusic` (game) | miniaudio streams the paths | `application.cpp:62-104` |

Not via `kamDir`, but Remake content copied at configure time and read from our install dir (outside A1's list, see Q6):
`Maps/` and `Campaigns/` (`cmake/KrMaps.cmake:13-64`), incl. `Campaigns/*/images.rxx` read by `loadCampaignImages`
(`game_ui.cpp:77-93`), campaign/map `.libx`, briefing `.mp3`.

`cmake/KrPackage.cmake:23-44` mirrors rows 1-16 into `kam/` (the list A1 empties):
```cmake
    foreach (sprite IN ITEMS Tileset Trees_a Units_a GUI_a GUIMain Houses_a)
        install(FILES "${kam}/data/Sprites/${sprite}.rxx" DESTINATION kam/data/Sprites)
    endforeach ()
    install(FILES "${kam}/data/defines/mapelem.dat" "${kam}/data/defines/houses.dat" "${kam}/data/defines/unit.dat"
            "${kam}/data/defines/tiles.json" DESTINATION kam/data/defines)
    install(FILES "${kam}/data/gfx/pal0.bbm" DESTINATION kam/data/gfx)
    file(GLOB fonts "${kam}/data/gfx/fonts/*.fntx")
    ...
    install(DIRECTORY "${kam}/Music" DESTINATION kam)
```
Note: the font glob also ships unused `arial.fntx`, `consolas8.fntx` (install listing).

**What the importer produces today.** `tools/asset_import/src/main.cpp:1-6,102-114`: only `unlocks/<campaign>/<mission>.unlock.json`
and `events/<campaign>/<mission>.events.json` from campaign scripts. Build wiring `src/app/CMakeLists.txt:27-42,60-65`
(custom command + stamp, `DEPENDS asset_import <scripts>`, appended to `KR_GAME_DATA_OUTPUTS`, target
`kam_reimagined_data`). No pack format, manifest, provenance or input-version check (ADR-0003 pt 3) exists
(grep of `docs/`, `assets_src/`, `src/data`). `tools/asset_import/CMakeLists.txt:1-10` links `kr::data` only.

**Tests.** 56 test files read `KR_KAM_REMAKE_DIR` (grep count, 215 hits). Two kinds: (a) Remake-format reader tests
(`*_kam_remake_test`, `mission_*`, `original_map_test` reading `.dat` directly): these stay, the readers remain the
importer's input side. (b) Tests calling the runtime loaders with the Remake dir: `tests/content/scenario_support.hpp:32-46`,
`scenario_load_test.cpp:63-65`, `scenario_run_test.cpp:65-67`, `world_assembly_test.cpp:59-179`,
`mission_determinism_test.cpp:336-342`, `save_file_test.cpp:161,441`, `save_file_bounds_test.cpp:203`. (b) must move
to the built pack dir; precedent `tests/CMakeLists.txt:262-264`:
```cmake
    KR_GAME_DATA_DIR="$<TARGET_FILE_DIR:kam_reimagined>/data")
add_dependencies(kr_content_tests kam_reimagined_data)
```

## 2. Spec rows: what the importer emits, with provenance

No pack format exists to reuse; reusable pieces: `core::BinaryWriter/Reader` + `visit()` archives
(`src/core/include/kr/core/archive.hpp:19-35`), zlib (used by `rxx_file.cpp`), the own-texts JSON shape
(`own_texts.hpp:13-18`: `{"<id>": {"eng": "...", "pol": "..."}}`, ids >= 10000 enforced), the neutral runtime structs
(`RxxSprite`, `FntxFont`, `SoundBank`, `HouseDatFile`, `UnitDatFile`, `MapElements`, `TileDefinition`, `Palette`).

Provenance values per ADR-0033 Decision 2: `original` / `remake` / `ours`. Proposed rule (Q4): who authored the
content; a Remake conversion of original content is `original`; unverified is `remake` (conservative: shows as a
publication blocker until proven).

| Row | Emit (under `data/packs/`, proposed) | Runtime reader | Provenance (source) |
|---|---|---|---|
| Tileset | `sprites/tileset.krpk` (RxxSprite records, 1-based ids kept) | new `readSpritePack` | ids 1-256 `original`, 257-597 tiles, masks 4950-4993, anim frames ~5001-6030 `remake` (asset-provenance.md:11-13) |
| Trees | `sprites/trees.krpk` | same | `original` (soft shadows derived, asset-provenance.md:26) |
| Units | `sprites/units.krpk` (+body bounds) | same | `original`; ids >= 10000 not used |
| Houses | `sprites/houses.krpk` | same | `original`; 2051-2079 snow `remake` (asset-provenance.md:25) |
| GUI, GUIMain | `sprites/gui.krpk`, `sprites/guimain.krpk` | same | `remake` until per-id check ("Unverified for every GUI id", asset-provenance.md:25) |
| mapelem/houses/unit.dat | `defines.krpk` entries (visit() of the parsed structs) | new reader; fingerprint hashes pack bytes | `original` (same files in original install, asset-provenance.md:7) |
| tiles.json | `defines.krpk` entry `tiles` (parsed with terrain_kinds.json at import) | same | `remake` (597 kinds, asset-provenance.md:19) |
| pal0.bbm | `defines.krpk` entry `palette` (or own small pack in S1) | same | `original` (asset-provenance.md:7) |
| locales.txt | `texts/locales.json` (own JSON) | new parser | `remake` |
| text.*.libx | `texts/game_texts.json` in own-texts shape, all 30 languages (needs a min-id parameter on `parseOwnTexts`) | `readOwnTexts` | `remake` (ADR-0033 Consequences: texts) |
| fonts (6) | `fonts.krpk` (FntxFont; atlases as separate arrays so FirstOnly skips the rest) | new reader | `remake` (ADR-0033 Consequences: fonts) |
| sounds.dat | `sounds.krpk` (SoundBank, props rates applied) | new reader | `original` (asset-provenance.md:7) |
| speech.eng | copied WAV tree `speech/eng/...` (WAV is a neutral format) | `readWavFile` unchanged | `original` (original has `speech\<unit>\*.snd`, asset-provenance.md:7; conversion unverified) |
| 4 loose WAVs | copied `sounds/...` | unchanged | `remake` (asset-provenance.md:26) |
| Music | copied `music/*.mp2|mp3` | miniaudio unchanged | `remake` until verified (asset-provenance.md:26; original has 15 `.sng`, 24 tracks here) |

Manifest (Q3): one generated `data/packs/manifest.json`, per pack: source path, entry id ranges with provenance;
classification from a hand-kept `assets_src/import/provenance.json` (rules per source file + id-range overrides,
citing asset-provenance.md). Copied files get one manifest row per folder or file.

## 3. Design questions for the owner

- **Q1 Pack format.** Options: (a) generic container `KRPK` = magic + u16 version + u8 kind + zlib of a
  `core::BinaryWriter` stream, each kind a `visit()` (one reader/writer, round-trip testable); (b) per-category
  formats; (c) PNG + JSON (slow start, large). Verbatim copy of Remake files is not an option (ADR-0003: only the
  importer reads Remake formats; ADR-0033: runtime format independent of source). **Recommend (a)**, standard files
  (WAV, MP2/MP3) and JSON for texts copied/converted as-is.
- **Q2 Defines.** Convert `.dat`/`tiles.json` to pack entries (rules fingerprint changes once: current saves show
  "incompatible") vs byte copy (fingerprint kept, but runtime still parses KaM formats). **Recommend convert**; saves
  are the owner's private test saves.
- **Q3 Manifest.** Separate JSON with id ranges, classification table in `assets_src`. **Recommend** as in §2; no
  provenance byte inside packs (runtime does not need it).
- **Q4 Provenance rule.** Content author; unverified = `remake`. **Recommend.**
- **Q5 Semantic names** (ADR-0003 pt 4) deferred: stage 1 keeps Remake's 1-based ids. **Recommend** deferring;
  record it.
- **Q6 Maps/Campaigns** (incl. `images.rxx` read at runtime): not in A1's list. **Recommend** out of stage 1; at most
  folder-level manifest rows (`remake`, asset-provenance.md:26) in S1.
- **Q7** Import all 30 languages (the language menu lists every present `.libx`, `game_ui.cpp:136-140`). **Recommend yes.**

**A short design note is needed before S1** (e.g. `docs/design/runtime-packs.md`, English): container layout, pack
directory, manifest and provenance-table schema, provenance rule, id policy (Q5); and ADR-0003 pt 7 ("Do czasu
importera...") is superseded once S6 lands (one-line ADR-0003 change in that slice's brief). ADR-0003 pt 3 (input
version check) is still unimplemented: optional slice S7.

## 4. Slices

Budgets: sonnet 100k - 40k = 60k, opus 150k - 40k = 110k usable. Estimate ~12 tokens/line read, ~25/line written
(incl. edits). Read = beyond the excerpts above.

| Slice | Scope (one subsystem) | read/write (lines) | ~tokens | Model | Fits |
|---|---|---|---|---|---|
| S1 | Thin path: `data` pack container read/write + round-trip test; `provenance.json` + manifest writer in `asset_import`; importer `--packs` mode; CMake custom command (pattern `src/app/CMakeLists.txt:37-42`); palette only: `world_assembly.cpp:443-449` reads `packDir` (new `loadImportData` parameter); drop `KrPackage.cmake:33` | 700/450 | 30k | opus (new mechanism) | yes |
| S2 | Defines: visit() for HouseDat/UnitDat/MapElements/TileDefinition, `loadSimData(dataDir, packDir)`, `rulesFingerprint` over pack, tests (b) to `KR_GAME_DATA_DIR`; drop `KrPackage.cmake:31-32` | 900/500 | 23k | opus (saves) | yes |
| S3 | Sprites: 6 sprite packs; `startup_assets.cpp:21-57,119-128,177-188`, `game_ui.cpp:50-67`, step captions; drop `KrPackage.cmake:28-30` | 500/250 | 12k | sonnet | yes |
| S4 | Texts + fonts: locales/texts JSON, `parseOwnTexts` min id, font pack; `game_ui.cpp:95-155`, `shell.cpp:525`; drop `KrPackage.cmake:34-38` | 600/350 | 25k | sonnet | yes |
| S5 | Sounds + music: sound-bank pack, copied WAV/music trees with manifest rows; `shell.cpp:288-338`, `application.cpp:74-91`; drop `KrPackage.cmake:39-44` | 400/200 | 10k | sonnet | yes |
| S6 | Remove kam: `resolveKamDir`, `--kam-dir`, `ApplicationOptions::kamDir`, the startup error, `KrPackage.cmake:23-27` block, README/tools docs, ADR-0003 pt 7 line | 300/150 | 8k | sonnet | yes |
| S7 (opt.) | ADR-0003 pt 3: input size/hash list in `assets_src`, importer refuses other versions | 200/150 | 6k | sonnet | yes |

Order: S1 first (end-to-end: importer -> pack -> manifest -> loader -> package without that file; visible as
SET_MAP_COLOR colours in missions that use it). S2 before S3-S5 is not required; S3, S4, S5 are independent and may run
two at a time (build limit). S6 last. Risk to watch in S1/S2: tests passing `KR_ASSETS_DIR` as data dir lose the
palette/defines once they come from packs; route them to the pack dir in the same slice.

## Gaps
- Pack file sizes and load times (Units_a) not measured; zlib level is the implementer's choice, check start time
  against the `startup:` lines (`application.cpp:106-142`).
- Music and GUI-id provenance unverified (asset-provenance.md Gaps).
