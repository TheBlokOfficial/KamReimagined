# Multiplayer lobby: widget recon (slice 7.1b-R, part 2)

Source: `D:\Projekty\kam_remake_ref\src\gui\pages_menu\KM_GUIMenuLobby.pas` (r16397 reference, checkout c24539f), cited
as `L:<line>`. All findings are Observable unless tagged Internal. Coordinates are relative to the parent named in the
section; the page root `Panel_Lobby` is `(0,0, parent.Width, parent.Height)`, anchors stretch (L:427-428).
Widget classes are Remake's `TKM*` (`src/controls/KM_Controls*.pas`); their built-in defaults are NOT yet read, see
"Not covered" at the end.

Fonts: `fntMetal`, `fntGrey`, `fntOutline`, `fntGame`, `fntArial` (Arial is the chat font, a TTF-like font, see
"Not covered"). Button style `bsMenu` = the stone menu button. Libx = text id from `KM_TextIDs.inc`.

## 1. Constants

| Item | Value | Source |
|---|---|---|
| MAX_LOBBY_PLAYERS / SPECTATORS / SLOTS | 12 / 2 / 14 | KM_Defaults.pas:310-312 |
| MAX_TEAMS | 6 | KM_Defaults.pas:313 |
| GAME_MP_SPEED_MAX | 2.5 (speed step 0.1, so 16 positions) | KM_Defaults.pas:317, L:235,641 |
| LOC_RANDOM / LOC_SPECTATE | 0 / -1 | KM_Defaults.pas:414-415 |
| MIN_PLAYER_COLOR_DIST | 0.15 | KM_Defaults.pas:418 |
| MP colours (26, ABGR-less `$AARRGGBB` as written, BGR order in file) | see table below | KM_Defaults.pas:872-899 |
| Ping colours | <300 green, 300-599 yellow, 600-999 orange, else red | KM_CommonUtils.pas:770-778, KM_Defaults.pas:1028-1031 |
| Lobby "All"-row colour | icRoyalYellow `$FF4AC7FF`, hover icAmberBrown `$FF006797` | KM_Defaults.pas:1049-1050,1014-1016 |
| Save list colours | ok icWhite, unsupported-but-try icLightLightRed `$FF9DB4FB`, error icLightRed `$FF7070FF` | KM_Defaults.pas:1078-1080 |
| Chat/whisper colours | team/spectators `$FF66FF66`, whisper outline `$FF00B9FF` | L:779-796 |
| Flag name colour | `FlagColorToTextColor`: HSB, Sat=min(Sat,0.93), Bri=max(Bri+0.1,0.2), keep alpha | KM_CommonUtils.pas:1194-1208 |
| Cool-downs | ResetBans 1000 ms, AskReady 1000 ms | L:233-234 |
| Panel_SetupOptions top/height | 574 / 144 | L:231-232 |

MP colour list in file order (`$FFBBGGRR`-style Delphi TColor4, index 1..26): `0000EB 076CF8 00B5FF 07FFFF 0EC5A2
88FF88 07FF07 00A100 134B00 7A9E00 FACE64 FB886D CC6600 581F00 CB3972 720468 DE8FFB FF07FF 4A00A8 00005E 666690
103C52 519EC9 FFFFFF 838383 1B1B1B` (names: red, orange, gold, lauenburg yellow, lime, light green, neon green,
bright green, dark green, teal, sky blue, light violet blue, medium blue, dark blue, violet, purple, pink, magenta,
dark pink, maroon, light brown, brown, tan, white, grey, black). The dropdown shows 13 rows at a time (L:529) with
the random entry first, so 27 rows.

## 2. Page layout (all rects `x,y,w,h` in Panel_Lobby coordinates; CW=690)

