# Multiplayer menu recon (part 1): server list page and its windows

Reference: Remake r16397. Main file `D:\Projekty\kam_remake_ref\src\gui\pages_menu\KM_GUIMenuMultiplayer.pas` (cited as MP:line). Controls in `...\src\controls\` (cited by file name). The lobby is out of scope (other researcher).
Tags: **O** = Observable, **I** = Internal. Colours are Remake ABGR (`$AABBGGRR`, R in the low byte); RGB given in brackets.
Post-r16397 changelog (`Changelog.txt:17-21`, section "r_____") has no multiplayer menu entry. O.

## Status of this note

Partial (budget). Done: page layout, server list, details panel, three popups, behaviour, sorting, texts, mapping to project widgets, slice cut. NOT done / unverified:
- Sprite pixel sizes of rxGuiMain 15, 73, 74, 75, 77, 79, 86 and rxGui 590/591/59/60 (binary; read from the project's `UiAssets::spriteSize` when implementing). Sprite 15 draws at its natural size (`TKMImage` default anchors [left, top], `WritePicture` KM_RenderUI.pas:508-530).
- Exact `TKMMemo.Add` wrapping/colour-markup rules (KM_ControlsMemo.pas), `WriteText` clipping and tab behaviour, hint rendering (`HintBackColor`).
- `TKMScrollPanel` scroll-visibility rules (KM_ControlsScroll.pas:535+ `UpdateScrolls`), word-wrap width rules of `TKMLabel`.
- Error popups: this page has **no popup for errors or info**. All errors go to the status label (see below). The "map download/ban/kick" style messages belong to the lobby. O.
- Not read: `TX_` English strings were taken from the `//` comments in `KM_TextIDs.inc` (the libx file itself was not opened); verify against the libx of the install.

## 1. Page frame (O/I)

| Item | Value | Source |
|---|---|---|
| Menu area | `Panel_Menu` fixed 1024x768 (`MENU_DESIGN_X/Y`), centred in the window; height shrinks to `Min(window, 768)` on small windows, recentred vertically | KM_Defaults.pas:25-26; KM_InterfaceMainMenu.pas:118-119, 233-238 (I+O) |
| Background | `TKMImage` 0,0 1000x1000, rxGuiMain 17, `Tiled`, resized to the whole window on resize; plus rxGuiMain 18 frame at -18,-18 1071x822, anchors centre. Same for all pages | KM_InterfaceMainMenu.pas:122-124, 239-242 (O) |
| Page panel | `Panel_MultiPlayer` 0,0 parent W x H (1024x768), AnchorsStretch | MP:213-214 |
| Popups | siblings of the page panel inside `Panel_Menu`; `PageChange` hides every child `TKMPanel` of `Panel_Menu` first, so popups start hidden on every page entry | KM_InterfaceMainMenu.pas:270-272 (O) |
| Coordinates | all positions below are relative to the page panel (1024x768 design) | |

Heading/title: the page has **no page title label**. O (nothing at MP:216-306).

## 2. Common control looks (needed for the tables)

| Control | Look | Source |
|---|---|---|
| `TKMButton` bsMenu with caption | 3D button, background rxGuiMain 9 (metal) UV-anchored to window position, bevelled edges chamfer 2 (3 when min(w,h) > 25; 4 quads alpha .7/.6/.5/.4, light on top-left, dark bottom-right; swapped when pressed), pressed = content shifts +1,+1; hover = white overlay alpha .15; disabled = black overlay alpha .5 and caption colour `icGray` $FF808080, otherwise caption `icWhite`. Font default `fntMetal`, align centre, vertical middle: text top = `Height/2 - textH/2 + 2` (+1 when pressed). Click plays `sfxnButtonClick` on mouse up (when enabled and pressed) | KM_RenderUI.pas:205-311; KM_ControlsBase.pas:646-660, 711-753 (O) |
| `TKMBevel` | black fill alpha 0.4 (back), edge alpha 0.75, 1 px outline pair | KM_ControlsBase.pas:17-18, 245-276; KM_RenderUI.pas:314-345 |
| `TKMLabel` | colour `$FFFFFFFF` default, vertical top, no wrap by default, disabled colour $FF888888; zero width/height label (`Create(parent, x, y, caption, font, align)`) aligns against x | KM_ControlsBase.pas:297-316, 414-441 |
| `TKMEdit` | bevel (edge 1, back 0.5 defaults of `WriteBevel`) over the box, text at (+4, +3) width-8 in `fntGrey`, left aligned, colour white (disabled `icGray2` $FF888888); caret = 3 px white bar at x+2+textWidth, y+2, height-4, blinking 500 ms; MaxLen default 256, AllowedChars default `acText`. Keys Esc, Enter, Tab, F1-F12 are not consumed by the edit | KM_ControlsEdit.pas:533-538, 630-699 (O) |
| Allowed chars | `acANSI7` = chars 32..123 and 125..126 (everything printable except `\|`), `acDigits` = 0-9, `acText` = anything but EOL | KM_ControlsUtils.pas:27-41 |
| Password edit | `Masked` is **not set** in the password popup, so the password is shown as typed (and `Paint` computes the masked string but then draws `fText` anyway, KM_ControlsEdit.pas:681-685) | MP:196-197 (O, a visible quirk of r16397) |
| `TKMColumnBox` | see section 4 | |
| `TKMScrollBar` vertical (bsMenu) | 20 px wide; arrow buttons 20x20 at top (sprite rxGui 591 up) and bottom (rxGui 590 down), bsMenu style; track = bevel (edge .75, back .5) between the buttons; thumb = 3D button without caption; thumb only when `max > min` | KM_ControlsScroll.pas:146-165, 391-412 |

