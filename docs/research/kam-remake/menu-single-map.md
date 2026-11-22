# Remake single-player map list screen (r16397)

Sources (ref copy `D:\Projekty\kam_remake_ref`): GUI `src/gui/pages_menu/KM_GUIMenuSingleMap.pas` (**G**), map info `src/mission/KM_Maps.pas` (**M**), `.dat` info parser `src/mission/KM_MissionScript_Info.pas` (**P**), list control `src/controls/KM_ControlsList.pas` (**L**), ids `KM_TextIDs.inc` (**T**). Changelog top (after r16397, `Changelog.txt:17-21`): nothing touches this screen. Tags: **O** Observable, **I** Internal. Coordinates are in menu-panel pixels (panel = whole menu area, `PAD_VERT`=44, `PAD_SIDE`=40, `half`=(W-40)/2-40, G:109-110,155-158).

## 1. Layout

Two halves: left = description panel, right = map-type radio + list. Bottom-left = Back/Start.

**Right half** (x = (W+40)/2, width `half`)

| Element | Pos / size | Content | Src |
|---|---|---|---|
| O Map-type label | y=44, outline font | T1122 "Map type" | G:174 |
| O Radio group (metal font) | y=69, h=60, in bevel y=64 h=70 | 4 items: T1123 "Scenario map", T569 "Building map", T570 "Fighting map", T572 "Special map" | G:172-182 |
| O Column list | y=44+60+35=139, h=H-88-60-15, fntMetal, row h=40, header h=40, lines on | see columns | G:184-200 |

List columns (offsets x: 0 / 50 / 100 / 380; G:192):

| # | Header | Cell | Align |
|---|---|---|---|
| 0 | glyph rxGui 42 | O mission-mode icon: build = rxGui 42, fight = rxGui 28 (G:345,373) | - |
| 1 | glyph rxGui 31 | O `LocCount` (all locations in .dat, not human-only) | centre |
| 2 | T287 "Title" | O map name (= folder/file name), plus a grey hint line = first line of small description (text up to first `|`, M:1272-1285; shown as sub-text/hint, G:372) | left, metal font, hint grey |
| 3 | T288 "Size" | O size class text XS/S/M/L/XL/XXL (`'???'` if >320x320 or 0), by area X*Y: <=48^2 XS, <=80^2 S, <=128^2 M, <=176^2 L, <=224^2 XL, <=320^2 XXL (`KM_CommonUtils.pas:213,589-600`) | centre |

- O Search column = 2: typing letters jumps to a matching name (G:198). Keys on list: Up/Down/Home/End/PgUp/PgDn move selection and scroll; Enter = click + double-click (L:524-609). Mouse wheel scrolls (L:1872).
- O Rows added only if map passes the filter of the selected radio (see 3.3).

**Left half** (`Panel_Desc`, x=40, y=44, width `half`, G:208)

| Element | Pos / size | Content / rule | Src |
|---|---|---|---|
| O Title | centre, y=0, outline | map name; empty if nothing selected | G:212,453 |
| O Description memo | 0,20, `half` x 300, word-wrap, metal | big description (see 3.2), prefixed by script custom params, suffixed by Author / Version lines (labels from `TX_MAPED_MISSION_AUTHOR` / `TX_MAPED_MISSION_VERSION`, ids not looked up) | G:213; M:1012-1033 |
| O Minimap | 4,332, 191x191, sepia, hidden until a map is selected | see 3.4; clicking a start-location marker selects that location (G:837-844) | G:218-220 |
| O "Start location" label | x=205,y=330 | T530 | G:226 |
| O Location dropdown | 205,350, 150x20, hint T300 "Location" | items "Location N" (T561, N = index+1) for each loc with `CanBeHuman`; preselects `DefaultHuman`; disabled when <=1 item; minimap markers shown only when >1 item | G:227,458-462,504,531-532 |
| O "Color" label + dropdown | x=`half`-80, y=330/350, 80x20 | list: [0] map author's colour of the chosen loc (flag icon), [1] black separator (unselectable: selection bounces to 2 going down, 0 going up), then the MP palette (`MP_PLAYER_COLORS`) minus colours closer than 0.15 to AI-only locations' colours; keeps previous index across maps; disabled if `BlockColorSelection` or only 1 entry | G:231-238,506-527,640-651; Defaults:418 |
| O Difficulty label + dropdown | 205,385 / 205,405, 150x20; hidden unless map has >=2 levels in `.txt` | items: T1174-1176/1358-1361 (Very easy, Easier, Easy, Normal, Hard, Harder, Very hard) from `.txt`; default Normal, else first | G:241-247,464-483; MapTypes:72-83 |
| O AI type label + dropdown | 205,435 / 205,455, width `half`-205; hidden unless some AI loc other than the default human allows both AI kinds | items T1181 "Classic AI", T1180 "Advanced AI"; default Advanced (index 1); label T1220 | G:249-255,485-500; M:996-1009 |
| O Readme button | 205, y=498, h=25, T825 "View Readme PDF"; only if a localized `<name>.pdf` exists | opens PDF | G:257-260,550-554; M:907-914 |
| O Win goals row | bevel y=530 h=30, label T289 "Win condition:" at 4,538; icons at x=200+35*i, max 7 | per goal: icon by condition (pic ids G:657-666), flag-tinted in chosen colour, number = target player+1, small status icon rxGui 371; hover hint = goal description text | G:263-295,703-717 |
| O Defeat goals row | bevel y=560, T290 "Defeat condition:", same layout, status icon rxGui 44 | G:265-295,718-731 |
| O Allies row | bevel y=590 h=20, T291 "Allies:", flags at x=200+22*i | other locations allied to the chosen loc, flags in their map colours; flags past panel width hidden | G:298-309,733-757 |
| O Enemies row | bevel y=610 h=20, T292 "Enemies:" | same for enemies | G:300-309 |