| Region | Rect | Anchors | Source |
|---|---|---|---|
| Panel_ServerName | 30,30,690,26 | left,top | L:431 |
| Panel_Players | 30,61,690,340 (height recomputed, see 3.1) | left,top | L:436, 385-393 |
| Memo_Posts | 30, Panel_Players.bottom+5, 690, up to Edit_Post.Top-2 | left,top,bottom | L:541-542, 394-395 |
| Button_Post / Edit_Post | y=696, h=22 | left,bottom | L:547-557 |
| Panel_Setup | 725,30,270,723 | left,top,bottom | L:561-562 |
| Back / Settings / Start buttons | y=723, h=30, w=220 at x=30 / 265 / 500 | left,bottom | L:655-666 |
| Panel_Settings (popup) | 362,250,400,350 | centre | L:715-716 |
| RMG panel (`TKMMapEdRMG`) | child of Panel_Lobby | see 7 | L:668 |

Resizing: `Lobby_Resize(aMainHeight)`: height >= 660 stacks description above options; below 660 the description and
options become two tabs (L:979-1001, 953-976). The page is designed for a 1024x768-class main panel (Panel_Setup ends
at x=995, bottom row at y=753).

## 3. Players panel (`Panel_Players`, 30,61)

### 3.1 Panel-level rows

| # | Widget | Type / style | Position, size | Font, colour, align | Text | Behaviour |
|---|---|---|---|---|---|---|
| 1 | Bevel_Players | TKMBevel | 0,0,690,H | default bevel | - | H = 68+23*14+5+2 = 397 when spectators allowed, else 68+23*12+2 = 346 (L:385,390) |
| 2 | CheckBox_HostControl | TKMCheckBox | 10,10,w=(345+50-10)=385,20 | fntMetal | libx 576 "Host does player setup" | host only enabled; guest shows state read-only (L:439,1127,1144) |
| 3 | CheckBox_Spectators | TKMCheckBox | x=395,10,w=345-50-10=285,20 | fntMetal | libx 778 "Allow spectators" | host only; unticking with spectators present is reverted and posts system line libx 781 (L:442,1495-1501) |
| 4 | CheckBox_RandomizeTeamLocations | TKMCheckBox | 10,28,670,20 | fntMetal | libx 558 | host only and disabled for saves (L:2611) |
| 5 | Image_PasswordLock | TKMImage rxGuiMain #73 | 13,49,12,16 | - | - | shown when a room password is set (L:450,2886) |
| 6 | column titles | TKMLabel | y=49, x = C1 35 (w155), C2 200 (w150), C3 360 (w75), C4 445 (w80), C5 570 (centre), C6 650 (centre) | fntOutline; left, left, left, left, centre, centre | libx 529 Players list, 530 Start location, 531 Team, 532 Color, 533 Ready, 534 Ping | static (L:454-459) |
| 7 | Bevel_SpecsDivide | TKMBevel | 10, y(row divideRow+1), 670, 3 | default bevel | - | shown only when spectators allowed; y = 68+23*(divideRow) (L:461,359-361,386) |
| 8 | Image_HostStar | TKMImage rxGuiMain #77 | x=175 (C2-25), y=row+2, 20x20 | - | - | follows the host's row; hidden when host unknown (L:463,375-380) |

divideRow = 14 - max(2, spectatorCount) (L:352); rows after it are pushed down 5 px (L:362-363). Row Y for slot I
(1-based) = 68 + (I-1)*23 (+5 below the divide) (L:344-357); construction uses 70+(I-1)*23 until the first rearrange.

### 3.2 Per-slot row (14 rows; slots 13 and 14 are spectator-only)

Row Y as above. The host's own row is first (unless the host is a spectator, then last); then other players in server
order; spectators fill from the bottom (L:281-339, Internal: local-to-slot mapping).

