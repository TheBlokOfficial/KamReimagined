# Wiadomości misji i alerty w grze (R0, EN)

Scope: how Remake shows script messages and house/troop notices to the player. Source: `D:\Projekty\kam_remake_ref` (`c24539f`); paths are relative to `src\`. **Post-r16397 changes:** `Changelog.txt:17-21` lists three entries (terrain brushes, replay without AI, animals); none touches messages, so everything below holds for r16397. Tags: **O** Observable, **I** Internal. Sprite sizes not read (GUI.rxx is binary); only indices known.

**Key point:** Remake has two separate lists. Script messages (`Actions.ShowMsg*`) go to the **message stack** of icons; house and troop notices go to the **message log** panel. Goals never produce messages.

## Q1. The list: placement, sprites, arrival, order, state

| Fact | Value | Tag | Source |
|---|---|---|---|
| Stack icon cell | 30 x 48 px at x = `TOOLBAR_WIDTH` (224), i.e. right of the side panel, bottom-left of the map view | O | `gui\KM_InterfaceGamePlay.pas:1151`, `common\KM_Defaults.pas:15` |
| Stack direction | Grows **upward** from the bottom: icon i has `Top = H - 48 - 48*i`; oldest at the bottom, newest on top | O | `KM_InterfaceGamePlay.pas:1152` |
| Offsets | Shifted up 48 per present item below it: log icon (when shown), chat button (MP), allies button (MP). Single player: log icon only, once it exists | O | `:2419-2432` |
| Capacity | Stack list unbounded; **33 icons drawn** (`MAX_VISIBLE_MSGS = 32`, indices 0..32); extras exist but have no icon | O | `:23,1689-1697` |
| Icon sprites (`rxGui`, GUI.rxx) | mkText (script) **491**, mkHouse **492**, mkGroup **493**, mkQuill (script load warnings) **495** | O | `game\notifications\KM_MessageStack.pas:86`, `game\KM_GameTypes.pas:26-31` |
| Other GUI sprites | message panel background **409**, close button **52**, log icon **495**, chat 494, allies 496; log rows: **587** (text/house), **588** (group) | O | `KM_InterfaceGamePlay.pas:1125,1136,1142,1266,1282,2180,2194` |
| New script message | Appended at top; icon appears instantly (no animation); **horn `sfxMessageNotice` at gain 4**; window does not open by itself, game keeps running | O | `:2047-2055` |
| Notice sound limiter | A `sfxMessageNotice` within 100 ms of the previous is dropped (avoids echo when many arrive together) | O | `media\KM_Sound.pas:404-418`, `:141` |
| Icon hover | `HighlightOnMouseOver`; the icon of the open message stays highlighted | O | `:1156,1620-1622` |
| Open | Left click on an icon: opens it, plays `sfxMessageOpen` (parchment), closes log/chat/allies. Left click on the already open icon closes it | O | `:1596-1604,1614-1634` |
| Close | Close icon (sprite 52) or Esc (Esc closes an open message before anything else) or click same icon; plays `sfxMessageClose` only for user-initiated close (Sender not nil) | O | `:1638-1652,3338-3345` |
| Delete | Delete button, or `kfDeleteMsg` key (acts as click on the button), or **right click on an icon** (no need to open). Items above shift down one slot; nothing is "read" - a message either is on the stack or is gone | O | `:1655-1676,3169-3170`, `Changelog.txt:1444` |
| Read/unread | **None on the stack**: opening does not remove it. Read state exists only in the log | O | `KM_MessageStack.pas:16`, `:1614` |
| Ordering | Insertion order, no sort, no merge of duplicates, no cap-drop | O | `KM_MessageStack.pas:121-126` |
| Persistence | Stack is saved with the interface (kind, text, loc, IsRead) - script text saved as the final string, not a text id; not issued in replays; a spectator gets only mkQuill | I | `:4140,4159`, `KM_MessageStack.pas:92-99`, `KM_InterfaceGamePlay.pas:2049-2050` |
| Who receives | `ShowMsg(hand, text)` shows only if `hand` is the local hand or -1 (all); it is a purely local GUI effect, **no check that the hand has Lost** | I/O | `scripting\KM_ScriptingActions.pas:2435-2444` |
| ShowMsgGoto variants | Same, with `Loc = (x,y)`; `Formatted` variants run `Format` over the text first | O | `:2473-2509` |

**Log (house/troop notices).** Separate path `TKMGame.ShowMessage` appends to the hand's `MessageLog` (saved in the hand, synced in MP), horn at **gain 2** (own hand, normal game only), and **dropped once the hand has lost** (`game\KM_Game.pas:1696-1707`). This is the only place the "no messages after defeat" rule applies; script messages bypass it. [mission-events.md](../../design/mission-events.md) line 76 should drop that rule for `message` or accept it as a deviation.

| Log fact | Value | Tag | Source |
|---|---|---|---|
| Log icon | Sprite 495, 30x48, hidden until the first log message exists; sits at the bottom of the column | O | `KM_InterfaceGamePlay.pas:1142-1147,4301-4305` |
| Unread flash | Icon highlight toggles every 5 of 10 UI ticks while unread messages exist and the panel is closed | O | `:4306-4307` |
| Panel | 600 wide, height `20*8+2 + 85` = 247, at x=224 bottom-left, background 409, close 52 at (524,24); a column box at (45,60), 510 wide, **row height 20**, fntGrey/outline, no header | O | `:1296-1321` |
| Capacity | **Last 8** messages shown (`MAX_LOG_MSGS = 8`); older ones stay in the list but are not reachable. List scrolls to the bottom (newest last) on open | O | `:24,2158-2210,2075` |
| Opening the panel marks all as "seen" for the flash (`ReadAtCount = count`), not each row as read | O | `:2211-2212`, `KM_MessageLog.pas:147-156` |
| Row read state | Row click: **left** = mark read + jump to the place (house: select + centre; group: select + centre); **right** = mark read only. Unread text white (`$FFFFFFFF`), read grey (`$FFA0A0A0`); group rows gold (unread `icGoldenYellow`, read `icDarkGoldenRod`) | O | `:2089-2152,2178-2204`, `common\KM_Defaults.pas:1044-1047`, `Changelog.txt:1443` |
| Space key | Centres on the latest alert, else on the newest **unread jump-able** log message within the last 8 | O | `:3147-3167` |

## Q2. The message window (script text)

| Fact | Value | Tag | Source |
|---|---|---|---|
| Panel | 600 x 190 (`MESSAGE_AREA_HEIGHT = 173+17`) at x=224, bottom of the map view; background sprite 409 (an unrolled scroll, edges transparent) | O | `gui\KM_InterfaceGame.pas:199`, `KM_InterfaceGamePlay.pas:1262-1266`, `Changelog.txt:2088` |
| Text | Label at (47,58) of the panel, **432 x 112**, `fntAntiqua`, left aligned, word wrap | O | `:1268-1269` |
| Go to button | (490,74), 100 x 24, `bsGame`, fntAntiqua, text TX 170 "Go to", hint TX 171; **visible only if `Loc <> (0,0)`**; sets viewport centre to Loc (no selection) | O | `:1271-1274,1625,1679-1682`, `KM_TextIDs.inc:184-185` |
| Delete button | (490,104), 100 x 24, TX 168 "Delete", hint 169; moves to y=74 when Go to is hidden; plays `sfxMessageClose` (not the click sound); deletes and closes | O | `:1276-1280,1632,1655-1664`, `KM_TextIDs.inc:182-183` |
| Close | Sprite 52 at (524,24), 32 x 32, hint TX 173 | O | `:1282-1286`, `KM_TextIDs.inc:187` |
| Mutual exclusion | Opening a message closes the log, chat and allies panels (and vice versa) | O | `:1627-1630,2069-2072` |
| No pause, no modality | Game keeps running with the message open; no auto-open, no auto-close, no timeout | O | `:1614-1634` |
| Highlights | An open message highlights houses it mentions (changelog) | O | `Changelog.txt:1991` (older entry; not verified in code) |
| Text source | Script passes ANSI text with `<$k>` (mission `.libx` index) and `<%k>` (game `.libx`) tags; `ParseTextMarkup` replaces them, `<$k>` first then `<%k>`; the result is final text. `ShowMsgFormatted`: parse, then `Format(text, params)`, then parse again. Unknown/negative ids stay as written | I | `res\KM_ResTexts.pas:333-372`, `KM_ScriptingActions.pas:2452-2457` |
| Markup in text | Font rules: `\|` is a line break, `[$BBGGRR]...[]` colour tags (digit order BBGGRR), word wrap carries the colour over - see [gui-fonts.md](gui-fonts.md) lines 115-137 | O | `gui-fonts.md:115-116,137` |
| libx format and fallback | [gui-texts.md](gui-texts.md) | - | - |
| Log text | `gResTexts[textId]` (game libx), resolved at display time; script text is resolved at issue time | I | `KM_MessageLog.pas:122-125` |

## Q3. Which kinds share which list, and what we already have

| Kind | Raised by | Goes to | Icon / Go to | Text id | Source |
|---|---|---|---|---|---|
| mkText | `Actions.ShowMsg`, `ShowMsgFormatted`, `ShowMsgGoto*` | **stack** (local, per call) | 491; Go to only if the script gave x,y | any `<$k>` | `KM_ScriptingActions.pas:2435-2509` |
| mkQuill | script load warnings and script errors | stack | 495 | plain text | `game\KM_Game.pas:697-699,1716-1719` |
| mkHouse | house "not occupied" (TX 179, per-type 966+), resource depleted, fisherman, "order completed" (TX 829) | **log** | row icon 587, Go to = select house | gameplay libx | `houses\KM_Houses.pas:968-993,1649,2380`, `KM_TextIDs.inc:193-194,1181` |
| mkGroup | troop hungry (TX 180) | **log** | row icon 588, select group | libx 180 | `units\KM_UnitGroup.pas:2000` |
| Goals | not a message: the goal-message code is commented out ("replaced by SCRIPT files") | - | - | - | `ai\KM_AI.pas:242-253`, [mission-goals.md](mission-goals.md) |
| Attack alerts | `KM_Alerts` (beacon 80 ticks, fight 50 ticks): minimap/map markers and spoken alert, not in either list | alerts | - | - | `game\notifications\KM_Alerts.pas:10-13` |

**Our project today (verified by grep, no UI for messages):**
- Phase 4 has spoken attack alerts only: `src/game/include/kr/game/alert_tracker.hpp:19-45` (`AlertTracker`, `HandAttacked` events, merge 12 tiles, life 50 ticks, poll 10, repeat 20), per [ADR-0028](../../decisions/0028-sound.md); no visual alert marker or minimap beacon.
- The notice horn exists: `src/game/src/sound_director.cpp:19,348-356,505-510` plays ordinal 33 on `HouseUnstaffed`, `HouseExhausted`, `WareOrderCompleted`, gain **2**, 100 ms limiter (`src/audio/include/kr/audio/spatial.hpp:51`). Script-message gain 4 needs a gain overload ([session 137](../../sessions/2026-12-01-phase4-alerts-goals-side-panel.md) Open).
- The sim already emits `HouseUnstaffed` (2400-tick repeat, `src/sim/include/kr/sim/world_event.hpp:99-106`). Hungry troops: backlog, [economy-g4-people.md](../../design/economy-g4-people.md) F8 (every 10 ticks check, first at once, then every 2400).
- **No message list, stack or log exists**; `backlog.md:144-155`, ADR-0021, `economy-g5-market-panel.md` D11/P9 all wait for it. The mission-events `MissionMessage{hand,text}` event (E2/E3, [mission-events.md](../../design/mission-events.md) lines 76,235-236) can feed the same list the house and troop events will later use.

**Design hooks.**
- One list per hand in game state is enough if script messages and house/troop notices are the same entries; Remake's split (script on a local stack, notices in a saved log, different caps 33 vs 8, different gain 4 vs 2, only the log honours Lost) is Remake internals; a single list with `kind` (text, house, troop) keeps all Observable rules: icon by kind, Go to only with a location, delete and open, notice horn.
- A faithful minimum for E3: 30 x 48 icon cells, stack from bottom up at x=224, sprites 491/492/493, panel 600 x 190 with sprite 409 and the layout in Q2, open/close/delete with sounds 31/32 (`sfxMessageOpen/Close` ordinals in [sound.md](sound.md)), right click delete, Esc closes. The log-panel and read state is only needed once house and troop messages are added.
