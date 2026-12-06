# B-039c / B-039d mapping: log persistence across save/load, Space centres on the newest unread notice

Reference r16397 (`D:\Projekty\kam_remake_ref\src`, c24539f). Tags: **O** Observable, **I** Internal. Our code as of `f05cf9e`.
Builds on `B-039b-mapping.md` (panel, entries, click behaviour); only the delta is here.

## 1. B-039c: the log survives save and load

### 1.1 Remake: what is saved
Per hand, `TKMHand.Save` calls `fMessageLog.Save` (hands/KM_Hand.pas:1968, load :2007). Whole format
(game/notifications/KM_MessageLog.pas:98-106, 167-190):
```
MessageLog marker; fCountLog (Integer); fReadAtCountGIP (Integer);
per entry: 'LogMessage' marker; fEntityUID (Integer); fLoc (TKMPoint); fTextID (Integer);
           fKind (TKMMessageKind); fIsReadGIP (Boolean)
```
| Fact | Tag | Source |
|---|---|---|
| Entries are saved: kind, text id, group UID (`fEntityUID`), tile `Loc` at message time, per-entry read flag | O | KM_MessageLog.pas:98-106 |
| The whole list is saved (unbounded `fCountLog`); the panel only lists the last 8 | O | :167-176, KM_InterfaceGamePlay.pas:2174 |
| Per-entry read = `fIsReadGIP`, saved. `fIsReadLocal` is runtime only (:18-19), but it is also sent as a GIP command at once (KM_InterfaceGamePlay.pas:2102-2103), so effectively it is in the save | I | :16-19; KM_GameInputProcess.pas:1097 |
| Flash state: `fReadAtCountGIP` saved (count seen when the panel was last refreshed, GIP `gicGameMessageListRead` :1098); `fReadAtCountLocal` not saved. After a load the icon flashes iff `ReadAtCountGIP < CountLog` | O | KM_MessageLog.pas:41-44, 147-156 |
| Group reference is the group UID (`fEntityUID`), resolved at click through `GetGroupByUID`; a group gone at click time -> centre on the saved `Loc`, nothing selected | O | KM_InterfaceGamePlay.pas:2121-2134 |
| Icon (587/588), row colours and text are not saved: derived from kind, read flag and text id at display (`Text` = `gResTexts[fTextID]`, :122-125) | I | :122-125; KM_InterfaceGamePlay.pas:2178-2205 |
| The log icon is hidden until `CountLog > 0`, so after a load of a log with entries it is shown at once | O | KM_InterfaceGamePlay.pas:4301-4305 |
| Panel open/closed is not saved (panel is UI, hidden at create) | I | :1298-1300 |

Remake needs one more thing to be true after a load: the log is a hand field, so it is in the savegame by construction.

### 1.2 Our save container (verbatim)
`src/content/include/kr/content/save_file.hpp:23-24`
```
// 2: AI controller parts (ADR-0030), 3: map path in the header, 4: deleted messages, 5: campaign mission
inline constexpr std::uint32_t kSaveContainerVersion = 5;
```
`save_file.hpp:46-59` `SaveSession` (game-layer data, not in the world blob or its hash): `camera`, `deletedMessages`
(`std::vector<std::uint32_t>`), `campaignId`, `campaignMission` ... Encoding `src/content/src/save_file.cpp:144-149`
(write) and `:186-196` (read; counts bounded by `reader.remaining()/4`, ends with `reader.ok() && reader.remaining() == 0`):
```
writer.writeU32(static_cast<std::uint32_t>(session.deletedMessages.size()));
for (const std::uint32_t id : session.deletedMessages) writer.writeU32(id);
writer.writeString(session.campaignId);
writer.writeU8(session.campaignMission);
```
Version handling (`save_file.cpp:274-276`, header written :313): **exact match only**
```
if (version != kSaveContainerVersion) { return {.status = SaveStatus::Incompatible, ...}; }
```
So there is no migration: each field addition bumps the version (4 -> 5 for the campaign) and older saves read as
Incompatible. (ADR-0024 "Save container and compatibility" is the source of this policy per save_file.hpp:18; the file is
`docs/decisions/0024-main-menu.md`, not read in full.) The session block is one length-prefixed block (`:315`), appended-to
at its end, so a new field goes after `campaignMission` in both encode and decode.