| Col | Widget | Type / style | Rect (x,y,w,h) | Font / colour / align | Text | Behaviour |
|---|---|---|---|---|---|---|
| flag | Image_Flag[I] | TKMImage rxGuiMain, centred image | 10,Y,20,20 | highlight on hover only if clickable | sprite: AI classic #62, AI advanced #74, human = locale flag sprite id (by player language code), none otherwise (L:1742-1750, KM_NetTypes.pas:365-373) | click opens the player menu (host menu or joiner menu) for other connected humans only (L:1254-1317); muted player: Lightness -0.66 (L:1340) |
| name | Label_Player[I] | TKMLabel | 35,Y+2,155,20 | fntGrey, left; colour white or FlagColorToTextColor of the player flag colour | slot name | shown for humans, and for AI/closed when the viewer is not host (L:1753-1780); hidden while the slot dropdown is shown |
| slot | DropBox_PlayerSlot[I] | TKMDropColumns, bsMenu, header hidden for the visible part, autoClose off | 35,Y,155,20; list DropWidth = max(155-45, widest of Open/Closed/AI texts in fntGrey)+5+allTxtWidth+7 (extra 7 if the "All" word is wider than 35) | caption fntGrey; list columns fntOutline: col0 offset 0 (hidden when closed), col1 offset slotTxtWidth+5 (the "All" column) | rows: libx 536 Open, 575 Closed, 1219 Classic AI, 1179 Advanced AI; "All" cells: 1030, 1031, 1032, 1032 (L:488-509); slots 13-14 have only Open, Closed | host only. Enabled for the first unused player slot only (so no gaps); an AI or closed slot is always enabled for the host. Row text colour icRoyalYellow, hover icAmberBrown for col 1, hover icGray otherwise (L:401-417). Clicking an "All" cell applies the value to every non-human slot (Open runs bottom-up, others top-down) and limited by the number of AI seats the map allows (L:1376-1442, 1346-1366). Guests never see it for used slots |
| slot (spectator) | slots 13-14 | same widget | - | - | Open means "spectator seat available", Closed = not available | host can enable only the boundary seat (L:1689-1707, 1580-1582) |
| start loc | DropBox_Loc[I] | TKMDropList, bsMenu | 200,Y,150,20; DropCount 14 | fntGrey; unavailable entries drawn `[$707070]` grey | first item libx 539 "Random" (libx 538 "Select..." for saves), then map locations (name from the map, or save owner nickname), then libx 772 "Spectate" for humans if spectators allowed (L:1783-1820, 511-514) | enabled for own row when (host or host-does-setup off) and (host or not ready), or host and AI; host with host-does-setup can edit others (L:1863-1871). Hidden and replaced by the download bar while that player downloads the map |
| download | PercentBar_DownloadProgress[I] | TKMPercentBar | 200,Y,150,20 | fntGrey, text y offset -3 | caption libx 737 "downloading..."; text `Nkb / Mkb` | shown in place of DropBox_Loc (L:516-519, 1271-1284, 2865-2881) |
| team | DropBox_Team[I] | TKMDropList, bsMenu | 360,Y,75,20 | fntGrey | "-" then 1..6 | enabled only for maps (not saves), not spectators, and not when the map blocks team selection; hidden for spectators (L:521-524, 1874-1876, 1737) |
| colour | DropBox_Colors[I] | TKMDropColumns, bsMenu, no header, DropCount 13, FadeImageWhenDisabled false | 445,Y,80,20 | swatch only: rxGuiMain #31 white tile for "random" (first row), #30 tinted by the colour for the 26 entries | none | enabled for own row (not ready), or host on AI; not for saves unless spectator; disabled if the map blocks colours (then shows the location's fixed colour, #30) (L:526-534, 1877-1881, 1445-1477). Colours already taken, too close (distance 0.15, relaxed x0.7 until one is free) or used by the save are greyed (cell Enabled false) (L:1839-1856) |
| ready | Image_Ready[I] | TKMImage rxGuiMain | 562,Y,16,16 (C5-8) | - | tex 32 not ready, 33 ready, 88 spectator-ready but map missing, 0 for closed or empty (L:1631-1647, 1858-1861) | static |
| ping | Label_Ping[I] | TKMLabel | x=650,Y centred, autosize | fntMetal, centre; colour by ping | ping in ms | only for connected humans; updated by ping packets (L:537, 1997-2012) |

## 4. Server name