## 3. Widget table: main page (all positions in page coordinates)

Anchors: default is [left, top] unless noted. Sizes are w x h.

| # | Widget (name) | Type / style | Pos | Size | Font, colour, align | Text (TX id, English) | Anchors | Behaviour |
|---|---|---|---|---|---|---|---|---|
| 1 | `Memo_MP_Announcement` | `TKMMemo` selectable, bsMenu scrollbar | 45,45 | 620x189 | fntGrey, white, left; row height 16, word wrap | initial "Loading announcements..." (527); replaced by the master server text | [left, top] (does not stretch) | Text from `ServerPoller.FetchAnnouncements(userLocale)`; `Memo.Clear` then `Add`. Memo: bevel(1, 0.5) of width minus scrollbar when visible; text at (+4, +3 + row*16) width-8; scrollbar 20 px at the right edge only when rows overflow; text selectable with caret. MP:235-238, 375-379, 588-592; KM_ControlsMemo.pas:112-124, 722-779 |
| 2 | `Panel_MPPlayerName` | `TKMPanel` | 675,45 | 320x120 | | | default | container |
| 2a | bevel | `TKMBevel` in 2 | 0,0 | 320x120 | | | | default alphas (0.4 / 0.75) MP:218 |
| 2b | label | `TKMLabel` | 8,10 | 304x20 | fntOutline, white, left | "Player name" (500) | | MP:219 |
| 2c | `Edit_MP_PlayerName` | `TKMEdit` | 8,30 | 140x20 | fntGrey | text = `gGameSettings.MultiplayerName` | | MaxLen 16 (`MP_NICKNAME_LENGTH_MAX`), `acANSI7`. Loaded in `MP_Init` (MP:364), saved by `MP_SaveSettings` (MP:442) on Back, Host, Join/Connect. MP:220-222 |
| 2d | label | `TKMLabel` | 8,60 | 304x20 | fntOutline, white, left | "Status:" (501) | | MP:223 |
| 2e | `Label_MP_Status` | `TKMLabel` WordWrap | 8,80 | 304x36 | fntGrey, colour set per status, left | status text | | see "Status line" below. MP:224-225, 457-474 |
| 3 | `Button_MP_CreateServer` | `TKMButton` bsMenu | 675,170 | 320x30 | fntMetal, white | "Create Server" (502) | | opens create popup; disabled while busy. MP:227-228 |
| 4 | `Button_MP_FindServer` | bsMenu | 675,204 | 320x30 | fntMetal | "Find Server by IP" (509) | | opens find popup; disabled while busy. MP:231-232 |
| 5 | `ColumnBox_Servers` | `TKMColumnBox`, font fntMetal, bsMenu | 45,240 | 620x465 | cells fntMetal; header fntOutline | | [left, top, bottom] | section 4. MP:241-255 |
| 5a | `Label_Servers_Status` | `TKMLabel`, no size | 355,470 (= 45+310, 240+230) | 0x0 | fntGrey, white, centre (aligned on x=355) | "Refreshing..." (528) while polling, "No servers found" (592) when the list is empty | [left] | hidden by default; shown by refresh and by an empty result; hidden when rooms arrive. MP:253-255, 515-516, 538-543 |
| 6 | bevel behind details | `TKMBevel` | 675,240 | 320x465 | | | stretch (all four) | MP:259-260. Created before the scroll panel so it lies under it |
| 7 | `Panel_MPServerDetails` | `TKMScrollPanel` vertical only, bsMenu, `ssCommon` | 675,240 | 320x465 | | | stretch; bottom padding 5 | section 5. MP:262-264 |
| 8 | `Button_MP_Back` | bsMenu | 45,720 | 220x30 | fntMetal | "Back to Menu" (232) | [left, bottom] | `BackClick`: `gNetworking.Disconnect`, `MP_SaveSettings`, `gMain.UnlockMutex`, go to main menu. Also Esc when no popup is open. MP:298, 993-1001 |
| 9 | `Button_MP_Refresh` | bsMenu | 275,720 | 390x30 | fntMetal | "Refresh Server List" (522) | [left, bottom] | `MP_ServersRefresh`; also F5 when no popup is open and the button is clickable. MP:299, 506-518, 322-326 |
| 10 | `Button_MP_Join` | bsMenu | 675,720 | 320x30 | fntMetal | "Join" (525) | [left, bottom] | `MP_JoinClick`; enabled only by `MP_JoinEnabled`. MP:300, 842-845, 912-918 |

