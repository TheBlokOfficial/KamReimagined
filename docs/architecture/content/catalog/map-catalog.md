# Map catalogue

Part of the [content architecture](../README.md). Code: `map_catalog.hpp/.cpp`, `map_locations.hpp/.cpp`; readers
`data::readMapInfo`, `data::readMapSize`, `data::readMission`, `data::loadMapTexts`. The single-map page that shows the
catalogue is D7 (menu and UI screens).

## State

`MapCatalog::scan(mapsDir, languageChain)` returns an immutable vector of `MapEntry`:

| Field | Source |
|---|---|
| `name`, `mapPath` | the folder name; `<mapsDir>/<name>/<name>.map` |
| `locCount` | first `SET_MAX_PLAYER` of the `.dat` (all locations, not only human ones) |
| `fightMode` | any `SET_TACTIC` in the `.dat` |
| `sizeX`, `sizeY` | vertices from the `.map` header only (`readMapSize`) |
| `texts` (`MapTextInfo`) | the `.txt`: small and big description with LIBX ids resolved, author, version, `playableAsSp`, `special`, `blockColorSelection` |
| `locations` (`MapLocations`) | per location from the `.dat` command list |

`LocationInfo` holds `canBeHuman`, `canBeClassicAI`, `canBeAdvancedAI` and a `LocationColor`: `Default` (no command),
`Palette` (`SET_MAP_COLOR`, raw index kept) or `Rgb` (`SET_RGB_COLOR`, resolved). `MapLocations` also holds
`defaultHuman` and the `allied[from][to]` matrix.

## Mechanisms

- **Which maps ship** is decided at build time by `maps.json` and `kr_copy_maps`, which only CMake reads
  ([data-files.md](../data-files.md)). Nothing is committed from the installation.
- **Scan.** Every subdirectory of `mapsDir` that holds a regular `<name>.map` and `<name>.dat` is read; it is listed
  only when the `.dat` parses and the `.map` header reads. Other entries are skipped silently. A missing or unreadable
  directory gives an empty catalogue.
- **Order.** A-Z by name, ASCII case-insensitive, ties by exact name, so the order is the same on every machine and
  never depends on directory iteration order.
- **Texts.** A description with a LIBX id is looked up in `<name>.<code>.libx` along `languageChain` (chosen language
  first, English last); the first file holding the id wins, else the literal text of the `.txt` is used. A missing `.txt`
  gives all-empty `texts` and `playableAsSp = false`, so the map stays listed.
- **`mapSubText`** cuts a small description at the first `|` (Remake's line break); it is the grey line under the
  title.
- **`mapSizeText`** maps `sizeX * sizeY` to XS, S, M, L, XL, XXL by comparing with the squares of 48, 80, 128, 176,
  224 and 320; larger or empty gives `???`.
- **`readMapLocations`** walks the command list like Remake's map-info pass. `SET_CURR_PLAYER` selects the target of
  per-player commands (`SET_ALLIANCE`, `SET_MAP_COLOR`, `SET_RGB_COLOR`); `SET_USER_PLAYER`, `SET_AI_PLAYER` and
  `SET_ADVANCED_AI_PLAYER` take a location or -1 for the current one; `SET_HUMAN_PLAYER` takes its parameter
  literally (-1 is not special) and sets `defaultHuman`. Commands naming a location outside `0..locCount-1` are
  ignored. `SET_RGB_COLOR` is decoded as BBGGRR. Alliance is true only after `SET_ALLIANCE to 1`; every other pair is an
  enemy; a location is never allied to itself.
- **`colorsAwayFrom(palette, fixed)`** keeps the palette colours not closer than 0.15 (Euclidean over RGB scaled to
  0..1, integer arithmetic) to any fixed colour, in palette order. Its intended use is hiding colours that clash with
  the flags of AI-only locations in the Color choice.

## Invariants

- Scan is deterministic for equal directory contents; it does not load the palette (palette indices stay raw) and
  does not parse objects, units or the full `.map`.
- `locations.locations.size() == locCount` and `allied` is `locCount x locCount`; a `locCount` of zero gives empty
  vectors.
- `fightMode` here and the flag in [match-assembly.md](../assembly/match-assembly.md) use the same rule (`SET_TACTIC`).
  The request carries the catalogue's value, and the match ORs it with its own scan of the `.dat`.

## Deviations from Remake

- The list is the `maps.json` subset copied at build time, not Remake's whole `Maps` folder (provenance:
  [asset-provenance.md](../../../research/kam-remake/asset-provenance.md)). No number in `deviations.md` covers it.
- Size classes, the colour distance and the location commands are Remake's; no deviation.

## Gaps

- No parse-error report: a broken map folder disappears without a log line.
- `locCount` of the first `SET_MAX_PLAYER` only; a later one is ignored.
- The catalogue is a one-time scan at startup (`shell.cpp`); added maps need a restart.
- Own map format does not exist; the catalogue lists `.map` plus `.dat` ([README](../README.md)).

## Tests

`tests/content/map_catalog_test.cpp`: complete folders sorted by name and others skipped; location count, fight mode
and size, unreadable folders skipped; `readMapSize` equals the full read on a real map; LIBX descriptions along the
language chain; texts of the installed first map; `mapSizeText` classes; missing directory is empty.
`tests/content/map_locations_test.cpp`: `SET_CURR_PLAYER` and defaults, `colorsAwayFrom`, `SET_RGB_COLOR` order, every
shipped map's locations. No dedicated test for `mapSubText` or the `maps.json` copy step.