| Widget | Type | Rect | Font | Text |
|---|---|---|---|---|
| Panel_ServerName / Bevel | TKMPanel + TKMBevel | 30,30,690,26 / 0,0,690,26 | - | - |
| Label_ServerName | TKMLabel | 10,7,670,20 | fntMetal, left | full server name incl. room, set on ping updates (L:433, 2011) |

## 5. Setup panel (`Panel_Setup`, 725,30, 270x723; Bevel 0,0,270,723 stretch)

Y positions: map type 9; drop 110 (=9+101); minimap panel 135 (+25); tabs 339 (+204); desc panel top 339 (or +25 in
tab mode); options panel top 574 (stacked mode: below desc + 7) (L:563-623).

| Widget | Type / style | Rect | Font | Text | Behaviour |
|---|---|---|---|---|---|
| Radio_MapType | TKMRadioGroup | 10,9,250,96 | fntMetal | libx 569 Building, 570 Fighting, 571 Co-operative, 572 Special, 1369 Random map, 541 Saved Game | host only (disabled for guests). Index persisted in game settings (L:565-573, 930). Index 4 = RMG, 5 = saves. Guests: auto-set from the selected map (`DetectMapType`, L:855-874) |
| DropCol_Maps | TKMDropColumns, bsMenu, DropCount 19, header on | 10,110,250,20; DropWidth 460 (saves 850); hint back colour (87,72,37) when text is truncated | caption fntMetal; header fntOutline | default caption libx 542 "Select a map..." (libx 543 for saves) | host only; replaced by Label_MapName for guests and for RMG. Columns for maps: fav-star col0 (offset 0, no sort title), name (offset 20, header libx 287), players "#" (320), size (350, libx 288); the shown part when closed is columns 1 and 2? no, `[False,True,True,True]`: name, # and size are shown, favourite star hidden (L:2015-2022). Header click sorts; search on column 1 (L:576-586, 2374-2439). Saves: columns File (0, libx 318), # (290), Time (320, libx 293), Date (400, libx 770), Map name (540, libx 1382), Version (760, libx 1384) (L:2070-2073) |
| Label_MapName | TKMLabel | 10,110,250,20 | fntMetal, left | map name wrapped in lobby colour, or libx 540 "None", or an error text; for RMG fixed "Randomly generated map" | visible for guests, and for host in RMG mode (L:588, 2594-2680, 2060) |
| Panel_SetupMinimap + MinimapView | TKMPanel / TKMMinimapView | panel 0,135,270,200; view 39,4,191,191 | - | - | shows start locations (clickable: sets own start location, same rule as the location dropdown, L:2110-2127); hidden when no valid map; for saves the minimap of the chosen location (L:2511-2525). Tints: hand colour = player flag colour, semi-transparent `$7F000000` when unassigned; team numbers drawn per hand (L:1906-1966) |
| Panel_SetupTransfer | TKMPanel (hidden unless map missing) | 0,135,270,200 | - | - | replaces the minimap while the map is missing (L:596-600, 2682-2708) |
| Button_SetupDownload | TKMButton bsMenu | 10,0,250,30 | default | libx 736 "Download" | hidden after click (L:597, 1175-1181) |
| PercentBar_SetupProgress | TKMPercentBar | 10,0,250,24 | fntGame | `Nkb / Mkb` | download progress (L:599, 2850-2862) |
| Button_TabDesc / Button_TabOptions | TKMButton bsMenu | 10,339,125,20 / 135,339,125,20 | default | libx 559 Description, 560 Options | only visible in compact mode (main height < 660) (L:603-608, 984-1000) |
| Panel_SetupDesc | TKMPanel | 0,339 (or 364),270,218 | - | - | height = Panel_Setup.Height - top - difficulty - 144 - 7 in stacked mode, else mainHeight-415 (L:953-976) |
| Memo_MapDesc | TKMMemo bsMenu | 10,0,250,218 (-30 when readme button shown) | fntGame, word wrap, item height 16 | map big description; for saves: title with time, timestamp, and warning lines in the save colours (L:2641-2648) | scrolls; anchors left,top,bottom |
| Button_SetupReadme | TKMButton bsMenu | 10,193,250,25 | default | libx 825 "View Readme PDF" | only when the map has a readme PDF; failure writes chat line libx 826 (L:618-621, 1184-1188) |
| Panel_SetupOptions | TKMPanel | 0,574,270,144 (+27 with difficulty) | - | - | bottom-anchored |
| Panel_Difficulty | TKMPanel | 0,0,270,27 | - | - | hidden unless the map or save has difficulty levels (L:626-632, 2550-2589) |
| Label_Difficulty | TKMLabel | 10,4 | fntMetal, left | libx 1233 "Difficulty" | - |
| DropBox_Difficulty | TKMDropList bsMenu | 130,2,130,20 | fntMetal | default caption libx 1173; rows libx 1174 Easy, 1358, 1359, 1175 Normal, 1176 Hard, 1360, 1361 (only the levels the map defines; default Normal) | host only, valid map only; shows the save's single level read-only (L:629-631, 2528-2547) |
| Panel_GameOptions | TKMPanel | 0,0 (or difficulty height),270,150 | - | - | - |
| TrackBar_LobbyPeacetime | TKMTrackBar | 10,0,250, range 0..120 | caption default (metal) | libx 574 "Peacetime (minutes)" | step 5; host only; disabled when the map blocks peacetime (coop) and forced to 0; range limited by the room filter for new games (L:635-639, 1663-1666, 2602-2604) |
| TrackBar_SpeedPT | TKMTrackBar | 10,46,250, 1..16, ThumbWidth 45 | - | libx 548 "Game speed (PT) [real]"; thumb text `x1.25` etc | enabled only when peacetime > 0 and host (L:641-647, 2605) |
| TrackBar_SpeedAfterPT | TKMTrackBar | 10,90,250, 1..16, ThumbWidth 45 | - | libx 549 "Game speed [real]" | host only (L:649-653) |

