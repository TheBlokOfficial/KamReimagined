# F2 handover: entities in the own map format

Delete this file when F2 is finished.

## State

Code is written and `kr_content_tests` builds without warnings. `[kr_map]`: 1 of 5 cases passes, and it is
"installed maps read back as imported" (every installed mission, unchanged round trip). The other 4 stop at one
cause: `houseType()` in `tests/content/kr_map_test.cpp` asks for a house key that `assets_src/houses/houses.json` does
not have (`storehouse` or `mill`).

## Steps left

1. Use the real house keys in the test, both in `addContent` and in the `edit(...)` strings of the broken-file cases
   (and in the example of `docs/design/map-format.md` if `storehouse` is the wrong one). Those cases have never run:
   expect some `edit` strings or error codes to need a fix after comparing with the written JSON.
2. `tools/kr.ps1 format`; `tools/check.ps1 -Target kr_content_tests -Filter "map|installed"`, then the content suite.
3. Data tests: `tools/check.ps1 -Target kr_data_tests` with a filter for json and deflate. `JsonLayout::Compact` and
   `InflateResult::inputUsed` changed there and have no data test of their own yet (the compact output is exercised
   by the map tests only).
4. Commit.

The full build fails in `src/game/src/editor_screen.cpp:78` independently of this slice.

## API as built (module content)

- `KrMapRules{tiles, houses, units, wares, fieldStages, playerColors}`.
- `MapDocument{OriginalMap map; MapMeta meta;}`; `MapMeta{title, description, author, playableAsSp, special, coop,
  blockTeams, blockColors, blockFullMapPreview, locations, defaultHuman}`;
  `MapLocationSetup{human, classicAi, advancedAi}`.
- `readKrMap`, `validateMap`, `writeKrMap` keep their signatures. New files `src/content/src/kr_map_json.{hpp,cpp}`.

## Differences from the design

- `MapMeta` holds its own `MapLocationSetup`, not `MapLocations`: colour and alliances already are in `OriginalMap`,
  and two copies could disagree.
- `KrMapRules` also has `fieldStages` (stage range) and `playerColors` (colour of players without a location).
- Only house, unit, group, camera and AI owners are bounded by the location count; alliance, lock, goal and clear-up
  player numbers by `kMaxPlayers`, as a mission script may name any.
- A group entry also carries `condition` and `walkDir`; one march order per group, orders listed by group.
- Also refused: two units on one tile, a field under a house.
- `JsonLayout::Compact` is per container, so each entry is one line and diffs stay readable.
- Bytes after a layer's zlib stream are rejected.

## For F3a

- Document from `readKrMap`: `map.defaultGoals` is `None` (the game sets it from `meta`, as `assembleMatch` does from
  the `.txt`), `map.fightMode` is the stored fight flag, `map.events` is empty.
- `map.playerColors` is complete: stored colours, `rules.playerColors` elsewhere. Alliances are only the listed ones.
- There is no summary reader yet: `MapCatalog::scan` needs size, locations and texts without reading the layers.
- `MapInfoFile`/`MapTextInfo` have `smallDesc` and `bigDesc`; the format has one `description`.
