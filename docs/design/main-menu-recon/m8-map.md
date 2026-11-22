pinned to commit 4b8fd5e

# M8 code map: dropdown control, Start location and Color dropdowns, allies/enemies on the Single Map page

Tags: **O** Observable, **I** Internal. Layout rows (Start location, Color, AI type, Allies, Enemies) are in `docs/research/kam-remake/menu-single-map.md:37-38,44-45`; `.dat` needs are in `m7-map.md` section 3. Not repeated here. Remake refs are in `D:\Projekty\kam_remake_ref` (**R**).

## 1. Remake behaviour beyond the research

**Dropdown control** (`R src/controls/KM_ControlsDrop.pas`; `TKMDropList` = text items, `TKMDropColumns` = rows with icon/colour cells)

| Tag | Finding | Src |
|---|---|---|
| O | Closed box = bevel (`WriteBevel`) of the given w x h (20 high on this page); at its right end a square button `h x h` with rxGui sprite **590** (arrow), style bsMenu; sprite 591 only when `aAutoClose=False` (not used here) | Drop:175,234-237,344-348 |
| O | Closed caption: `TKMDropList` draws the selected item (or the default caption, T300 "Location", when nothing selected) at `AbsLeft+4, AbsTop+4`, width `Width-8`, given font (Metal for Location); white, grey `icGray2` when disabled | Drop:594; 356-376; 433-440 |
| O | `TKMDropColumns` (Color) draws the selected row's cells via `DoPaintLine` in the box minus the button, so the closed box shows the flag colour swatch | Drop:786-789; Single:232-238 |
| O | Open: click on box or button toggles; the list is a `TKMListBox` placed directly under the box (`AbsTop+Height`), right-aligned to the box (`Left = AbsLeft+Width-DropWidth`), width = `DropWidth` (= box width), `BackAlpha 0.85` | Drop:372-376,500-513; List:639 |
| O | Open height = `min(DropCount=10, count) * ItemHeight(20)` (+ separators); a scroll bar only when rows exceed 10 (`AutoHideScrollBar`) | Drop:171,365-367,504; List:640,860-863 |
| O | Opens with the selected item visible: previous scroll position if the item is in it, else item at top | Drop:384-391 |
| O | Row look: selection = filled rect `$88888888` + white outline (focused) or `$66666666` + light-grey outline (unfocused); text at the row, Metal; row under the pointer is selected **on press and on drag** (`MouseDown` calls `MouseMove`, left held changes `ItemIndex` and fires OnChange), the box caption follows at once | List:951-1007,1040-1056; Defaults:1052-1055 |
| O | Close: a full-screen transparent `TKMShape` (child of the master parent) appears under the open list; a click on it closes without change. Selecting then releasing on a row (OnClick of the list) closes. Esc closes (`ListKeyDown`). Hiding or disabling the box closes it | Drop:180-182,217-218,246-261,283-286,336-341 |
| O | Keyboard on the open list (focusable): Up/Down/Home/End/PgUp/PgDn move the selection and scroll, fire OnChange per move; Enter = OnClick = close | List:524-609,646 |
| O | Disabled: button disabled, caption grey, list cannot open; clicking does nothing. Wheel over the open list scrolls it | Drop:283-287,477-483; List:1016-1026 |
| O | An empty list never opens (`Count < 1`) | Drop:217,382 |
| I | `OnChange` fires on every selection move while open, not only on close; page reads index in `OptionsChange` | Drop:264-268; Single:229 |
| I | The list sits in the master parent so it paints over everything; z-order = creation order | Drop:365,607 |

**Location dropdown** (`R src/gui/pages_menu/KM_GUIMenuSingleMap.pas`, **G**; `KM_Maps.pas` **M**)

| Tag | Finding | Src |
|---|---|---|
| O | Box (205,350) 150x20, Metal; label T530 "Start location" above at (205,330), Metal | G:226-228 |
| O | Items "Location N" (T561 `Location %d`, N = index+1, eng libx line 550) for every loc with `CanBeHuman`, tag = loc index; the default (last `SET_HUMAN_PLAYER`, else 0) is preselected; enabled only with more than 1 item; minimap markers likewise | G:458-462,504,531-532; M:593-596 |
| O | Change (dropdown, or minimap marker click) refreshes: default colour entry, goals, allies, enemies, minimap | G:557-562,621-628,655-764,841 |
| O | Cleared and refilled on every map selection; empty and Start disabled after a radio change | G:419-430,585-595 |

**Color dropdown**