Layout summary: the page uses 45..665 (left block), 675..995 (right column, 320 wide); rows: 45-234 announcements/name panel region, 240-705 list and details, 720-750 buttons. O.

**Filters:** r16397 has **no filter widgets** on this page (no checkboxes, no search). Only sorting by header click. O (nothing in MP:216-306).
**Player name field:** as 2c; there is no separate "name validation" label, errors go to the status line.

### Status line (`MP_UpdateStatus`, MP:457-474)
Sets `fLobbyBusy`; `Button_MP_CreateServer`, `Button_MP_CreateLAN`, `Button_MP_CreateWAN`, `Button_MP_FindServer`, `Button_MP_FindServerIP`, `Button_MP_FindCancel` `.Enabled := not busy`; `Button_MP_Join.Enabled := MP_JoinEnabled` (not busy and a real row selected). Label caption = text, `FontColor` = colour. Note: `Button_MP_Back` and `Button_MP_Refresh` stay enabled while busy. O.

| Status | Text | Colour | Busy | When |
|---|---|---|---|---|
| Ready | "Ready" (601) | `icGreen` $FF00C000 (RGB 0,192,0) | no | page entered with empty argument (MP:1022), or password cancelled (MP:433) |
| Connecting | "Connecting, please wait ..." (526) | icGreen | yes | `MP_Join` after name validation (MP:930) |
| Back from lobby / host failure | the argument text (a message from the lobby or `MP_HostFail`) | `icYellow` $FF07FFFF (RGB 255,255,7) | no | page entered with non-empty argument (MP:1025), `MP_HostFail` re-enters the page with the error (MP:1004-1010) |
| Name error | one of 348/1255/349/350 texts | icYellow | no | `ValidatePlayerName` fails, plus `sfxnError` sound (MP:892-893) |
| Join failure | "Connection failed: %s" (351) with the server's reason | icYellow | no | `MP_JoinFail`: `Disconnect`, status, `sfxnError` (MP:960-965) |

Name validation (`ValidatePlayerName`, MP:849-895), first failing rule wins: empty or has leading/trailing space -> 348 "Error: Player name must not be blank"; equals (trimmed) one of the texts 575 "Closed", 536 "Open", 1219 "Classic AI Player", 1179 "Advanced AI Player" -> 1255 "Error: Player name '%s' is reserved"; longer than 16 -> 349 "Error: Player name must be no more than %d characters long"; contains `|`, `[$`, `[]`, `<$` or any char outside 32..126 -> 350 "Error: Player name contains illegal characters". O.

## 4. Server list (`ColumnBox_Servers`)