Path of game-layer data (precedent `deletedMessages`):
| Step | Where |
|---|---|
| owned by session | `src/game/src/game_session.hpp:149-151` (`setDeletedMessages`, `deletedMessages()`), member `:210` |
| written | `shell.cpp:575` in `Shell::currentSave` (`save.session.deletedMessages = session.deletedMessages();`) |
| MatchScreen keeps it current | `match_screen.cpp:174,186` `m_session.setDeletedMessages(m_messages.deleted())` after each change |
| read on load | `shell.cpp:716-720` into `RestoredStart.deletedMessages` (`shell.hpp:75`), `:772` `session.setDeletedMessages(...)` in `enterMatch` |
| consumed | `match_screen.cpp:100-101` `m_messages.restore(count, m_session.deletedMessages())` in the MatchScreen constructor |

### 1.3 Group ids across save/load
`sim::EntityId<T>` = `{slot, generation}` (`src/sim/include/kr/sim/entity_id.hpp:12-26`, "Used in commands, saves, replays").
`Pool` saves slots, holes, generations and the free list (`src/sim/include/kr/sim/pool.hpp:132,194-196`), and a load goes
straight from the world blob (`loadSave`, `save_file.hpp:150`) so ids in the loaded world are identical to the saved ones;
a dead group resolves to null / `isAlive == false` (`pool.hpp:168`). So ids stored in the session block stay valid on load;
a stale or corrupt id merely fails to resolve (the existing click code already tolerates it, `match_screen.cpp:229-231`).
Verified by reading; not tested by a run.