**Bottom**: Back at (40, H-74) and Start at (40+6+bw, H-74), each `bw`=(half-6)/2 wide, 30 high (G:311-319): T232 "Back to Menu", T231 "Start Map". Anchors keep them bottom-left (G:314,318).

- O Goals / alliances shown are those of the **currently chosen location**; changing the location dropdown, colour or clicking a minimap marker refreshes goals, alliances, minimap colouring (G:655-764).
- O Default goals: for a map with `PlayableAsSP` (non-special, non-coop) that has no explicit goals, the screen adds "all enemy troops (fight) / all buildings (build)" victory goals vs every other loc and a survive goal for self (M:656-670).

## 2. Controls and memory

| Item | Behaviour | Src |
|---|---|---|
| O Start enabled | only when a row is selected, map `IsValid` (LocCount>0, .dat and .map exist) and the chosen location is valid (`fSingleLoc <> -1`; otherwise minimap hidden and Start stays disabled). Disabled while nothing is selected and after switching radio | G:437,534,617,673-689,763; M:801-806 |
| O Start | passes (.dat path, map name, location index, flag colour, difficulty or "none", AI type or "none") to the game starter; stops the background scan first | G:767-803 |
| O Double-click on a row | same as Start (ignored if Start disabled) | G:206,773 |
| O Enter in list | same as double-click | L:585-592 |
| O Up/Down/Home/End/PgUp/PgDn | move selection in list | L:572-606 |
| O Esc | same as Back (menu-wide `OnEscKeyDown`) | G:121; InterfaceDefaults:682-690 |
| O Back | back to the single-player menu page, stops scan | G:867-873 |
| O Sort | click header: col 0 mode, 1 locs, 2 name, 3 size. Default order on open = by name, A-Z. First click on a column gives its ascending visible order (build before fight, few to many, A-Z, small to large); clicking the same column again reverses. List re-sorts and jumps to the selected row. No sort arrow code seen in G | G:806-834; M:1630-1664 (inferred: enum names `Desc/Asc` are inverted vs visible order, merge swaps when Compare true) |
| O Remembered between visits (settings file, `<MenuSP Type=.. ScenarioMapCRC=..>`) | radio index (`MenuMapSPType`, default 0), and per radio a selected-map CRC (scenario/mission/tactic/special). On open the radio is restored, the list refills during the scan, the row with that CRC is selected and scrolled into view | G:145,447-451,566-578,847-864; Settings:119-131,532-533,722-723 |
| O Not remembered | sort column, location, colour, difficulty, AI type (reset per map; colour index kept only while the screen lives) | G:509-527 (sort object lives with the page, so sort survives re-entry within one run; I) |
| O Map selected on open when none stored | none selected, Start disabled, description empty | G:416-438 |
| O Scan progress | list fills live while the background scan runs; each added map re-sorts and refreshes the list without jumping, jump to selection when scan completes | G:323-340; M:1761-1780 |

CRC used as selection key = `.dat CRC xor .map CRC` (Adler32; M:439).

## 3. Map discovery and metadata

### 3.1 Where maps come from