### Geometry and look (KM_ControlsList.pas, I+O)
- Control box 620x465 at 45,240. Header: `TKMListHeader` created at the same top-left, width `620 - 20` (while the scrollbar is hidden `Paint` sets header width to the full width, line 2060), height **24**, back alpha .5, edge alpha .75 (lines 1075-1076, 1290). The scrollbar (20 px wide, rxGui 591/590 arrows, bsMenu) sits at x = 45+600, from y = 240, height 465, visible only when rows overflow (1292, 1575-1588).
- Row height **20**; rows start at y = 240+24 = 264; visible rows = `(465-24) div 20` = 22. Body bevel at (0, 24) of size (width minus scroll, 465-24), edge alpha 1, back alpha 0.5 (lines 1296-1297, 2065). Grid lines off (`ShowLines` default false).
- Header cell: each column gets a bevel (back .5, edge .75 via header alphas), hover (only with a click handler) adds a `$20FFFFFF` overlay; text drawn at (col +4, top + (24 - textH) div 2 + 2), width = column width - 8, header font `fntOutline`, alignment of header = `fTextAlign` (taCenter by default of `TKMListHeader`, not verified which unit sets it; KM_ControlsList.pas:1263). A sort arrow (10x11) at (col right - 14, top+6): `sdDown` = rxGui 60, `sdUp` = rxGui 59; drawn only on the sorted column (1266-1270).
- Cell text: at x = rowLeft + 4 (`COL_PAD_X`) + column offset, y = rowTop + 2 (`TXT_PAD_Y`) + (20 - textH) div 2, width = next offset - offset - 4 (last column: paintWidth - 4 - offset - 4); font `fntMetal` (column font reset to the box font), alignment taLeft for all columns (1626-1627, 1961-2045). Cell icon (when `Pic.ID <> 0`) is drawn at (x+4+offset, rowTop+1) in a box availWidth x 20 with no anchors, i.e. **centred** in the box (WritePicture with empty anchors, KM_RenderUI.pas:519, 530), tinted by the cell colour alpha only.
- Selection: filled rect over the full row width with `$88888888` (focused) or `$66666666` (unfocused), outline 1 px `icWhite` (focused) or `icLightGray` $FFA0A0A0 (unfocused). Box is `Focusable`. (KM_Defaults.pas:1052-1055; KM_ControlsList.pas:2074-2091)
- Hint: `ShowHintWhenShort` = true: when a cell's text is wider than its column - 4, hovering shows the full text as a hint with `HintBackColor` = `TKMColor4f.New(87, 72, 37)` (a dark brown; the 0-255 vs 0-1 scale of `New` was not checked), text colour = the cell colour (MP:244-245; KM_ControlsList.pas:1885-1946).

### Columns (MP:246-249)
Offsets from the list's left edge: 0, 20, 40, 350, 480, 565. Last column ends at the list's width. Header texts and cell content:

| # | Offset..width | Header | Cell content | Cell colour |
|---|---|---|---|---|
| 0 | 0..20 | '' (empty) | icon rxGuiMain `ServerTypePic[type]`: 74 for `mstClient`, 75 for `mstDedicated`, 79 for `mstLocal` (KM_NetTypes.pas:222, 261) | white |
| 1 | 20..20 | '' | icon rxGuiMain 73 when the room is password locked, else none (ID 0) | white |
| 2 | 40..310 | "Server name" (518) | `S.Name`, plus ` #<RoomID+1>` when the server has more than one room (`R.OnlyRoom` false) | white |
| 3 | 350..130 | "State" (519) | text by game state: None "-" (595), Lobby "Lobby" (596), Loading "Loading" (597), Game "Game" (598) | white |
| 4 | 480..85 | "Players" (520) | `ConnectedPlayerCount` as number | white |
| 5 | 565..(620-565 = 55, minus scrollbar when shown) | "Ping" (521) | `S.Ping` as number | `GetPingColor`: 0-299 `icGreen` (0,192,0), 300-599 `icYellow` (255,255,7), 600-999 `icOrange` $FF0099FF (255,153,0), 1000+ `icRed` $FF0707FF (255,7,7) (KM_CommonUtils.pas:770-778; KM_Defaults.pas:978-981, 1028-1031) |

Header cells for columns 0 and 1 are clickable (sort by type, by password) although empty. O. Header hints are empty (no hint array given). Ping column text is cut at 55-4 px when the scrollbar shows.

Rows skipped: rooms whose `GameRevision` differs from the client's (`GAME_REVISION_NUM`) unless it is the "empty room" default revision (MP:548-551). O (a server of another version is simply invisible).
Row tag = index into `ServerPoller.Rooms`; the list is rebuilt wholesale on every update, the previous `TopIndex` is restored and the previously selected room (same room id, server IP and port) is re-selected and re-shown; if the selection falls outside the visible window the list scrolls minimally to show it (MP:531-583).

### Behaviour
- Click on a row: `MP_ServersClick` (section 5). Row clicks need the cell enabled (always). Selection also changes by mouse drag with button held (KM_ControlsList.pas:1794-1830, 1850-1857) and by Up/Down/Home/End/PgUp/PgDn when focused (560-609); Enter fires OnClick and OnDoubleClick.
- Double click (second left press within the system double-click time at the **same pixel**, KM_Controls.pas:1081-1095) on a row: joins if `Button_MP_Join.Enabled` and the row's tag is a valid room index (MP:798-804).
- Wheel scrolls one row per step; the click on the header never selects a row.
- **Sorting** (`MP_ServersSort`, MP:596-632): header click toggles direction on the same column, a new column starts `sdDown` (KM_ControlsList.pas:1155-1164). The page maps (column, direction) to the poller's sort method:

| Column | sdDown (first click) | sdUp |
|---|---|---|
| 0 type | `ssmByTypeAsc` | `ssmByTypeDesc` |
| 1 password | `ssmByPasswordAsc` | `...Desc` |
| 2 name | `ssmByNameAsc` (A..Z, case-insensitive `CompareText`) | Desc |
| 3 state | `ssmByStateAsc`: order Lobby(1), Loading(2), Game(3), None(4) | Desc |
| 4 players | `ssmByPlayersDesc` (most first) | `ssmByPlayersAsc` |
| 5 ping | `ssmByPingAsc` (lowest first) | Desc |

  Type order: `mstClient < mstDedicated < mstLocal` (enum order); password Asc puts locked rooms first. **Local servers (LAN, `mstLocal`) are always put on top whatever the sort** (KM_NetServerPoller.pas:589-594). Sorting is a stable merge sort over rooms (597-630). The default sort method is `ssmByStateAsc` (line 425) but the header shows **no** sort arrow until the first click (`fSortIndex = -1`, KM_ControlsList.pas:1077-1078). After a sort click the list is rebuilt only when there are rooms (MP:629-631). O for ordering, I for the merge sort.
- **Refresh** (`MP_ServersRefresh`, MP:506-518): runs on page entry (`MP_Init`, MP:362), on the Refresh button and on F5. Sets the list-updated handler, `FetchServerList`, clears the list and the details panel, shows "Refreshing..." and disables Join. The list fills only when the poller finishes: master list received, all queries done and `MIN_UDP_SCAN_TIME` passed (KM_NetServerPoller.pas:549-557); there is no incremental fill and no auto refresh. I (poller timing numbers `MIN_UDP_SCAN_TIME`, `MAX_QUERIES` not read).
- Announcements are fetched once per page entry (MP_Init), not on refresh.

## 5. Server details panel (`Panel_MPServerDetails`, MP:259-296, 635-795)

`TKMScrollPanel` 320x465 at 675,240 over a bevel; vertical scrolling only, scrollbar 20 px at the panel's right edge appears only when content is taller than 465 (content height is derived from the children). Children are positioned relative to the panel; `S_DETAILS_W_INT` = 304 (320 - 16). All labels hidden/empty until a room with players is selected (see `MP_ClearServerDetailsPanel`, MP:477-503: headers hidden, captions emptied, icons TexID 0, per-slot team label, spec icon, win/lose icon hidden, host star hidden).