| Tag | Finding | Src |
|---|---|---|
| O | Box (`half`-80, 350) 80x20, label T532 "Color" at (`half`-80, 330); closed look = swatch of the chosen colour (rxGuiMain sprite **30** tinted by the row colour; first row uses sprite **31** only as its initial placeholder) | G:231-238,514-525 |
| O | Rows: [0] map author's colour for the chosen loc, [1] black separator (rxGuiMain 0, colour `$FF000000`), [2..] palette colours; the list is 20 px per row, so 28 rows -> opens 10 rows high with a scroll bar | G:512-526; Drop:171 |
| O | Separator not selectable: index 1 bounces to 2 going down, to 0 going up | G:640-648 |
| O | Palette entries within colour distance 0.15 of any AI-only loc's colour are dropped; the previous row index is kept across maps (`lastColor`, starting 0) | G:517-527; Defaults:418; M:573-590 |
| O | Row 0 colour tracks the chosen loc; when row 0 is selected the used colour follows the loc | G:693-695 |
| O | Disabled if `BlockColorSelection` (.txt) or only 1 row | G:533 |

**Flag colour sources**: `MP_PLAYER_COLORS` has 26 entries (`R Defaults:871-899`, Delphi `$AABBGGRR`, e.g. `$FF0000EB` = red 0xEB; Red, Orange, Gold, Lauenburg yellow, Lime, Light green, Neon green, Bright green, Dark green, Teal, Sky blue, Light violet blue, Medium blue, Dark blue, Violet, Purple, Pink, Magenta, Dark pink, Maroon, Light brown, Brown, Tan, White, Grey, Black). `DEFAULT_PLAYERS_COLORS` starts with the same list (`Defaults:913-929`). `.dat` `SET_MAP_COLOR n` = default palette `Color32(n)` (the minimap colour of pal0 index n), `SET_RGB_COLOR` = value or `$FF000000` (`R MissionScript_Info:117-122`), default when absent: `DEFAULT_PLAYERS_COLORS[loc]` (`M:684`). **I**: for the match, our `.dat` import already applies the same two commands (`src/content/src/mission_terrain.cpp:192-199,452-478`).

**Allies/Enemies** (O): labels T291 "Allies:" / T292 "Enemies:" (eng libx 290-291) at x=4, y=594 / 614, Metal, each in a bevel `half x 20` at y=590 / 610; flags are `TKMImage` rxGuiMain sprite **81**, `FlagColor` = that loc's map colour, at `x = 200 + i*22` (`FLAG_W=22`), y=593 / 613, size 50x20; flags whose right edge passes the panel half are hidden. Order = loc index ascending, skipping the chosen loc. Alliance values default to enemy, self allied; `SET_ALLIANCE` P[1]=1 = ally (`R MissionScript_Info:111-115`). The list covers **all** locs 0..LocCount-1, human or AI (`G:733-748`). G:298-309,733-757.

Unverified: sprite sizes of rxGuiMain 0/30/31/81 (binary); how a disabled `TKMDropColumns` dims its swatch (`FadeImageWhenDisabled := False` is set so it does not, `G:236`); the colour distance function (`IsColorCloseToColors`) body.

## 2. Our code

**`ui` widgets** (`src/ui/include/kr/ui/widgets.hpp`)

| Fact | Src |
|---|---|
| Kinds: `Panel, Image, Button, Bevel, Label, PercentBar, ImageStack, Frame, TrackBar, ColumnList, Radio` (radio done in M7: `RadioState{items, selected}` in `m_radios`, output `UiRadioChange`, draw in `drawRadio`) | `:78-90,192-195,209-213,333` |
| Draw order = depth-first, children in creation order (`rebuildOrder`); hit test walks `m_order` backwards, so the **last-created control wins**. A popup list is therefore possible by creating it last as a child of the page, no separate overlay layer exists | `widgets.hpp:232-233,331`; `widgets.cpp:129-149,272-273` |
| `visible` hides a control and its subtree; nothing "modal" or full-screen click catcher exists. Press/release model: click = release on the control the press began on (`m_pressed`); ColumnList handles press and drag itself (`pointColumnList`) | `widgets.cpp:377-424` |
| `setKeyList(id)` routes keys to one ColumnList only; there is no focus concept and no Esc routing in the tree (Esc is in `menu.cpp:94-98`, page level) | `widgets.hpp:285-287` |
| Image has `teamColor` (flag tint) and `sprite`; `guiMain(n)` gives rxGuiMain sprites (30, 31, 81, 0, 590 is rxGui so `gui(590)`) | `widgets.hpp:126,224-230`; `widgets.cpp:470,530` |
| No dropdown, no coloured swatch control, no disabled look flag besides `enabled` | grep of `src/ui` |
| Label text drawn via `drawText` with font, align, clip width; `textColor` per control (grey disabled: use `0xFF...` grey explicitly) | `widgets.hpp:132-138` |

