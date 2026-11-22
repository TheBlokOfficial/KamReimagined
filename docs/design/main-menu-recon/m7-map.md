pinned to commit 3e1bf63

# M7 code map: radio filter, title and description, list columns on the Single Map page

## 1. Remake behaviour beyond the list (r16397; `docs/research/kam-remake/menu-single-map.md` sections 1-3 hold the rest)

Tags: **O** Observable, **I** Internal.

**Radio group** (`KM_GUIMenuSingleMap.pas:172-182`): bevel at `x=(W+40)/2, y=PAD_VERT+20, half x 70`; label `TX_MENU_MAP_TYPE` (1122 "Map type", outline) at x+5, y=PAD_VERT; `TKMRadioGroup` at x+5, y=PAD_VERT+25, width `half-10`, height 60, font Metal. Items in order: `TX_MENU_SP_MAP_SCENARIO` 1123 "Scenario map", `TX_LOBBY_MAP_BUILD` 569 "Building map", `TX_LOBBY_MAP_FIGHT` 570 "Fighting map", `TX_LOBBY_MAP_SPECIAL` 572 "Special map" (ids `KM_TextIDs.inc:817-820,1323-1324`, English strings checked in `data\text\text.eng.libx` lines 558-561,1072-1073). Default `ItemIndex := 0`; `OnChange := MapTypeChanged`.

**Radio drawing** (`KM_ControlsSwitch.pas:420-451`): per item a small bevel box `CheckSize-4` square (`CheckSize = metal text height of 'x' + 1`, edge 1, back 0.3), the selected item draws a centred letter `x` in white `$FFFFFFFF` (grey `$FF888888` when disabled), caption at `AbsLeft+CheckSize`, row `i * LineHeight`. Not sprites. Row height (`GetLineHeight`, `:361`) not read; unverified, probably height / item count = 15. Selection changes on mouse **up** over an enabled item; clicking the already selected item does nothing (`AllowUncheck` false by default; `:266-297`).