| Widget | Type | Pos | Size | Font, colour, align | Text | Notes |
|---|---|---|---|---|---|---|
| `Label_MP_ServerDetails_Header` | label | 8,6 | 304x20 | fntOutline white, centre | "SERVER DETAILS" (523) | shown when a room with players is selected |
| `Label_MP_GameInfo_Header` | label | 8,30 | 304x20 | fntOutline, left | "Game information:" (594) | |
| `Label_MP_Desc` | label, WordWrap, MaxLines 2 | 8,50 | 304x40 | fntMetal white, left | room description | cut to 2 lines |
| `Label_MP_PT_Times` | label | 8,90 | 304x20 | fntMetal, `icLightGray` $FFA0A0A0, left | `<peacetime>pt x<speedPT> x<speedAfterPT>` e.g. "10pt x1.5 x2" (`FormatFloat('#.#')`) | |
| `Label_MP_GameTime` | label | 8,90 | 304x20 (width = 304 - 20 when the panel's scrollbar is visible) | fntMetal icLightGray, **right** | game time `h:mm:ss` of the running game; empty when `GameTime < 0` | same row as the previous label. `UpdateGameTimeLabel`, MP:898-908 |
| `Label_MP_Map_Header` | label | 8,110 | 304x20 | fntOutline, left | "Map:" (1102 + ':') | |
| `Label_MP_MapName` | label | 8,130 | 304x20 | fntMetal white, left | map name; when difficulty is not `mdNone`: `name [$RRGGBB]( Difficulty )[]` with the difficulty text coloured | difficulty colours: Very easy $FFD0D0D0 (icLightGray2), Easier $FF00F000 (icLightGreen), Easy $FF00C000 (icGreen), Normal $FF00FFBB (icGreenYellow), Hard $FF07FFFF (icYellow), Harder $FF0099FF (icOrange), Very hard $FF0060FF (icDarkOrange), the 8th entry $FF0707FF (icRed); the array has 8 entries for `TKMMissionDifficulty` (KM_MapTypes.pas:75-94, the first entry is `mdNone`); texts 1359, 1358, 1174, 1175, 1176, 1360, 1361 |
| `Label_MP_PlayerList_Header` | label | 8,150 | 304x20 | fntOutline, left | "Player list:" (524) | |
| `Label_MP_Team_Header` | label | 8+22+176 = 206,150 | 150x20 | fntOutline, left | literal `Team` (not localised; Remake hardcodes it, MP:281) | hidden until a room with players is selected (`UpdateServerDetailsUI`) |
| `Image_MP_Host` | image rxGuiMain 77 | `IMG_COL2` = 8+22+156+35+20 = 241, y set per selected host row | 14x15 | | host star | hidden by default; Top = `Label_MP_PlayersNames[1].Top + 20*(I-1) - 1` = 169+20*(I-1) wait: label top is 170, so 169 + 20*(I-1); Left = 241, or 266 (241+25) when that player has a win/loss icon |
| per slot I in 1..14 (`MAX_LOBBY_SLOTS` = 12 players + 2 spectators, KM_Defaults.pas:310-312): `Label_MP_PlayersNames[I]` | label, anchors [left, top, bottom] | 30, 170+20*(I-1) | 170x20 | fntMetal, colour `FlagColorToTextColor(player colour)` (desaturate to max 0.93, brightness +0.1, min 0.2), left; strikethrough (3 px bar through the text) when the player is not connected | human name; "Classic AI" (1181) / "Advanced AI" (1180) for computers; "Closed" (575) for closed slots | |
| `Label_MP_PlayersTeams[I]` | label | 8+22+186 = 216, 170+20*(I-1) | 20x20 | fntMetal, left | team number, "-" when team 0, empty for spectators and closed slots | hidden until selection |
| `Image_MP_PlayerIcons[I]` | image rxGuiMain | 8, 170+20*(I-1) | 16x11 | | human: the language flag (`gResLocales[...].FlagSpriteID` for the player's `LangCode`, none when unknown); classic AI: 62; advanced AI: 74; closed/empty: 0 | lightness -0.66 when the player is not connected (dimmed) |
| `Image_MP_PlayerSpecIcons[I]` | image | 8+22+180 = 210, 171+20*(I-1) | 16x11 | | rxGuiMain 86 (eye) for a spectator human, else 0 | hidden until selection |
| `Image_MP_PlayerWolIcons[I]` | image | 241, 169+20*(I-1) | 16x16 | | won = rxGuiMain 8 (red medal), lost = 87 (skull), none = 0 | hidden until selection |

Fill rules (MP:635-795, O): selecting a row sets `fServerSelected`, enables Join (if not busy), copies room and server info; with `PlayerCount = 0` the panel stays cleared. Players are listed sorted by team ascending (team 0 first, up to `MAX_TEAMS` = 6), non-spectators first, spectators last; slots beyond the player count are emptied. Selecting nothing or a row with tag -1 disables Join and clears the panel. The details panel is not refreshed on its own, only on row selection and on list rebuild.

## 6. Popups

All three: `Panel` at **362,250, 320x300, `AnchorsCenter`**, children in order:
1. `TKMBevel` at -2000,-2000 size 5000x5000 (full-screen dim, default alphas 0.4/0.75, and it swallows clicks outside the form),
2. `TKMImage` at -20,-75 size 340x310, rxGuiMain **15** (the framed backdrop, drawn at its natural size; the project already uses guiMain(15) in `src/ui/src/popup.cpp:30`),
3. `TKMBevel` at 0,0 320x300 (default alphas),
4. widgets below.
Popups start hidden (`PageChange`); showing one does not disable the page's other controls except through the dim bevel.

### 6.1 Create server (`Panel_MPCreateServer`, MP:140-160)

| Widget | Type | Pos | Size | Font | Text | Behaviour |
|---|---|---|---|---|---|---|
| header label | label | 20,10 | 280x20 | fntOutline, centre | "CREATE SERVER" (503) | |
| label | label | 20,50 | 280x20 | fntOutline, left | "Name" (504) | |
| `Edit_MP_ServerName` | edit | 20,70 | 280x20 | fntGrey | `gServerSettings.ServerName` | `acANSI7`, default MaxLen 256 |
| label | label | 20,100 | 284x20 | fntOutline, left | "Port" (505) | |
| `Edit_MP_ServerPort` | edit | 20,120 | 100x20 | fntGrey | `gServerSettings.ServerPort` | `acDigits` |
| `Button_MP_CreateLAN` | bsMenu | 20,170 | 280x30 | fntMetal | "Create Local Server" (506) | `MP_HostClick` (WAN flag false) |
| `Button_MP_CreateWAN` | bsMenu | 20,210 | 280x30 | | "Create Internet Server" (507) | `MP_HostClick` (WAN true) |
| `Button_MP_CreateServerCancel` | bsMenu | 20,250 | 280x30 | | "Cancel" (508) | hides the popup |

Host flow (MP:817-839): `MP_SaveSettings`; `StrToInt(Trim(port))` (an empty or non-numeric port raises an exception in r16397: not handled, I); hide the popup (so an error is visible); `ValidatePlayerName` (error to the status line, stay); `StartLobby(True)` (clears chat, go to lobby page 'HOST'); then `gNetworking.Host(name, port, playerName, isWAN, UDPAnnounce)`; a failure calls `MP_HostFail` (Disconnect, error sound, back to this page with the message in the status line, yellow). Create buttons are disabled while busy; the popup is closable by Esc.

### 6.2 Find server by IP (`Panel_MPFindServer`, MP:162-184)

| Widget | Type | Pos | Size | Font | Text | Behaviour |
|---|---|---|---|---|---|---|
| header label | label | 20,10 | 280x20 | fntOutline, centre | "FIND SERVER" (510) | |
| label | label | 20,50 | 156x20 | fntOutline, left | "Address" (511) | |
| `Edit_MP_FindIP` | edit | 20,70 | 152x20 | fntGrey | `gGameSettings.LastIP` | `acText` (host names allowed, e.g. localhost) |
| label | label | 172,50 | 60x20 | fntOutline, left | "Port" (512) | |
| `Edit_MP_FindPort` | edit | 172,70 | 60x20 | fntGrey | `LastPort` | `acDigits` |
| label | label | 232,50 | 60x20 | fntOutline, left | "Room" (513) | |
| `Edit_MP_FindRoom` | edit | 232,70 | 60x20 | fntGrey | `LastRoom` | `acDigits`; empty or invalid = room -1 (`StrToIntDef`, MP:414) |
| `Button_MP_FindServerIP` | bsMenu | 20,110 | 280x30 | fntMetal | "Connect" (514) | `MP_FindServerIPClick` = `MP_Join(ip, port, room)`; port via `StrToInt` (non-numeric raises, I); Enter does the same while the popup is visible (MP:317-320) |
| `Button_MP_FindCancel` | bsMenu | 20,150 | 280x30 | | "Cancel" (515) | hides the popup; disabled while busy |

The popup stays open while connecting (`MP_UpdateStatus` busy only disables its buttons); it is hidden when the password prompt appears (`MP_JoinPassword`, MP:943). It is not hidden on join success because `PageChange` hides it. The three fields are saved in `MP_SaveSettings` before the join.

### 6.3 Password prompt (`Panel_MPPassword`, MP:186-202)

| Widget | Type | Pos | Size | Font | Text | Behaviour |
|---|---|---|---|---|---|---|
| header label | label | 20,10 | 280x20 | fntOutline, centre | "Password protected room" (516) | |
| label | label | 20,50 | 156x20 | fntOutline, left | "Password" (517) | |
| `Edit_MP_Password` | edit | 20,70 | 152x20 | fntGrey | cleared on show | `acANSI7`, not masked (see section 2) |
| `Button_MP_PasswordOk` | bsMenu | 20,110 | 280x30 | fntMetal | "Join" (525) | hides the popup, `gNetworking.SendPassword(text)` even when empty (a room may have just dropped its password); Enter does the same |
| `Button_MP_PasswordCancel` | bsMenu | 20,150 | 280x30 | | "Cancel" (515) | `Disconnect`, hide, status "Ready" green, not busy |

Shown by the networking callback `OnJoinPassword` (`MP_JoinPassword`), which also hides the Find popup. A wrong password reply arrives as a join failure, shown in the status line (text from the server, "Connection failed: %s").

### Keys (MP:314-328, 980-990)
Enter: password popup visible -> OK; else Find popup visible -> Connect. F5: refresh when no popup is open and the Refresh button is clickable. Esc: closes the first clickable one of Create, Find, Password popups (in that order; Password via Cancel semantics), else Back. O.

## 7. Join flow summary (O unless noted)
`MP_Join`: save settings -> `ValidatePlayerName` -> status "Connecting..." busy -> `gNetworking.Join(ip, port, name, room)`. Callbacks: success -> lobby page as joiner ('JOIN'); fail -> status + error sound; password -> popup 6.3; "assigned host" (the server made us host while joining) -> lobby as host. Network protocol, master server and UDP LAN scan are Internal and belong to the networking research (`KM_NetServerPoller.pas`).

## 8. Mapping to project UI code (`src/ui`, `src/menu`)

Existing in `kr::ui::UiTree` (widgets.hpp): panel, image (anchors, tiling, lightness), menu button (`addMenuButton`, bsMenu), bevel, label (font, align, wrap, colour), column list (offsets, headers, icons per cell, sort arrow, key-based selection, double click, header clicks, scrollbar, wheel), memo (wrapped text, scrollbar, bevel 1/0.5, rowHeight), modal popup (`setModal`, Enter/Esc keys), `addPopup` (guiMain 15 frame), dropdown, checkbox, radio, frame. `EditBox` (edit_box.hpp) is logic only.

Missing or insufficient for this screen:

| Need | Gap |
|---|---|
| Edit field widget (focus, caret blink, bevel box, tab-less single focus, allowed-char sets ANSI7/digits/text, max length, selection not required) | `EditBox` exists but is no `ControlKind`; there is no focus handling, no on-screen caret, no click to focus. New `ControlKind::Edit` (or a page-level helper) needed. Used 9 times on this page. |
| Per-cell colour in column list (ping colour) | `ListRow` has no cell colours (comment in column_list.hpp:24-25 says "left for the pages that need them"). Add `cellColors`. |
| Header height 24 / row height 20 / box font Metal / body bevel alpha 1/.5 / unfocused vs focused selection colours | `rowHeight`/`headerHeight` are settable (defaults 40/40); selection colours and header look need checking against drawColumnList. |
| Cell hint when text is clipped (hover shows full text) | not present |
| Row tag -1 vs real rows, retained selection by key | key-based selection exists (matches). |
| Scroll panel (vertical, content taller than the box) | none; for the details panel: either a new `ScrollPanel` kind or reuse of memo-like scrolling with child controls moved by offset. Content is 14 rows plus headers (height up to 170+14*20 = 450 + 5 padding < 465), so the bar normally does not show at 465 px; at smaller menu heights it does. Cheapest faithful option: page-level offset on the child controls plus the existing scrollbar drawing. |
| Label with strikethrough, per-label right alignment, `MaxLines`, colour markup `[$RRGGBB]( text )[]` inside label text | label has align/wrap/middle/colour; strikethrough, max lines, colour markup missing. Check `text_layout.hpp` for markup. |
| Image with lightness (dimmed flag) | exists (`lightness`, but ">= 0": -0.66 is a darkening, needs a negative or separate dim value). |
| Sprite sizes of the language flags (guiMain flag ids), 62/74/75/77/79/73/86/8/87 | check atlas has them (all `guiMain` is in the atlas map). |
| Full-screen dim bevel (-2000..) and click-swallow | `setModal` captures the pointer over the window; dim must be drawn as a large bevel in the popup subtree; clipping of a 5000x5000 bevel in the draw list to be checked. |
| Hints for header | none (Remake gives none). |
| Colour markup in memo (announcement) | unknown; announcements are fetched from the master server, which may not exist for the project (decision for the owner: an offline placeholder text is the visible equivalent). |
| Data: server poller, master server, UDP scan, sort, room info | none in the UI layer; belongs to a networking module; the UI slices below take a `ServerList` interface (rooms with name, type, ping, state, players, password flag, revision, game info) and can be driven by fake data. |

## 9. Proposed slices (UI only; networking is separate)

Sizes are `read/write` lines, rough, including the ~40k fixed build cost not counted.

| Slice | Content | Size |
|---|---|---|
| UI-A | `ControlKind::Edit`: focus, caret blink, bevel box, text from `EditBox`, allowed-char sets (ANSI7, digits, text), max length, tests for the char filters (critical test only) | 600/350 |
| UI-B | Column list extensions: per-cell colour, icon centring, header height 24 / row 20 / Metal body, focused vs unfocused selection colours, clipped-cell hint, row tag semantic | 500/250 |
| UI-C | Server list page frame: page panel, name panel with status label and colours, Create / Find buttons, announcements memo, list with the six columns, Refresh/Back/Join, status label ("Refreshing...", "No servers found"), sort mapping with fake rows, F5/Esc/double click, enable rules (busy/selection) | 500/450 |
| UI-D | Details panel: scroll panel solution, labels, per-slot icon/name/team/spec/win-loss, host star, difficulty colour markup, strikethrough, team sorting, clear rules | 450/450 |
| UI-E | Three popups (create, find, password) on one popup helper (dim bevel + frame 15 + bevel), Enter/Esc/F5 routing, name validation texts, settings load/save (name, server name/port, last IP/port/room) | 400/400 |
| NET-F (outside this note) | server poller interface and adapters (master list, LAN scan, rooms) and join/host callbacks | not measured |

Order: UI-A, UI-B (parallel-safe, different files), then UI-C, UI-D, UI-E.

## 10. Open points for the owner or a follow-up
- Password field is plain text in r16397 (observable quirk); "one to one" says keep, but masking is a one-line improvement needing approval.
- Non-numeric/empty port crashes Remake (`StrToInt` unguarded, MP:413, 825); the port needs a defined behaviour in the project.
- "Team" header is hardcoded English in Remake (MP:281).
- Announcements and master server: decide what the project shows without one.