Speed value = 1 + (pos-1)*0.1, up to x2.5 (L:1601-1610). All three send `UpdateGameOptions` on change (L:1153-1172).

## 6. Chat area (Panel_Lobby level)

| Widget | Type | Rect | Font | Behaviour |
|---|---|---|---|---|
| Memo_Posts | TKMMemo bsMenu | 30, Panel_Players.bottom+5, 690, to y=694 | fntArial; word wrap; indent after newline (so players cannot fake system lines); auto scroll down | shows `gChat.Messages`, coloured player names with markup `[$RRGGBB]text[]` (L:541-545, 883-891) |
| Button_Post | TKMButtonFlat | 30,696,w 22 high, width = max(80, caption width+10) | fntGrey, caption offset Y -11 | caption = recipient: libx 578 "All", 579 "Team" (green `$66FF66`), 794 "Spectators" (green), or the whisper target's coloured nickname; click opens PopUpMenu_Chat above it (L:547-551, 750-766, 814-845) |
| Edit_Post | TKMEdit | x = button right + 4, y 696, w = memo width - button width - 4, h 22 | fntArial; ShowColors on | outline off for All, green outline (Team/Spectators) or `$FF00B9FF` outline (whisper) (L:553-558, 772-803). Enter posts, Up/Down walk the history (L:2759-2790); whisper to a player who left: system line libx 1025 and reset to All (L:2794-2830) |
| PopUpMenu_Chat | TKMPopUpMenu width 140 | shown at (button left, button top - menu height) | - | items: All; Team only if on a team; Spectators only if spectator; one item per other connected, non-dropped human (coloured nickname). Drag-select mode `pmActOnMouseDownNMove` (L:675-683, 814-845) |

## 7. Host-only popups and menus