### 1.4 Design
Entry data to save (decision: only what our entry has; no tile, as the B-039b owner decision ignores a dead group):
`NoticeLog::Entry{group, read}` (`notice_log.hpp:15-18`) + `m_unseen` (`:38`, the flash flag, = Remake's `HasNewMessages`).
- `content::SaveSession` gets `std::vector<SavedNotice> notices` (`{uint32 slot, uint32 generation, uint8 read}`) and
  `bool noticesUnseen` (u8); container **6**, comment line extended (`6: message log`). Encode after `campaignMission`;
  decode bounds the count (`<= 8` or `remaining()/9`), `readBounded` for the flags, as the file's other readers.
- `content` already depends on `sim` (include of `kr/sim/world.hpp`), so `SavedNotice` uses plain integers, not `EntityId`
  (the game layer converts), keeping `content` free of the game module.
- `NoticeLog` gets `restore(entries, unseen)` and a `snapshot` (entries are public already, `entries()`; add `unseen()` or
  reuse `hasUnseen()`).
- `GameSession` gets `setNotices(...)`/`notices()` mirroring `deletedMessages`; MatchScreen refreshes the mirror in
  `phaseEvents` after `m_notices.add` and in `applyNoticeActions` after `markRead`/`markSeen` (or one place per frame: set
  it whenever `m_notices` changed). `Shell::currentSave` copies it (`shell.cpp:575`), `loadMatch` moves it into
  `RestoredStart` (`shell.cpp:716-720`, `shell.hpp:75`), `enterMatch` hands it to the session (`:772`), the MatchScreen
  constructor does `m_notices.restore(...)` next to `m_messages.restore` (`match_screen.cpp:100`).
- After a load the icon is shown at once (`match_screen.cpp:321` shows it when entries are non-empty) and flashes iff the
  saved unseen flag was set; the panel starts closed. Capacity stays 8 (Remake keeps all but lists 8; the older entries are
  unreachable anyway, so dropping them from the save is Observable-equivalent).
- Only the local hand's log (as B-039b); a save from hand X loaded as the same `session.localHand` (`save_file.hpp:50`).
- Determinism: not in the world blob or hash, no sim change. The world fingerprint (`kWorldSaveVersion`) is untouched.
- Test (critical, CLAUDE.md "save and load, data formats"): a `tests/content/save_file_test.cpp` round-trip case adding
  notices to the existing container round-trip (extend, not a new file if one exists; Grep `save_file_test` before writing) and a corrupt-count case.
  No scenario (view state, not sim).

## 2. B-039d: Space centres on the newest unread notice

### 2.1 Remake rules (O unless marked), KM_InterfaceGamePlay.pas:3147-3167 verbatim
```
if Key = gResKeys[kfCenterAlert] then begin
  lastAlert := fAlerts.GetLatestAlert;
  if lastAlert <> nil then fViewport.Position := lastAlert.Loc
  else
    for I := CountLog - 1 downto Max(CountLog - MAX_LOG_MSGS, 0) do begin
      msg := gMySpectator.Hand.MessageLog[I];
      if not msg.IsRead and msg.IsGoto then begin MessageLog_ShowMessage(I); Break; end;
    end;
end;
```
Key is Space (res/KM_ResKeys.pas:67, code 32). Rules:
| Rule | Source |
|---|---|
| Priority 1: an active alert (`GetLatestAlert`: among alerts visible on the minimap the one with the greatest `Expiration`, ties to the later in the list) -> viewport centres on the alert's `Loc`. Nothing is marked read, nothing selected, log untouched | KM_Alerts.pas:367-381; :3150-3152 |
| Priority 2 (no alert): scan the **last 8** entries from newest to oldest; the first that is **unread and a goto kind** (house or group; a script text message is not) wins; the scan stops there. It is the newest unread, not the last entry | :3156-3165; KM_MessageLog.pas:109-113 |
| Winner goes through `MessageLog_ShowMessage(I)` with `aJumpToLoc = True`: marks the entry read (locally and via GIP), selects the group if found and `IsSelectable`, then centres on the group's current position; if the group is gone, centres on the **stored tile** and selects nothing. Entry stays in the list, becomes read | :2089-2138 |
| `MessageLog_Update(True)` runs at the end: `ReadAtCountLocal := CountLog`, so Space also ends the icon flash even with the panel closed. The panel is not opened or closed | :2137, 2211-2212 |
| No unread goto entry (none, all read, or only entries older than the last 8): nothing happens (no sound, no camera move) | :3156-3165 |
| Works with the log panel open or closed, and with a script message window open (no check). Pause behaviour: `kfCenterAlert` appears in no other file, so it is not on a pause-allowed list; whether the handler is gated by `IsKeyFuncBlockedOnPause` was not read (:3094-3136 only seen to the start) | :3140-3167; res/KM_ResTypes.pas:116 |
| Repeated Space walks backwards: each press consumes the newest unread entry, so the next press goes to the next newest unread | follows from marking read at :2102 |

### 2.2 Our game input
- `Key::Space` exists (`src/platform/include/kr/platform/input.hpp:54`, mapped `src/platform/src/window.cpp:70`) and is
  **used nowhere in `src/game`** (Grep): no conflict. Other keys in the match: Esc, P, F5-F11 (`match_screen.cpp:272-448`), Q/W/E/R in build
  mode (`game_input.cpp:929-932`), Shift/Ctrl. The `hotkeys` input (`match_screen.cpp:280-281`) is `withoutKeys()` while a
  text field has focus or an Esc was consumed, so reading Space from `hotkeys` follows the same rule as P.
- The existing primitives: `GameInput::select(GroupSelection)` (`game_input.hpp:100`), `centreCamera(x, y, map)`
  (`game_input.hpp:130`), and the click code that resolves, selects and centres (`match_screen.cpp:221-239`, B-039b). Space
  should call the same code path as a row's left click: refactor the `Select` case into `MatchScreen::showNotice(row)` and
  call it from both (this also keeps "marks read, selects when alive, dead group only reads" identical).
- New `NoticeLog` query: `std::optional<std::size_t> newestUnread() const` (scan from the back, `!read`; every entry is a
  group today, so "goto" is always true). `markSeen()` after the jump (Remake's `ReadAtCountLocal`).
- Alerts: `AlertTracker` (`src/game/include/kr/game/alert_tracker.hpp:25-59`, owned `match_screen.hpp:156`) keeps alerts
  private (`Alert{kind, tile, expiry, polls}`, `:49-55`); it has no accessor. Remake's priority 1 needs one: add
  `std::optional<sim::TilePos> latestTile() const` (greatest `expiry`, ties to the later; `kLifeTicks = 50` so the alert
  lives 50 ticks after the last refresh, `alert_tracker.cpp:18-28`). Not needed for the log, but without it Space would
  centre on the log during a fight where Remake centres on the fight. Alerts from `HandAttacked` only (no beacons: single
  player). Remake's `GetVisibleMinimap` filter (KM_Alerts.pas:172, 216) was not read for attack alerts: unverified whether it
  is always true for them.
- Pause: while the game is paused our tick-driven state is frozen, but the camera and selection still work (the input runs
  per frame); allow Space when paused unless owner says otherwise (see questions).

### 2.3 Design
1. `NoticeLog::newestUnread()` (+3 lines) and `markSeen()` reuse.
2. `MatchScreen::showNotice(std::size_t row)` extracted from `applyNoticeActions` `Select` case (`match_screen.cpp:221-239`).
3. In `phaseInput`, after the Esc handling: `if (hotkeys.wasPressed(platform::Key::Space))`: if `m_alerts.latestTile()` ->
   `m_input.centreCamera(tile.x + 0.5F, tile.y + 0.5F, m_map)`; else if `m_notices.newestUnread()` -> `showNotice(row)` and
   `m_notices.markSeen()`. Guard `m_ui != nullptr` like the notices (without UI there is no log).
4. `AlertTracker::latestTile()`.
No panel change (an open panel just shows the row turning read at the next `showNoticeLog`).
Tests: none per CLAUDE.md "not tested" (trivial query), except `newestUnread` if the test file for `NoticeLog` exists; the
save part (1.4) carries the critical test.

## 3. Sizes (lines) and fit
| Slice | Read | Write | Agent |
|---|---|---|---|
| B-039c save/load of the log | ~350: save_file.hpp (150) + save_file.cpp encode/decode/preamble (~130), shell.cpp currentSave/loadMatch/enterMatch parts (~80), game_session.hpp mirror (~20), match_screen.cpp ctor/phaseEvents/applyNoticeActions (~90), notice_log.hpp/.cpp (60), existing save test (~80) | ~120: container v6 + SavedNotice + encode/decode (~45), NoticeLog restore/accessors (~15), GameSession mirror (~10), Shell + MatchScreen wiring (~25), test (~35) | opus (contract: save slice) |
| B-039d Space | ~150: match_screen.cpp phaseInput/applyNoticeActions (~90 overlaps with c), alert_tracker.hpp/.cpp (~100) | ~60: newestUnread (5), showNotice extraction (~15 net), Space branch (~12), latestTile (~15), doc (~10) | sonnet |
| **Combined** | ~450 (overlap in match_screen.cpp, notice_log.*) | ~180 | **fits one agent**, opus because it holds a save change; the two touch the same files (`match_screen.cpp`, `notice_log.*`), so one agent avoids merge conflicts. Do c first, then d. |

## 4. Questions
No owner question where Remake gives the answer. Remake-silent or ours-only points, with recommendation:
1. Dead group when Space (or a click) hits an entry: Remake centres on the stored tile; B-039b decided "ignore the click for a
   dead group" (marks read only). Space then marks the dead entry read and moves nothing; the next Space reaches the next unread
   one only on a second press. Recommend keep (consistent with B-039b); alternative: skip dead groups in `newestUnread` so a
   press always moves the camera (a visible improvement over Remake: needs owner approval, so not the default).
2. Space while paused: Remake's `KEY_FUNCS_ALLOWED_ON_PAUSE` not read; recommend allow (camera only).
3. Container version 6 makes every v5 save Incompatible (strict check, `save_file.cpp:274`), as every earlier bump did. Recommend
   accept (the same cost as B-022a's 4 -> 5); flag it in the end report for the owner.

## 5. Discrepancies
- B-039b mapping said "Space-less" (leave to later) and "the list is empty after load (not saved)", recorded as an accepted
  difference; `notice_log.hpp:11-12` still says "not saved". B-039c reverses this; update that comment and the B-039b note's
  persistence question (§5.1) when implementing.
- Remake saves the whole unbounded list and the tile of each entry; ours saves at most 8 entries and no tile (Observable result
  equal except dead-group-centring, already an accepted difference).
- Remake's Space priority on alerts needs `AlertTracker::latestTile`, absent today.