**Filter** (`KM_GUIMenuSingleMap.pas:355-369`): first `IsPlayableForSP` (folder kind SP or `.txt` `PlayableAsSP`). Then: 0 Scenario = SP kind and build mode and not Special; 1 Build = not SP kind and build mode and not Special; 2 Fight = fight mode and not Special (any kind); 3 Special = `.txt` `SetSpecial`. Shipped `Maps\` is SP kind, so on our install every shipped map lands in Scenario or Fight or Special; Building (non-SP kind) is empty until `MapsMP` is shipped.

**Radio change** (`:139-146`, `ResetUI`, `ListUpdate`, `ListRefresh(True)`): clears title, description, dropdowns, Start disabled; refills the list; selects the row whose CRC equals the remembered one for that radio and scrolls it into view; stores the radio index in settings. Selection is remembered per radio (`:446-451`).

**Rows** (`:371-375`): `['', LocCount, Name, MapSizeText(MapSizeX, MapSizeY)]`; `Cells[2].SubTxt = TxtInfo.SmallDescSanitized`; `Cells[0].Pic = rxGui 42` (build) or `28` (fight) (`:345`). Header glyphs rxGui 42 and 31, header texts T287 "Title", T288 "Size" (eng libx 287-288). Size class table is in `menu-single-map.md:24`.

**Sub-text** (`KM_Maps.pas:1272-1285`): the small description (literal, or the translated LIBX text when `SmallDescLIBX` is set), cut at the first `|` (`LeftStr(Result, I)` with `I` the position of `|`, so the `|` itself stays in the string; harmless to display, state in the design that we cut before it). Drawn grey under the title, see `m6-map.md` section 2 (`KM_ControlsList.pas:2011-2024`).

**Title and description** (`:208-215,453-454`): `Panel_Desc` at (PAD_SIDE=40, PAD_VERT=44), width `half`. `Label_Title` at `half div 2, 0`, outline font, centred, caption = map name (the folder name); `Memo_Desc` at (0, 20), `half x 300` (anchored top and bottom, so it grows with the page), font Metal, bevel style menu, `WordWrap := True`. Text = `BigDesc` (`KM_Maps.pas:1012-1033`): for each custom script parameter that the map added `[red label:]|[orange value]||`; then `TxtInfo.BigDescToDisplay` (literal or translated LIBX); then a blank line when Author or Version exist; then `|[$00B0FF]Author:[] name` and `|[$7070FF]Version:[] text` (labels `TX_MAPED_MISSION_AUTHOR` 1148 "Author", `TX_MAPED_MISSION_VERSION` 1427 "Version"; eng libx lines 1098,1374). `|` is a line break; `[$RRGGBB]..[]` is Remake's inline colour markup. Empty selection clears both (`:419-421`).

**`.txt` format** (`KM_Maps.pas:1152-1230`, verified on the install): UTF-8, a keyword line followed by one value line, blank line between, keyword case-insensitive (`SameText`). Keys seen: `SmallDesc`, `BigDesc`, `SmallDescLIBX`, `BigDescLIBX`, `Author`, `Version`, `PlayableAsSP`, `BlockPeacetime`, `BlockTeamSelection`, `BlockColorSelection`, `BlockFullMapPreview`, `DifficultyLevels`, `SetSpecial`, `SetCoop`. Flags have no value line. A literal and a LIBX id for the same description are mutually exclusive (`:1201,1212` setting one resets the other).

**LIBX source and fallback** (`KM_Maps.pas:1154-1164`; `KM_ResTexts.pas:206-216`): the file is `<map dir>\<name>.<code>.libx`, same line format as `text.<code>.libx`; loading order: default locale (eng), then the locale's fallback, then the user locale, each overwriting the previous, so a string missing in the user language shows English. The id is the number on the left of `id:text` lines. The text `|` stays literal and is a line break at display.

**Real examples** (`D:\Gry\KaM Remake Beta r16397\Maps`, the 8 shipped maps):

| Map | `.txt` | `.libx` | `.dat` commands |
|---|---|---|---|
| A Farmers Wish | `SmallDesc` "A mission by Hellracer", `BigDescLIBX 1` | 11 locales incl. eng, id 1 = long text | `SET_MAX_PLAYER`, no tactic |
| Another Day in Hell | `SmallDesc` "A mission by Hellracer", `BigDescLIBX 1` | has eng, id 1 | same |
| A new Beginning | `Author`, `Version`, `SmallDescLIBX 10`, `BigDescLIBX 11`, `PlayableAsSP`, `Block*`, `DifficultyLevels mdEasy1,mdNormal,mdHard1` | eng ids 10 and 11 (11 holds `\|\|` blank line) | same |
| The River, Barbarians | `SmallDesc` only ("A mission by Hellracer" / "Made by Crazy Guy"), no BigDesc | none | same |
| Intermediary, Leather Wars, The Forbidden Land | literal `SmallDesc` and `BigDesc` | none | same |

Also `A new Beginning.Changelog.txt` is a `.txt` that is not the map's `.txt`; `cmake/KrMaps.cmake:29` globs `*.txt` and copies it too (harmless, never read). Greps of the install: `!SET_TACTIC` is in 5 maps (Dark Ravines and Dangerous Hills, Invasion, Race Against the Clock, The Adventurer's Journey, The Contingency), **none of the 8 shipped**. So all 8 are build mode and all land on radio "Scenario map"; Fight and Special radios are empty with the current `maps.json`. (Each map has `!SET_MAX_PLAYER` exactly once: counts in the grep.) Default game language of this project is `pol` (`application.hpp:55`): Polish map libx do not exist, so the chain falls to eng.

## 2. Our code

**Catalogue** (`src/content/include/kr/content/map_catalog.hpp:9-26`, `src/content/src/map_catalog.cpp:27-52`): `MapEntry{name, mapPath}` only; `scan(mapsDir)` lists folders with `<name>.map` and `<name>.dat`, sorts A-Z case-insensitively. Reads no file content. `content` module DEPS `core data sim` (`src/content/CMakeLists.txt:1-3`); menu DEPS `core platform data render ui content` (`src/menu/CMakeLists.txt:2`), so the menu may call `data` readers directly.

**`.dat` reader** (`src/data/include/kr/data/mission_script.hpp:24-71`): `readMission(path)` / `parseMission(bytes)` return `MissionScript{encoded, commands}`, each `MissionCommand{name, params (optional<int32>), text}`; XOR detection included, names without `!`. Nothing yet interprets `SET_MAX_PLAYER` or `SET_TACTIC` (grep `src`: no hit). A list of the commands is enough: LocCount = first `SET_MAX_PLAYER` param 0; fight = any `SET_TACTIC`. Whole file is read and tokenized, up to 16 MiB cap (`kMissionMaxFileBytes`). `.dat` sizes were not measured (unverified); the Remake `.mi` cache exists because the scan was slow for ~300 maps, not for ~100 (`menu-single-map.md:97`).

**`.map` header** (`src/data/include/kr/data/map_file.hpp:99-135`, `src/data/src/map_file.cpp:111-133`): only `readMap`/`parseMap` exist and decode every tile (X*Y records, up to 256x256) plus footer; the header parse is private inside the parser class and not exposed. Size comes out as `verticesX x verticesY` (the same numbers Remake's `MapSizeText` takes, `menu-single-map.md:24`). A catalogue scan of 100 maps through `readMap` reads every tile of each; M7 needs a header-only function, ~25 lines (reads i32, optional Remake revision string and u32, X, Y; `InvalidSize` limit stays).

**`.libx`** (`src/data/include/kr/data/libx_file.hpp:16-52`): `parseLibx(utf8)`, `readLibx(path)` -> `TextLibrary::find(id)`; same `id:text` format as the map `.libx`, `\n` and `\\` handled, `|` untouched. `LocalizedTexts` (`localized_texts.hpp:21-35`) wraps a chain of `TextLibrary` and `text(id)` / `find(id)`, so the map-side chain can be the same class built from `languageChain(locales, code)` (`:17`); the chain order is built only by `loadLocalizedTexts(dataDir, code)`, which hardcodes `text/text.<code>.libx` (`localized_texts.cpp:87-99`), so a per-map loader needs the chain codes passed in (the menu gets `LocalizedTexts` only, not the codes; `shell.cpp:178` passes `m_ui->texts()`). No `.txt` parser exists.

**`ui` widgets** (`widgets.hpp:78-89`): kinds `Panel, Image, Button, Bevel, Label, PercentBar, ImageStack, Frame, TrackBar, ColumnList`. No radio, checkbox or toggle (grep of `src`: only game and house-panel hits unrelated to widgets). Buttons have `down`, labels have `wrap`, `align`, `textColor`, `middle` (`:101-137`), so a title label and a wrapped description label are possible with the existing Label, but Label has no clip nor scroll (the Remake memo is a scrollable control with a bevel, 300 px high; long BigDesc like A new Beginning 11 needs wrapping inside a box and clipping). No inline colour markup (`[$RRGGBB]..[]`) was checked in `text_layout.hpp` (not read; unverified).

**Update outputs** (`widgets.hpp:160-199`): `UiUpdate{captured, clicks, changes, selections, headerClicks, activations}`. `UiHeaderClick{control, column}` exists but nothing in the Single Map page consumes it yet. Radio would need either a new `ControlKind` plus a state in `UiTree` side table like `columnList` (a `UiChange`-like output) or a composite of existing Buttons.

**Column list** (`column_list.hpp:16-85`): `ListColumn{offset, header, glyph, align}`, `ListRow{key, cells (strings)}`; header glyph supported, **cell icons and sub-text are not** (comment at `:24` leaves them to pages), `sortColumn`/`sortDescending` draw the arrow; the owner sorts and refills (`clear()` then `addRow`), selection by key survives refill (`:53-56`), `scrollIntoView`, scroll bar, wheel, keyboard and double-click already done in M6. So M7 needs: per-cell sprite (mode icon, rxGui 42/28) and sub-text (second line, grey) in `ListRow` and in the draw.

**Page** (`single_map_page.cpp:18-60`): list at `kColumnX=337, kListTop=340, width 350`, height down to Start at 650; one column ("Title", TX 287); rows keyed by index into `m_paths`; consumes `selections` and `activations` (Start enabled on first selection); `headerClicks` ignored. `SingleMapPage` ctor takes `(tree, page, texts, catalog)`; `selectedMapPath()` returns the `.map` path. Page uses `addPageDecor`. Escape is handled in `menu.cpp:94-98`.

## 3. M8 needs from the map info (note only)

From the same `.dat` pass: per location `CanBeHuman` (`SET_USER_PLAYER`, `SET_HUMAN_PLAYER`, with `SET_CURR_PLAYER` as the "-1 = current" target), `DefaultHuman`, `CanBeClassicAI`/`CanBeAdvancedAI` (`SET_AI_PLAYER`, `SET_ADVANCED_AI_PLAYER`), flag colour (`SET_MAP_COLOR` palette index / `SET_RGB_COLOR`), alliances (`SET_ALLIANCE`), goals (`ADD_GOAL`, `ADD_LOST_GOAL`) (`KM_MissionScript_Info.pas:67-124`); from `.txt`: `DifficultyLevels`, `Block*`, `SetCoop`. All are in the command list `readMission` already returns, so M7 should keep the parsed commands (or a `MapInfo` with per-location arrays) rather than only the count and mode; goals and alliances are loaded only for the selected map in Remake (`menu-single-map.md:92`).

## 4. Design findings

**Cost**: reading 8 `.dat` files at menu open is cheap; ~100 is probably fine (text, small) but unmeasured. The `.map` must be header-only because `readMap` decodes all tiles. The `.txt` and the `.libx` of the chosen language chain are small text files.

**Slices** (each shows something in game):

| # | Slice | Files | ~Lines | Visible result |
|---|---|---|---|---|
| 1 | `content` map info: `data::readMapSize` (header only, `map_file.hpp/.cpp`, ~25), `content::MapInfo` fields on `MapEntry` (`locCount`, `fightMode`, `sizeX`, `sizeY`) filled by `scan` from `.dat` (`SET_MAX_PLAYER`, `SET_TACTIC`) and the header (`map_catalog.hpp/.cpp`, ~70); size-class text function (`map_size_text`, ~20); test in `tests/content` on a temp dir or `KR_KAM_REMAKE_DIR` | 4 | ~130 | none alone; page adds Size column text and location count in this same slice as 2 cells (use existing string cells) |
| 2 | `ui` column list cell icon and sub-text: `ListRow` gets `std::vector<render::UiSpriteId> icons` and `std::string subText` per row (title column); draw in `column_list` draw code and widgets draw | 3 | ~110 | page columns: mode icon, count, title with grey sub-text, size; header sort via `headerClicks` (page sorts, per `menu-single-map.md:63`) |
| 3 | `content`/`data` `.txt` reader and map libx: `MapTextInfo{smallDesc, bigDesc, author, version, special, playableAsSp}` (`.txt` keyword/value parser, LIBX id resolved through the language chain), filled in `scan` | 3-4 | ~150 | sub-text under the title (needs slice 2) |
| 4 | `ui` radio: new `ControlKind::Radio` with state in the tree side table, output `UiChange`-like `UiRadioChange`, draw bevel box with `x` and caption (Metal) | 3 | ~120 | radio group above the list, page filters by type |
| 5 | page adoption: `single_map_page.cpp` radio (4 items), filter by mode and special, title label and description label (word-wrap, in a bevel box), selection fills them; remembers nothing | 2 | ~130 | whole M7 screen |

Order: 1 (with Size and count cells), 2, 3, 5 partially (title and description), 4 plus radio filter last. Slices 4 and 5 can swap; a radio with empty Building, Fight and Special lists (see section 1) shows nothing until more maps ship.

**Open decisions** (recommendations):
1. **Map set**: shipped 8 maps are all build mode, `Maps\` kind, none Fight or Special; adding Fight maps (e.g. Dark Ravines and Dangerous Hills, Invasion; `.dat` contains `!SET_TACTIC`) to `maps.json` makes the radio testable. Player-visible: yes but only content. Recommend adding 2 fight maps in slice 5. (Orchestrator/user to confirm; not a deviation from Remake.)
2. **Building map radio**: SP-kind folder only (`Maps`), so "Building map" stays empty on our install while Remake shows MP maps. Recommend keeping all four radios as Remake does; empty list is an acceptable result.
3. **Description box**: Remake uses a scrollable memo with colour markup, author and version lines. Recommend a wrapped Label first with the author and version lines in plain text (no colour markup, no scroll); player-visible difference from Remake only for very long texts (cut at the box) and missing orange/red tinting. Add a scrollable memo only if a shipped map overflows. Mark as a deviation proposal if accepted.
4. **Remembering selection and radio between visits** (settings file) is a separate feature; not M7. Recommend skipping until settings exist; difference from Remake: the radio resets to Scenario at each entry.
5. **Language chain for map libx**: the menu holds `LocalizedTexts`, not the codes. Recommend `MapCatalog::scan(mapsDir, chain)` taking `std::span<const std::string>` codes from the game (`languageChain` result), so `content` stays free of locales.txt.
6. **Scan cost**: read `.dat` fully, `.map` header only; no `.mi` cache. Recommend, and measure with the real 48-map `Maps` folder in a `[slow]`-free smoke test in slice 1.
7. **Sub-text cut**: cut before the first `|` (Remake keeps the `|`, which would draw a stray char in our font if not handled). Our output equals Remake's visible text except for that char (not verified how Remake draws it).