| Popup | Contents / geometry | Source |
|---|---|---|
| PopUpMenu_Host | width = widest of libx 557 Kick, 556 "Ban from this lobby", 779 "Promote to host", 1094/1095 Mute/Unmute in fntGrey + 10; items Kick, Ban, Promote, Mute/Unmute; shown at (flag left, flag bottom); closes itself when the target leaves | L:686-699, 1287-1317, 1900-1901 |
| PopUpMenu_Joiner | same width rule over Mute/Unmute; single item toggling mute | L:701-707 |
| Panel_Settings ("Room settings", host only, button libx 554) | centred 400x350 at 362,250; screen-wide dimming bevel (-2000,-2000,5000,5000); stretched rxGuiMain #15 frame at (-20,-75, 440x440); bevel 0,0,400,343; title libx 554 (fntOutline, centre, 20,10,360); labels libx 552 "Description" (20,50) and 553 "Password" (20,100) in fntOutline centred; Edit_Description 20,70,360,20 fntGrey max 60 chars; Edit_Password 20,120,360,20 fntGrey, ASCII only; Checkbox "Remember this password" libx 1096 (20,153,380,30; hint libx 1592); buttons (bsMenu, h30): Reset bans libx 768 (20,180,360), Use last password libx 1097 (20,220,360; enabled only if a last password exists), Ask to press Ready libx 1190 (20,260,360; enabled when a valid map or save is chosen and not everyone is ready), OK libx 550 (20,300,175), Cancel libx 551 (x=210,300,175). Enter = OK, Esc = Cancel. Cooldowns 1 s for Reset bans and Ask-ready | L:711-745, 2951-2985, 1031-1047, 2166-2174 |
| RMG settings (`TKMMapEdRMG`) | shown when "Random map" is selected; a map-editor window reused (class in `KM_GUIMapEdRMG`). Not read. Esc hides it | L:668-669, 2054-2064, 1036-1037 |

Kick/ban menus raise no confirmation dialog: the click acts immediately (L:1229-1238).

## 8. Bottom buttons

| Widget | Type | Rect | Text | Behaviour |
|---|---|---|---|---|
| Button_Back | TKMButton bsMenu | 30,723,220,30 | libx 544 "Quit lobby" | leaves: announces disconnect, returns to the server list page (L:655-657, 1050-1059) |
| Button_ChangeSettings | TKMButton bsMenu | 265,723,220,30 | libx 554 "Room settings" | host only; hidden for guests (L:659-661, 1130, 1147) |
| Button_Start | TKMButton bsMenu | 500,723,220,30 | host: libx 547 "Start!", or libx 1377 "Try to start" when start is possible with a warning; guest: libx 545 "Ready" / 546 "Not ready" toggle | host: enabled only when start is allowed; guest always enabled (L:663-666, 1984-1991, 2909-2948, 1121-1139) |

## 9. Lifecycle and state (Observable)

- Entering as host: radio index 0, start disabled, host-only controls enabled (L:1111-1131). As joiner: radio, drop,
  difficulty, trackbars and the three checkboxes disabled; map name label instead of the dropdown (L:1132-1148).
- Host reassignment turns a joiner page into the host page keeping chat and maps (L:2712-2735).
- Disconnect or kick: error sound, back to the server list with the reason text (L:2841-2847).
- Default game options: peacetime 0, speeds x1 (L:1102-1106).
- Spectator seats and divider reflow whenever the player list changes (L:342-396).

## 10. Mapping to existing project UI (`src/ui/include/kr/ui/widgets.hpp:79-96`)

Existing `ControlKind`: Panel, Image, Button, Bevel, Label, PercentBar, ImageStack, Frame, TrackBar, ColumnList,
Radio, Dropdown, Checkbox, Chart, Memo, Minimap; plus `edit_box.hpp`, `column_list.hpp`, `popup.hpp`.