A dropdown fits as a composite plus one state table like Radio: a **Dropdown** `ControlKind` (box = closed bevel + caption/swatch + arrow button, state `items, selected, open, topRow` in `UiTree::m_dropdowns`), whose open list is drawn by the tree after all controls (top layer) and hit-tested before the rest while open; this gives click-outside-closes, wheel, keys and one output `UiDropdownChange` without page code. The alternative (page builds a ColumnList child created last and toggles `visible`) reuses `ColumnListState` (rows, selection by key, scroll bar, keys, wheel, no header) but needs per-row colour swatch cells, a click-outside catcher and its own key routing; with `ColumnListState::showHeader=false`, `rowHeight=20` the list looks as in Remake.

**Page** (`src/menu/src/single_map_page.cpp`; `single_map_page.hpp:20-51`): M7 is merged: radio + filter, title/description labels, columns with mode icon, count, title with sub-text, size, header sort. Layout constants `kHalf`, `kPadSide=40`, `kPadVert=44` (`:11-34`). Left half has the description bevel at `y=kPadVert+20`, height 300 (`:80-83`), so the left column is free from y~364. Remake's minimap (4,332 191x191) and the dropdown row at y=330/350 (relative to `Panel_Desc` at y=44, so page y=374/394) overlap this: M9 (minimap) is not in the code; dropdowns at `descL = Minimap.Right+10 = 205` presume the minimap exists. **I**: descriptions of Remake coordinates are relative to `Panel_Desc` (page y = y+44).
`MapEntry` has `name, mapPath, locCount, fightMode, sizeX, sizeY, texts` only (`src/content/include/kr/content/map_catalog.hpp:24-32`); `scan` fills them from the `.dat` command list (`SET_MAX_PLAYER` at `map_catalog.cpp:127`).

**Missing per location (all in the `.dat` command list `data::readMission` returns, `src/data/include/kr/data/mission_script.hpp:24-71`, `MissionCommand{name, params, text}`)**: `canBeHuman[loc]` (`SET_USER_PLAYER` with -1 = current, `SET_HUMAN_PLAYER`), `defaultHuman`, `canBeClassicAI/AdvancedAI` (not needed for M8 unless the AI dropdown is included), `flagColor[loc]` (`SET_MAP_COLOR` needs pal0 `data::Palette`, `SET_RGB_COLOR`), alliances `[loc][other]` (`SET_ALLIANCE`, `SET_CURR_PLAYER` tracking). No code interprets these in `src` outside `mission_terrain.cpp` (`SET_CURR_PLAYER :169`, colours `:192-199`, alliance `:200`), which targets the sim world and cannot be reused for a header-only scan (it builds terrain, units, houses). The catalogue scan therefore needs its own small interpreter (~80 lines: current-hand tracking over `readMission` output). `BlockColorSelection` is a `.txt` key not parsed yet (`MapTextInfo` has no such field).
Default colours: `importData.playerColors` from `data/players/player_colors.json` (`world_assembly.cpp:255-260`, `match_assembly.cpp:12,38-39`); the MP palette of 26 colours exists nowhere (grep `MP_PLAYER`: docs only). pal0 loading: `world_assembly.hpp:74` (`std::optional<data::Palette>`, `data/gfx/pal0.bbm`), but the menu has no access today (`MapCatalog::scan(mapsDir, languageChain)` takes no palette).
Text: `T561 "Location %d"` needs a `%d` substitution; nothing in `data::LocalizedTexts` formats (**I**: do it in the page with a replace of `%d`).

**Start path today**: `Menu` Start sets only `request.match.mapPath = m_singleMap.selectedMapPath()` (`src/menu/src/menu.cpp:99-101`); `MatchRequest{mapPath, generated*, seed, std::optional<uint8_t> hand}` (`src/content/include/kr/content/match_request.hpp:14-25`); the shell then **overwrites** `request.hand = m_options.hand` (`src/game/src/shell.cpp:207-210`), so a menu choice would be discarded; `commandLineRequest` for `--map` sets `.hand = nullopt` (`shell.cpp:72-78`) and `--hand` (`command_line.cpp:213-221`) feeds `m_options.hand`. `assembleMatch` -> `chooseLocalHand(world, request.hand, notes)` (`match_assembly.cpp:83`): accepts the requested hand if `world.handController(hand)==Human`; **every mission hand is Human** (`match_assembly.hpp:41-44`: no mission import sets controllers; `setHandController` has no caller in `src/content`), so the request is accepted for any in-range hand. Colours: `MatchSetup.playerColors` from the mission (`match_assembly.cpp:66,86`); `MatchRequest` has no colour field, so an own flag colour must be an added field `std::optional<data::Rgb8>` applied to `playerColors[localHand]` in `assembleMatch` (content only, no `sim` change; `playerColors` is render/UI state, not hashed - unverified how `game` uses it).