| Item | Rule | Src |
|---|---|---|
| O Folders scanned | `Maps` (kind SP), `MapsMP` (kind MP), `MapsDL` (downloaded); all three are scanned by this screen. Install has `Maps\<name>\` (about 15 SP maps) and `MapsMP\<name>\` (about 290) (verified by directory listing of `D:\Gry\KaM Remake Beta r16397`) | G:123; Defaults:544-546; MapTypes:97 |
| O Listed when | `<folder>\<name>\<name>.dat` AND `<name>.map` both exist (folder name = file base name). No other file is required | M:1928-1934 |
| O Campaign missions | not in this list (campaign folders scanned only by a different helper) | M:1866-1875 |
| O List filter | map must be `IsPlayableForSP` = folder kind SP, or `.txt` has `PlayableAsSP`. Then by radio: 0 Scenario = kind SP + build mode + not Special; 1 Build = kind not SP + build mode + not Special; 2 Fight = fight mode + not Special (any kind); 3 Special = `.txt` `SetSpecial` (any kind). Human count not used to filter | G:358-369; M:862-865 |
| I Scan | worker thread, one `TKMMapInfo` per folder; a failing map is logged and skipped | M:1915-1951 |

### 3.2 Fields and their files

| Field | Source file | Rule | Src |
|---|---|---|---|
| O/I Location count | `.dat` | `!SET_MAX_PLAYER n` | P:70 |
| O/I Mission mode | `.dat` | build by default; `!SET_TACTIC` present = fight | P:72; M:679 |
| O/I Human-playable locs | `.dat` | `!SET_USER_PLAYER` (index, or -1 = current player), `!SET_HUMAN_PLAYER` (also becomes the default human) | P:76-85 |
| O/I AI-allowed locs | `.dat` | `!SET_AI_PLAYER` (classic), `!SET_ADVANCED_AI_PLAYER` | P:87-95 |
| O Default human loc | `.dat` | last `!SET_HUMAN_PLAYER` (default 0) | P:78 |
| O Goals, alliances, colours | `.dat`, loaded only when the map is selected ("extra" pass) | `!ADD_GOAL`/`!ADD_LOST_GOAL` (type, status, player; time goals have player -1 and are skipped in the win row), `!SET_ALLIANCE` (default: enemies, self allied), `!SET_MAP_COLOR` (palette index) / `!SET_RGB_COLOR` (default colours otherwise) | P:97-122; M:624-672,675-698 |
| O Map size | `.map` | header X,Y read by the map-header reader | P:128-146 |
| O Small / big description, author, version, flags `SetCoop`, `SetSpecial`, `PlayableAsSP`, `RMG`, `BlockTeamSelection`, `BlockColorSelection`, `BlockPeacetime`, `BlockFullMapPreview`, `DifficultyLevels` | `<name>.txt` (UTF-8, line-based: keyword line followed by value line, case-insensitive) | `SmallDesc`/`BigDesc` literal text; or `SmallDescLIBX`/`BigDescLIBX` id, resolved from `<name>.<locale>.libx`. A literal text and a LIBX id are mutually exclusive. Line breaks in text are `|`. `DifficultyLevels` = comma list of enum names; "no levels" if 0 or 1 given | M:1152-1269,1387-1397 |
| O Name | folder name | no title field in files | M:363-365 |
| O Readme | `<name>.<locale>.pdf` via localized lookup | M:907-914 |
| I Cache | `<name>.mi` (binary): CRCs, version, size, mode, loc count, CanBeHuman, txt info. Reused only if game revision and `.dat` CRC match; otherwise rebuilt and rewritten (the screen needs write access to map folders) | M:385-461,702-780 |
| I Not cached | goals, alliances, colours (re-parsed per selection) | M:750-752 |

Facts only for this screen: `.txt` flags `IsCoop` also lock team, peacetime and full preview (M:1222-1228); fight maps force `BlockPeacetime` (M:647).

### 3.3 Minimap preview

- O Drawn from the mission itself, not a stored image: `KM_MinimapMission` parses the `.dat` + `.map` through a preview parser each time the location or colour changes (G:698-700; Minimap:50-64).
- O Sepia ("old paper") rendering, size 191x191 (G:124,218). Tile colour = tileset main colour with height shading (±64 from slope; Minimap:85-91). Tiles owned by a hand (houses, roads, units' area) use that hand's colour. Unrevealed tiles are dark ($E0000000); only the area revealed for the chosen location is shown (G:698 passes the chosen loc as reveal-for).
- O Start-location markers appear for locations that can be human, only when there is more than one (G:532; Minimap:62).

## Notes for design (I)

- Name and numbers all come from `.dat` / `.map` / `.txt` (+ `.libx`); `.mi` is only a cache and can be skipped.
- Build/fight, count, human-playable and goals all come from `.dat` commands; size from `.map`.
- Not verified: English strings of T-ids beyond the comments in `KM_TextIDs.inc`; `data/text` libx files were not read (binary-like). Sort-arrow rendering and exact list column widths at runtime were not checked.