| Remake control | Project equivalent | Gap |
|---|---|---|
| TKMPanel, Bevel, Label, Image, Button, ButtonFlat, PercentBar, TrackBar, Checkbox, Radio, Memo, MinimapView | exist | Memo needs coloured markup `[$RRGGBB]` and Arial font (verify); Minimap needs clickable start locations with hand colours and team numbers (verify) |
| TKMDropList (single column) | `Dropdown` (`DropState`, widgets.hpp:263-275) | needs per-row grey colour, DropCount, tag per item; has swatch support |
| TKMDropColumns (multi-column drop, "All" column, sort header, favourites) | missing | new widget on top of `ColumnList`; the slot dropdown with its second "All" column and the map list are the two users |
| TKMPopUpMenu (flag menu, chat recipient menu) | missing | small new popup, drag-select |
| TKMEdit with outline and colour markup | `EditBox` | outline colour and markup display to be checked |
| Whole-page anchors/resize (compact tabbed mode) | `Anchors` exists | the compact mode needs a height-driven layout switch |

## 11. Proposed slices (read/write lines are rough estimates; fixed ~88k plus ~40k build per agent)

| Slice | Content | Read / write | Depends on |
|---|---|---|---|
| L1 | Widget kit gaps: `DropColumns` (multi-column drop with "All" column) and `PopUpMenu`, plus Memo markup and Edit outline if missing | 900 / 600 | none |
| L2 | Lobby page shell: server name, bottom buttons, host/guest enable rules, back to server list, room-settings popup (Panel_Settings) with static data | 500 / 450 | L1; host/join windows slice of part 1 |
| L3 | Players panel: 14 rows, spectator divide, checkboxes, flag, ready, ping, colour/team/location/slot dropdowns driven by a lobby view-model (no network) | 800 / 700 | L1; view-model fed by net slice 7.3 |
| L4 | Setup panel: map type radio, map/save list drop, minimap, description memo, options trackbars, difficulty, compact tab mode | 800 / 650 | L1; map scanner and save catalog (exist in `menu`); host selection command needs 7.3/7.6 |
| L5 | Chat panel: memo, recipient button and menu, edit with history and colours | 400 / 350 | L1; chat transport in 7.3 |
| L6 | Player menus (kick, ban, promote, mute), download progress bars, file-transfer UI, RMG popup (largest unknown) | 600 / 500 | 7.3 (kick/ban, host reassign), 7.6 (file transfer, RMG) |

The UI slices can land with a fake lobby state; wiring to the network follows in 7.3 and 7.6.

## 12. Not covered (remaining work; for a follow-up researcher)

- Control-class defaults: DONE in `controls.md` (button, bevel, percent bar and column box were already in
  `docs/research/kam-remake/gui-widgets.md` and `campaign-ui-widgets.md`; check box, radio, track bar, drop boxes,
  list rows, scroll bar, popup menu, edit added). `fntArial` is a Remake-added `arial.fntx` (gui-fonts.md:75). Still
  open: Memo.Add markup, ScrollPanel rules, sprite pixel sizes, TKMNumericEdit (see controls.md section 6).
- `TKMMapEdRMG` panel layout: DONE in `lobby-rmg.md` (MP variant; English strings and column-1 y values open).
  Correction to section 7 row "RMG settings": the panel is 830x560 centred, not a map-editor popup size.
- Net rules (`KM_Networking`, `KM_NetRoom`: who may change what, host vs guest, can-start): see `lobby-rules.md`.
- Server-side behaviour (`KM_Networking`, `KM_NetRoom`): can-start rules (`CanStart`), `CanTakeLocation`, colour
  assignment, and chat modes (`KM_Console.pas`): needed by 7.3. Start validation is already in
  `docs/research/kam-remake/match-lobby.md:43-52`.
- Peacetime range conflict: RESOLVED. 0..120 is right (L:635, trackbar clamps to its min..max,
  `KM_ControlsTrackBar.pas:137-142`); the 300 at L:1165 is an unreachable defensive clamp. `match-lobby.md` fixed.
- Row "RMG settings (TKMMapEdRMG)" in section 7: now see `lobby-rmg.md`.
- Corrections to check: the map list "shown when closed" flags `[False,True,True,True]` mean the favourite column is
  hidden in the closed box (L:2021); the first mention in the DropCol_Maps row above is garbled and should be read
  this way.
- No changelog entry after r16397 was checked for these widgets.