## 3. Design findings

- **No `sim` change** is needed for location and colour: the hand is a request value, the colour is a render-side array. AI type, difficulty, goals and win/defeat rows need sim support (AI classes, goal rules) and are out of M8.
- **Dropdown in `ui`**: built as a tree control with its own top layer (above), since the ColumnList-as-popup route duplicates close/key/hit logic per page.
- **Allies/enemies** need alliance data per location. A scan-time table `std::array<std::array<Alliance,N>,N>` for 26 hands x 26 is small; Remake reads goals and alliances only for the selected map ("extra" pass), we could load per selection to keep the scan cheap.
- **Flags**: Image with sprite rxGuiMain 81 and `teamColor` (the tint path used for flags already exists: `widgets.cpp:470,530`); ~8-16 Image controls per row, shown/hidden on location change.
- Colour list needs the 26-entry palette as game data (`CLAUDE.md`: data files, not code tables): add `data/players/mp_player_colors.json` next to `player_colors.json` (or reuse it if its first 26 equal `MP_PLAYER_COLORS`; unverified, `DEFAULT_PLAYERS_COLORS` begins with the same 16).

**Slices** (one subsystem each, thin end-to-end first)

| # | Slice | Files | ~Lines | Visible result |
|---|---|---|---|---|
| 1 | `content`: per-location info in `MapEntry` (`canBeHuman`, `defaultHuman`, `flagColor`, alliances) from the `.dat` command list; own mini interpreter; palette passed to `scan`; test on `KR_KAM_REMAKE_DIR` | `map_catalog.hpp/.cpp`, new `map_locations.hpp/.cpp` | ~180 | none alone; Location count unchanged |
| 2 | `ui` dropdown control: kind, state table, closed box + arrow (`gui(590)`), top-layer open list, mouse press/drag select, click-outside, wheel, Up/Down/Enter/Esc, disabled look, `UiDropdownChange` | `widgets.hpp/.cpp`, new `dropdown.hpp/.cpp` | ~280 | not on a page yet (a small test or page use in 3) |
| 3 | `menu`: "Start location" label + Location dropdown (items `Location N`, default loc, disabled when 1) and `MatchRequest.hand` passed on Start; fix `shell.cpp:210` so the menu's hand survives | `single_map_page.cpp/.hpp`, `menu.cpp`, `shell.cpp` | ~120 | choose the hand to play on a multi-loc map and start there |
| 4 | `menu`: Allies/Enemies rows (bevel, labels T291/T292, flag Images by chosen loc), refreshed on location change | `single_map_page.cpp/.hpp` | ~110 | flags of allied and enemy locs in their map colours |
| 5 | `menu`+`content`+`data`: Color dropdown (colour swatch rows, separator bounce, AI-only colour filter, `BlockColorSelection` from `.txt`) with the 26-colour palette file; `MatchRequest.color` applied in `assembleMatch` | `single_map_page.cpp`, `match_request.hpp`, `match_assembly.cpp`, `data/players/mp_player_colors.json` + reader | ~220 | pick the flag colour; the match uses it |

Order notes: 2 can precede 1; 4 needs 1, and the minimap-style location markers (Remake) are M9 territory.

## 4. Open decisions

1. **Dropdown as tree control** (recommended) vs. page-built popup from ColumnList: internal; orchestrator can decide alone.
2. **Colour in the match**: new `MatchRequest.color`; player-visible only as intended Remake behaviour (not a deviation). The own colour also changes the colour of that hand in the in-game minimap and flags.
3. **AI type and difficulty dropdowns** (Remake rows at y=385-470) require sim support: not in M8; recommend leaving hidden as for maps without these options.
4. **Dropdown `h` = 20 with a button of 20x20** (`gui(590)`) is a Remake fact; the `ui` text drawn in Metal font fits at `AbsTop+4`: verify visually at the end of slice 2 (not checked).
