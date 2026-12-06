# B-039b mapping: hungry-group notice in a message LOG panel (Remake r16397)

Supersedes the game-side part of `mapping.md` (§3 item 3, §4 B-039b): that note assumed E3's script window; "Attention" 1, 3, 5
of it (text from the game libx not `m_missionTexts`, `kind` per item, no Go to in E3's window) are why the log panel is a
separate panel and entry list. Remake sources: `D:\Projekty\kam_remake_ref\src` (c24539f; Changelog 17-21 touches nothing
here, so all holds for r16397). Tags: **O** Observable, **I** Internal. Paths relative to `src\` for the reference.

Owner decisions (brief): the notice goes to a log panel; a row click selects the group and centres the camera; only the local
human hand gets entries; the last 8 entries are kept. Assumed sim event: `TroopHungry{hand, group}` (B-039a).

## 1. Remake research

### 1.1 Opening, strip and unread flash
| Fact | Tag | Source |
|---|---|---|
| Log icon `Image_MessageLog`: sprite **495**, 30 x 48, left `TOOLBAR_WIDTH` (224), top `Panel_Main.Height - 48` (minus 96 in MP/spectate), anchors left+bottom, HighlightOnMouseOver, hint TX 354 "Message log", OnClick MessageLog_Click, **hidden until the first log message exists** | O | gui/KM_InterfaceGamePlay.pas:1142-1147, 4301-4305 |
| Shown once `CountLog > 0` in SP/MP (not spectate); then `UpdateMessageImages` re-places the strip | O | :4301-4305 |
| Unread flash: icon highlight on while the panel is closed AND unread exist, toggling `not (aGlobalTickCount mod 10 < 5)` | O | :4306-4307 |
| Unread = `ReadAtCount < CountLog`; opening the panel (MessageLog_Update) sets `ReadAtCountLocal = CountLog`, so opening marks all "seen" for the flash only | O | game/notifications/KM_MessageLog.pas:147-156, KM_InterfaceGamePlay.pas:2211-2212 |
| Click on the icon: open -> `MessageLog_Update(True)`, close allies/chat/script window, show panel, scroll to bottom (`TopIndex := RowCount`), play `sfxMessageOpen`; click while open -> hide + `sfxMessageClose` | O | :2058-2078 |
| Close image click -> hide + `sfxMessageClose`; Esc closes (order: join menu, script message, options, chat, allies, **log**, then back) with no sound (Sender nil) | O | :2081-2086, 3338-3361 |
| Space (kfCenterAlert): centres on the newest alert, else on the newest unread jump-able log message of the last 8 (`MessageLog_ShowMessage(I)`) | O | :3147-3167 |
| Script icons (491/492/493 stack) shift up 48 per present item below: log icon (when visible), chat, allies. Log icon always sits lowest | O | :2419-2432 |
| Mutual exclusion: opening a script message closes the log (`MessageLog_Close`), opening the log closes the script window (`Message_Close`) | O | :1629, 2071-2072 |
| Panel does not auto-open; no pause | O | :2058-2078 |

### 1.2 Lossless widget table (visible widgets, `Create_MessageLog` :1292-1322; `H = 20*8+2 = 162`)
Panel_Main is the full-window root (UI pixels, no scale in the table). Parent column below.

| # | Widget | Type | Parent | Box (x, y, w, h) | Anchors | Background / sprite | Font / colour / align | Notes |
|---|---|---|---|---|---|---|---|---|
| 1 | Panel_MessageLog | TKMPanel (hidden at create) | Panel_Main | x 224, y `Height - (H+65+20)` = `Height - 247`, w 600, h 247 | left, bottom | none (container) | - | :1298-1300 |
| 2 | scroll image (unnamed) | TKMImage | #1 | 0, 0, 600 x 500 | default (left, top) | rxGui **409** (drawn at its own size from the corner, not clipped to 247) | - | same sprite as E3 window, :1302; our `kMessageScrollSprite`/`kMessageScrollHeight` already 409/500 |
| 3 | Image_MessageLogClose | TKMImage | #1 | 524, 24, 32 x 32 (`600-76`) | top, left | rxGui **52** | - ; HighlightOnMouseOver; hint TX 173 (TX_MSG_CLOSE_HINT); OnClick MessageLog_Close | :1304-1308; same geometry as our `kMessageCloseBox` |
| 4 | ColumnBox_MessageLog | TKMColumnBox | #1 | 45, 60, **510 x 162** (`600-90`, H) | `AnchorsStretch` (all four) | none: `BackAlpha 0`, `EdgeAlpha 0` (no bevel) | box font **fntGrey** (cell text font; header font fntOutline unused); `ShowHeader False`; `HideSelection True`; `HighlightOnMouseOver True`; `ItemHeight 20` | :1310-1319; 2 columns `['Icon','Message']`, offsets `[0, 25]`; 8 rows pre-added; Remake ColumnBox always creates a 20 px scroll bar to its right (not visible: 8 rows * 20 = 160 <= 162) |
| 5 | rows (8 slots, bottom-aligned? no: top-aligned from slot 0, empty slots blank) | TKMListRow | #4 | row i at list y = 20*i | - | - | see §1.3 | filled by MessageLog_Update :2158-2213 |

Column box paint rules (controls/KM_ControlsList.pas, Internal-by-class but fully Observable in result):
- Cell geometry: `COL_PAD_X = 4` (:230), text top = `Y + TXT_PAD_Y + (itemHeight - textHeight) div 2`, `TXT_PAD_Y = 2` (:231; the one at :58 is another class) (:2038-2042).
- Column 0 (icon): picture drawn at `x = box.x + 4 + 0`, `y = rowY + 1`, width `availWidth = col1.offset - col0.offset - 4 = 21`, height `itemHeight` (20), via `WritePicture` with the cell colour and `0.4` lightness while the row is hovered (:1995, 2002-2009).
- Column 1 (text): left aligned (default `taLeft`, :1627) at `x = box.x + 4 + 25`; width `PaintWidth - 4 - 25 - 4` (last column, :1993) = 477; font `fColumns[I].Font` = box font **fntGrey**; no wrap shown in code (single line `WriteText`; clipping of long text not verified).
- Hover: colour switches to the cell's `HighlightColor` when the mouse is over the row (`HighlightOnMouseOver and fMouseOverRow = aIndex`) (:2028-2032).
- `HideSelection True`: no selection shape; clicking does not select visibly.
- The paint is clipped to the box (`SetupClipY`) (:2072).

### 1.3 Row content, order, colours
| Fact | Tag | Source |
|---|---|---|
| Rows are the **last 8** entries (`MAX_LOG_MSGS = 8`), oldest first, newest last (row 7 when 8 exist); older entries stay in the list, unreachable. Fewer than 8: rows 0..n-1 used, the rest blank (`MakeListRow(['',''], -1)`, tag -1 = not clickable) | O | KM_InterfaceGamePlay.pas:24, 2169-2209, 2145-2148 |
| Row tag = the entry's absolute log index | I | :2176 |
| Cell 0 icon: kind group -> rxGui **588**; every other kind -> **587** (house/text) | O | :2180, 2194 |
| Cell 1 text: `gResTexts[textId]` from the **game** libx, resolved at display time: for hungry TX **180** | O/I | KM_MessageLog.pas:122-125; KM_TextIDs.inc:195 |
| Group row colours (cell 1): unread `clMessageUnitUnread = icGoldenYellow = $FF00B0FF`, hover `icRoyalYellow = $FF4AC7FF`; read `icDarkGoldenRod = $FF0080B0`, hover `icAmberBrown = $FF006797`. Colour constants are ABGR (Delphi `$AABBGGRR`): $FF00B0FF = R 255, G 176, B 0 (gold); $FF4AC7FF = R 255, G 199, B 74; $FF0080B0 = R 176, G 128, B 0; $FF006797 = R 151, G 103, B 0 | O | :2178-2190; common/KM_Defaults.pas:1014-1017, 1044-1047 |
| House/other rows: unread white `$FFFFFFFF`, hover `$FFC7C7C7`; read `$FFA0A0A0`, hover `icGray $FF808080` | O | :2192-2205; KM_Defaults.pas:989 |
| Icon cell colour is the default white `$FFFFFFFF` (MakeListRow sets it for all cells; only cell 1 recoloured), so the 588 sprite is drawn untinted | I | controls/KM_ControlsList.pas:378-391 |
| The list refreshes when new messages exist or the panel opens; a new message clears `ItemIndex` | I | KM_InterfaceGamePlay.pas:2162-2167, 4309-4310 |

### 1.4 Click behaviour, read state, sound
| Fact | Tag | Source |
|---|---|---|
| `OnCellClickShift`: ignores clicks below the last row and rows with tag -1; `aHandled := True`; `MessageLog_ShowMessage(id, ssLeft in Shift)` | O | KM_InterfaceGamePlay.pas:2141-2153 |
| **Left click**: mark the entry read (local at once, GIP command for MP sync), then for kind group: find the group by UID among the spectated hand's groups; if found AND `IsSelectable` -> `loc := G.Position` (= `fMembers[0].Position`, current), `SelectUnitGroup(G)`, `UpdateSelectedObject`; **if not found, `loc` stays the stored tile** (the position at message time); then `fViewport.Position := KMPointF(loc)` -> centre on the group tile (no smooth scroll, no zoom change). The panel stays open; list refreshed | O | :2089-2138; units/KM_UnitGroup.pas:593-599 |
| **Right click**: mark read only, no jump, no selection | O | :2152 (`aJumpToLoc = ssLeft`), Changelog.txt:1443 |
| Read state is per row (`IsReadGIP or IsReadLocal`), saved per entry; changes row colour only. Panel icon flash uses the separate `ReadAtCount` | O | KM_MessageLog.pas:116-119, 147-156 |
| Horn: `sfxMessageNotice` gain **2** when the hand is the local spectator hand and `IsNormalGame`; not for a Lost hand (ShowMessage returns first) | O | game/KM_Game.pas:1696-1707 |
| `sfxMessageNotice` within 100 ms of the previous is dropped | O | media/KM_Sound.pas:404-418 |
| Panel open/close sounds: `sfxMessageOpen` / `sfxMessageClose` (our ordinals 31 / 32, `playMessageWindow`) | O | KM_InterfaceGamePlay.pas:2063, 2076, 2085 |
| The list is stored per hand and saved in the hand (kind, loc, text id, UID, read flag; `ReadAtCountGIP`) | I | KM_MessageLog.pas:98-106, 167-176 |

### 1.5 Interaction with E3's strip (script icons) on the same column
- Remake column from bottom: [allies] [chat] **log icon** then script icons going up (:2423-2431). SP shows the log icon only.
- Our E3 `PanelUi::showMessages` places icon cell `i` at `height - 48 - 48*i` with no offset (panel_ui.cpp:348), so when the
  log icon appears it must **push the script stack up by 48** (new parameter or an offset applied in `showMessages`).
- Opening a script message closes the log panel and vice versa; Esc closes script message first, then (further down the
  chain) the log. In our `phaseInput` Esc is `messageEsc` for the script window only (match_screen.cpp:216-231): add the
  log after it (and before `backMenuPage`).
- Script icons are 491/492/493; the log icon is 495. (495 is also `mkQuill`'s stack sprite, unrelated.)
- Our `kMessageIcons = 33` (panel_ui.hpp:251) is unaffected.

## 2. Our code

### 2.1 E3 message strip and window (verbatim, panel_ui.hpp:247-274)
```
inline constexpr std::int32_t kMessageIcons = 33;
inline constexpr std::int32_t kMessageIconSprite = 491; // a script text message
inline constexpr std::int32_t kMessageIconWidth = 30;
inline constexpr std::int32_t kMessageIconHeight = 48;
inline constexpr std::int32_t kMessageWindowWidth = 600;
inline constexpr std::int32_t kMessageWindowHeight = 190;
inline constexpr std::int32_t kMessageScrollSprite = 409;
inline constexpr std::int32_t kMessageScrollHeight = 500;
inline constexpr ui::Box kMessageTextBox{47, 58, 432, 112};
inline constexpr ui::Box kMessageDeleteBox{490, 74, 100, 24}; // Go to is never shown, so Delete moves up
inline constexpr ui::Box kMessageCloseBox{524, 24, 32, 32};
inline constexpr std::int32_t kMessageCloseSprite = 52;
inline constexpr std::uint32_t kMessageCloseHintText = 173;
struct MessageAction { enum class Kind : std::uint8_t { Open, Remove, Close, Delete }; Kind kind; std::size_t slot; };
```
Construction (panel_ui.cpp:121-142): icons are `addImage({}, gui(kMessageIconSprite))`, `interactive = true`, `anchors = {true,false,false,true}`, hidden; root `addPanel({})` hidden; scroll `addImage({0,0,600,500}, gui(409), root)`; label `addLabel(kMessageTextBox, {}, FontId::Antiqua, root)` with `wrap`; Delete `addGameButton`; close `addImage(kMessageCloseBox, gui(52), root)` `interactive`, hint `m_texts.text(173)`.
Per-frame placement (panel_ui.cpp:343-359): icon box `{kPanelWidth, height - 48 - 48*cell, 30, 48}`, `lightness = 0.4F` for the open one; root box `{kPanelWidth, height - 190, 600, 190}`, `visible = open.has_value()`; `height` is the logical window height.
Clicks (panel_ui.cpp:760-770): icon -> `MessageAction{Open/Remove, slot}`, close/delete images -> actions; read by `takeMessageActions()` (panel_ui.hpp:373) and applied in `MatchScreen::applyMessageActions` (match_screen.cpp:151-190) with `playMessageWindow`. Hit-test: while the window is visible the pointer over it is captured (panel_ui.cpp:722-731); the log panel needs the same.
`PanelUi` exposes `texts()` (panel_ui.hpp:455, `data::LocalizedTexts`, **the game libx**; `text(id)`, `text(id, arg)` at localized_texts.hpp:33,36).

### 2.2 Where the panel and the entry list live (decision for the implementer; all game/ui layer)
| Piece | Place | Why |
|---|---|---|
| Entry list (8 entries, per local hand, view state: `{group id, tile, text id, read}`) | new `src/game/src/notice_log.hpp/.cpp`, a sibling of `MessageStack` (`message_stack.hpp`, "view state only", not saved), owned by `MatchScreen` (next to `m_messages`, match_screen.hpp:156) | the sim's `logs` is script messages only and `EventState::isValid` bounds it (mapping.md §2.2); events are presentation, sim is not touched |
| Fed by | `session.frameEvents()` in `MatchScreen::phaseEvents` (match_screen.cpp:433-458): for each `sim::TroopHungry` whose hand == `m_input.localHand()` and `world.handOutcome(hand) != Lost` -> push entry; `frameEvents` spans all ticks of the frame (game_session.hpp:162-164) | same path `onEvents`, `m_alerts.onFrame`, `onFrame` already use |
| Panel widgets + log icon | `PanelUi` (panel_ui.hpp/.cpp): new `showNoticeLog(...)` called next to `showMessages` (match_screen.cpp:259) and `takeNoticeActions()` next to `takeMessageActions()` | one place builds all message widgets |
| Row list | the existing `ui::ColumnList` control (widgets.hpp:89, `addColumnList`, state `ui::ColumnListState` in column_list.hpp:40-92) | has `rowHeight`, `showHeader`, `columns[offset, align]`, `icons[]` per cell, `ListRow.key`; **gaps vs Remake** (verified by reading `UiTree::drawColumnList`, widgets.cpp:1007-1082): body bevel is hard-coded `drawBevel(..., 1.0F, 0.5F)` (:1060) (needs 0/0), selection fill always drawn for the selected key (no `HideSelection`), no per-row text colour / hover colour, no hover-lift on icon, no right-click event (`UiListSelect`, `UiClick` carries the button but list rows report through the list's own select). Either extend `ColumnListState` (per-row colour, `hideSelection`, bevel alphas, hover highlight; owner `ui` module slice) or compose rows from `addImage` + `addLabel` (clickable `interactive` image rows give a left/right click like the script icons, no ui change, 8 fixed rows) |
| Entry resolution on click | game layer: look up `world.groups()` by id; if alive and selectable: `GameInput::select(GroupSelection{id, members.front()})` (game_input.hpp:100-104) + `centreCamera(tile.x + 0.5, tile.y + 0.5, map)` (game_input.hpp:130, game_input.cpp:322-326); else centre on the stored tile only | |
| Horn | `m_sound->playMessageNotice()` default gain 2.0 (sound_director.hpp:87); the 100 ms limiter is inside (sound_director.cpp:354-358). Prefer the SoundDirector event branch (sound_director.cpp:511-517 already handles `HouseUnstaffed`/`HouseExhausted`/`WareOrderCompleted` with the local-hand + not-Lost rule); add `TroopHungry` there, and keep the list in MatchScreen without a second horn |
| Text | `m_ui->panel().texts().text(180)` (game libx; same accessor as match_screen.cpp:251), resolved at display time like Remake (KM_MessageLog.pas:122-125), not `m_missionTexts` (match_screen.cpp:257) |

### 2.3 The existing select-and-centre mechanic
- `GameInput::cycleHouse` (game_input.cpp:272-320): picks the next house of the type, `selectHouse(id)` and
  `centreCamera(entrance + 0.5, y + 0.5, map)`; used by the statistics page's per-type click. No group equivalent exists
  today (grep `selectGroup`/`jumpTo` in `src/game` finds none).
- Primitives to reuse: `GameInput::select(const GroupSelection&)` (game_input.hpp:99-104: sets group, clears house/unit,
  keeps join mode) and `centreCamera(float tileX, float tileY, const MapRect&)` (game_input.cpp:322-326: sets camera centre
  and clamps). `GroupSelection{group, member}` is in unit_pick.hpp:93-98; `follow-split` uses `members.front()` as the shown member (game_input.cpp:192).
- Remake's selection uses `G.Position = fMembers[0].Position` (units/KM_UnitGroup.pas:593-599): our `group.members.front()`'s tile.
- `validateSelection` already drops a dead group (game_input.hpp:81-84), so selecting then losing it is handled.

### 2.4 How game events reach the UI
Sim -> `GameSession::advance()` collects `m_frameEvents` (+ ticks) -> `MatchScreen::phaseEvents()` after the ticks
(match_screen.cpp:433-458) -> `m_input.onEvents`, `m_messages.sync`, `SoundDirector::onFrame`, `AlertTracker::onFrame`.
Presentation state is not saved or hashed (game_session.hpp:162-164). So the notice list is empty after a load
(Remake saves it, KM_MessageLog.pas:167-176): see questions.

### 2.5 Unchanged by this slice
Sim (B-039a): timer, `TroopHungry{hand, group}`, scenario vocabulary. No save-version change from B-039b if the list is view state only.

## 3. Verbatim excerpts (reference; line numbers as read)

KM_InterfaceGamePlay.pas:1296-1321 (panel and list creation):
```
H := 20 * MAX_LOG_MSGS + 2; // +2 for some margin at the bottom
Panel_MessageLog := TKMPanel.Create(Panel_Main, TOOLBAR_WIDTH, Panel_Main.Height - (H + 65 + 20), 600, H + 65 + 20);
Panel_MessageLog.Anchors := [anLeft, anBottom];
  TKMImage.Create(Panel_MessageLog, 0, 0, 600, 500, 409);
  Image_MessageLogClose := TKMImage.Create(Panel_MessageLog, 600 - 76, 24, 32, 32, 52);
  Image_MessageLogClose.Anchors := [anTop, anLeft];
  Image_MessageLogClose.HighlightOnMouseOver := True;
  ColumnBox_MessageLog := TKMColumnBox.Create(Panel_MessageLog, 45, 60, 600 - 90, H, fntGrey, bsGame);
  ColumnBox_MessageLog.AnchorsStretch;
  ColumnBox_MessageLog.SetColumns(fntOutline, ['Icon', 'Message'], [0, 25]);
  ColumnBox_MessageLog.ShowHeader := False;
  ColumnBox_MessageLog.HideSelection := True;
  ColumnBox_MessageLog.HighlightOnMouseOver := True;
  ColumnBox_MessageLog.ItemHeight := 20;
  ColumnBox_MessageLog.BackAlpha := 0;
  ColumnBox_MessageLog.EdgeAlpha := 0;
  ColumnBox_MessageLog.OnCellClickShift := MessageLog_ItemClick;
```
KM_InterfaceGamePlay.pas:2105-2135 (left click on a group row):
```
if aJumpToLoc then begin
  loc := msg.Loc;
  case msg.Kind of
    mkGroup: begin
      G := gHands[gMySpectator.HandID].UnitGroups.GetGroupByUID(msg.EntityUID);
      if (G <> nil) and G.IsSelectable then begin
        loc := G.Position; SelectUnitGroup(G); UpdateSelectedObject; end;
    end;
  end;
  fViewport.Position := KMPointF(loc);
end;
```
KM_InterfaceGamePlay.pas:2174-2190 (row build for a group):
```
for I := Max(CountLog - MAX_LOG_MSGS, 0) to CountLog - 1 do
  newRow := MakeListRow(['', MessageLog[I].Text], I);
  if Kind = mkGroup then begin newRow.Cells[0].Pic := MakePic(rxGui, 588);
    if IsRead then begin Color := clMessageUnitRead; HighlightColor := clMessageUnitReadHL end
    else begin Color := clMessageUnitUnread; HighlightColor := clMessageUnitUnreadHL end
```
KM_Game.pas:1696-1707 (ShowMessage): Lost hand exits; `MessageLog.Add`; horn gain 2 for local hand in a normal game.

## 4. Size (lines)
- Read beyond this note: panel_ui.hpp message parts and showMessages (~60), panel_ui.cpp ctor + showMessages + click handling (~120), match_screen.cpp `applyMessageActions`/`phaseInput`/`phaseEvents` (~200), message_stack.hpp/.cpp (~100), sound_director.cpp event branch (~30), game_input.hpp/.cpp select + centre (~40), ColumnList draw/hit (widgets.cpp:1007-1130, ~120), tests CMake (~20) = ~690.
- Write: notice list class (~90), PanelUi widgets + log icon + actions (~140), MatchScreen wiring + Esc/exclusion/Space-less (~80), `showMessages` offset for the stack (~15), optional ColumnList extension in `ui` (~80), sound branch (~10), docs (~20) = ~350 (~430 with the ColumnList extension).
- Over ~100k budget when combined with a ColumnList extension: **split**
  - B-039b1 (sonnet, game): notice list class + log icon (495) + panel with composed rows (image + label per row, 8 fixed), left/right click, select+centre, exclusion with E3, Esc, stack offset +48, horn; read ~450 / write ~270.
  - B-039b2 (sonnet, ui, optional): ColumnList extension (per-row colour, hover, hide selection, transparent bevel, right click) to replace composed rows; read ~200 / write ~90. Not needed for a faithful look if b1 composes rows.

## 5. Unclear points and questions for the owner
1. **Persistence**: events are not saved, so after a load the log is empty (Remake saves it per hand). Accept (the first notice repeats within 2400 ticks anyway since the timer is saved) or save the 8 entries in session view state (`setDeletedMessages` precedent, match_screen.cpp:173)?
2. **Event payload**: the brief says `{group, hand}`; Remake stores the group's tile as a fallback when the group is gone at click time (KM_InterfaceGamePlay.pas:2107-2134). Add `tile` to `TroopHungry`, or just do nothing when the group is dead? (recommend: ignore the click for a dead group; simpler, no tile in the event.)
3. **Right click**: Remake marks read only. Keep (it also changes the colour), or omit right click and mark a row read on the left click only? (recommend keep: Observable.)
4. **Space key** centring on the newest unread notice (Remake :3147-3167) needs an alert tracker: include or leave to a later slice? (recommend leave.)
5. Sprite 587/588 sizes and the row text clipping are not verifiable here (GUI.rxx is binary); the implementer reads `UiAssets::spriteSize(gui(588))` and adopts Remake's 21 x 20 cell: draw at native size, left at x+4.
6. Entries of the hungry **group when more than 8 are present**: Remake keeps older ones unreachable; here the list simply drops the oldest (the unread flash then compares counts; a drop-oldest ring with a `newSinceOpen` counter reproduces it).
