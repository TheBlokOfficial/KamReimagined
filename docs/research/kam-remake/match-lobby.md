# Match lobby and start presets (Remake r16397)

Research for phase 7 "Match loop", lobby and start-preset half ([0034-roadmap-to-1-0.md](../../decisions/0034-roadmap-to-1-0.md)).
Reference: `D:\Projekty\kam_remake_ref` (read only), r16397 behaviour. Citations are `path:line` in that copy, paths
below relative to `src/`. Tags: **Observable** (visible to the player) or **Internal** (how Remake does it).
Later changes: `Changelog.txt` top section ("r_____", unreleased) has no lobby or start entry (`Changelog.txt:17-21`).
Entry `Changelog.txt:44` (r16397) fixes a crash when a player reconnects while the host has quit to the lobby; it is
r16397 and needs no later mark.

## 1. Lobby flow

- **Observable.** Multiplayer menu lists servers and rooms (`gui/pages_menu/KM_GUIMenuMultiplayer.pas`); the room
  opens the lobby screen `TKMMenuLobby` (`gui/pages_menu/KM_GUIMenuLobby.pas`, one screen for host and joiners,
  `Reset` at :1063 switches the controls by `lpkHost` / `lpkJoiner`).
- **Observable.** Host sets: map (or saved game) and map type, difficulty, peacetime and two speeds, room options
  (`CheckBox_HostControl` "host does setup", `CheckBox_Spectators`, `CheckBox_RandomizeTeamLocations`) (:1063-1150,
  :399-660 widget creation). Joiners only set their own start location, team, colour and Ready (:1063-1148).
- **Observable.** Slot types per player row: Open, Closed, Classic AI, Advanced AI, in that order (`PlayersChange`
  cases 0-3, :1561-1571; names `NetPlayerTypeName` in `net/KM_NetTypes.pas:260`). Enum `nptHuman, nptClosed,
  nptComputerClassic, nptComputerAdvanced` (`net/KM_NetTypes.pas:223`). Spectator rows exist only below the player
  rows and only when spectators are allowed (`Reset` :1079-1090, `PlayersChange` :1576-1582).
- **Observable.** Start location: "Random" plus each map location (`DropBox_Loc`, :512); team and colour drop lists
  (:521, :526); a location a player cannot take is greyed (`AddLocation`, :1624-1627).
- **Observable.** Ready: each joiner toggles Ready (`TKMNetworking.ReadyToStart`, `net/KM_Networking.pas:873-887`);
  the host is always ready (`KM_Networking.pas:1338`). Button "Ready" on joiners, "Start" on host (`StartClick`,
  `gui/pages_menu/KM_GUIMenuLobby.pas:2909-2947`). Host can ping not-ready players: `WakeUpNotReady`
  (`KM_Networking.pas:2699-2713`).
- **Internal.** Start is `TKMNetworking.StartClick` (`KM_Networking.pas:949-1020`): re-check map CRC (:972-978),
  `ValidateSetup`, random seed, options sent, then `mkStart` to all (:1011-1016).
- **Observable.** Map kinds in the map-type radio: Build, Fight, Coop, Special, Random (RMG), Saved
  (`KM_GUIMenuLobby.pas:565-571`). Detection `DetectMapType` (:855-874): Coop if `TxtInfo.IsCoop`, Special if
  `IsSpecial`, RMG if `IsRMG`, Fight if `IsFightingMission`, else Build (default 0).
- **Observable.** Map list is the MP maps plus downloaded maps, `TKMapsCollection([mkMP, mkDL])` (:257); columns show
  human player count for MP (`HumanPlayerCountMP`, :2236). Saves are listed with player count (:2325).
- **Observable.** Spectators: hosts toggle `SpectatorsAllowed`; spectators are human only (`KM_NetRoom.pas:1564-1565`).
  Unticking spectators with spectators present is refused (`SetupChange`, :1495-1500).
- **Observable.** Limits: 12 players, plus spectators (`common/KM_Defaults.pas:310-313`; `Changelog.txt:3` "up to 12
  players (plus 2 spectators)"). Teams: `MAX_TEAMS = MAX_LOBBY_PLAYERS div 2` = 6 (`KM_Defaults.pas:313`). Hands:
  `MAX_HANDS = 27` (`KM_Defaults.pas:309`). Exact `MAX_LOBBY_SPECTATORS` value not read.

## 2. Start conditions and presets

**Start validation (Observable).**
- Map start needs: all connected humans ready and holding the map (`KM_NetRoom.pas:813-821`), map valid
  (`KM_Networking.pas:926`), at least one slot that is neither spectator nor closed (:935-937). If every slot is a
  spectator, start is allowed only when the map has an AI-only location (`AIOnlyLocCount`, :941-942).
- `ValidateSetup` (`KM_NetRoom.pas:1505-1682`) errors with "everyone not ready" (:1556-1560) or "unable to place
  random locations" (:1621-1626). Locations are matched by kind: humans to human locations, classic AI to AI
  locations, advanced AI to advanced AI locations (:1568-1573, :1607-1612). Duplicates fall back to random (:1585-1586).
- Locations are shuffled (:1633-1638); within each team if RandomizeTeamLocations (:1657-1678).
- **Not found** in the code read: a rule that all players must share a team, or a minimum player count beyond one
  non-spectator slot. Owner decision if we want one.

**Map-defined starts (Internal).** Starting resources, buildings and units come from the map's script/data, not from the
lobby. Map info exposes per-location flags (`CanBeHuman`, `CanBeClassicAI`, `CanBeAdvancedAI`, `HumanUsableLocs`,
`AIUsableLocs`, `AdvancedAIUsableLocs`, `KM_Maps.pas:174-177`, :505-544). Placement commands (`SET_UNIT`,
`SET_GROUP`, `SET_HOUSE`) are described in [unit-placement.md](unit-placement.md) and
[house-placement.md](house-placement.md); not re-read here.

**Map kinds from the txt header (Observable, Internal parsing).** `SetCoop` sets IsCoop, BlockTeamSelection,
BlockPeacetime, BlockFullMapPreview (`KM_Maps.pas:1222-1228`); `SetSpecial`, `RMG`, `PlayableAsSP`,
`BlockTeamSelection`, `BlockColorSelection`, `BlockPeacetime`, `BlockFullMapPreview` are flags (:1230-1243).

**Build vs fight (Observable).** `MissionMode` defaults to `mmBuilding` (`KM_Maps.pas:679`) and becomes `mmFighting`
when the script calls `SetTactic` (`KM_MissionScript_Info.pas:72`, `KM_MissionScript_Standard.pas:233`). A fight map
gets `BlockPeacetime` (`KM_Maps.pas:647-648`). Default goals are added for build missions only
(`KM_HandsCollection.pas:1147`).

**Presets.** Remake has **no** lobby-selectable start preset. The lobby offers only map choice and game options.
"From zero", "developed economy" and "armies only" have no Remake counterpart; the closest is picking a map that was
built that way. (Observable, by absence in `KM_GUIMenuLobby.pas`.) Any such preset would be a new feature and a
deviation, owner's decision.

**Peacetime (Observable).**
- Setting: minutes, 0 to 120, step 5 (`TKMTrackBar.Create(..., 0, 120)`, `KM_GUIMenuLobby.pas:635-638`; the track bar
  clamps its position and any range to its own min..max, `KM_ControlsTrackBar.pas:130-142`). The `EnsureRange(...,
  0, 300)` at `KM_GUIMenuLobby.pas:1165` is only a defensive clamp the UI can never reach. For a new game the room
  filter may narrow the range further (`:1663-1664`); for a saved game the range is reset to 0..120 (`:1666`). Default
  0 (:1102).
- Speed during peacetime (`SpeedPT`) and after (`SpeedAfterPT`): only enabled when peacetime > 0 (:1204, :2605).
- Disabled when the map sets `BlockPeacetime` (:2602-2604), and coop forces it to 0 (:2661-2663).
- Peacetime ends at `Peacetime * 600` ticks (10 ticks per second, 600 per minute) (`KM_Game.pas:1788-1792`).
- Blocked during peacetime: commands in `BLOCKED_BY_PEACETIME` (`game/gip/KM_GameInputProcess.pas:986-987`,
  `KM_GameInputProcess_Multi.pas:219`), military training (`KM_GUIGameHouse.pas:1281`, :1340).
- AI does not attack or train soldiers during peacetime (`ai/KM_AIGeneral.pas:218, 395`).

**Single player (Observable).** No separate skirmish lobby found. Single player is the single-map list
(`gui/pages_menu/KM_GUIMenuSingleMap.pas:123`: kinds SP, MP, DL) with a difficulty picker. Default peacetime for SP
with advanced AI is `DEFAULT_PEACE_TIME` (`common/KM_Defaults.pas:117`, value 0 here, not checked further).

## 3. AI players in the lobby

- **Observable.** Slot type sets the AI: Classic AI or Advanced AI (`KM_NetRoom.pas:1571-1572`; creation
  `AddAIPlayer(False|True)`, `KM_GUIMenuLobby.pas:1589-1590`). The AI icon differs (`KM_NetTypes.pas:365-369`, icons
  62 and 74 in `rxGuiMain` by the code; not verified in the sprite file).
- **Observable.** Only AI-capable locations take AI: the map must list the location as AI or advanced-AI usable
  (`ValidateSetup`, above). Count shown as free AI slots: `AISlotsAvailable` (`KM_GUIMenuLobby.pas:1346-1366`).
- **Internal.** AI is started by the same `mkStart` as humans; AI slots have no `Ready` requirement (`AllReady` checks
  humans only, `KM_NetRoom.pas:819`).
- **Internal.** Advanced AI is in `ai/newAI/` (e.g. `KM_Supervisor.pas`, `KM_CityBuilder.pas`); behaviour is in
  [ai-town-building.md](ai-town-building.md) and [ai-army-behaviour.md](ai-army-behaviour.md) (not re-read).
- The Changelog (`Changelog.txt:4`) says the advanced AI is "able to make ~40-50 troops in 60 minutes peacetime".

## 4. Lobby UI layout (summary for the UI brief)

Source: widget creation `KM_GUIMenuLobby.pas:399-668`. Coordinates are in the 1024 px design space used by the code.

- **Server name bar** `Panel_ServerName` at (30,30), 26 px high, label `Label_ServerName`.
- **Player table** `Panel_Players` at (30,61), 340 px high. Header row at y 50: player, start location, team, flag colour,
  ready, ping (`:454-459`). Host checkboxes at the top (`:439-445`). Host-star image `Image_HostStar` (:463).
  Rows: 12 player slots plus spectator rows; per slot a `DropBox_PlayerSlot` (type), `DropBox_Loc`, `DropBox_Team`,
  `DropBox_Colors`, `Image_Ready`, `Label_Ping`, `Image_Flag` (:479-537). Download bar `PercentBar_DownloadProgress`.
- **Chat** `Memo_Posts` at (30,406), 282 px high; post button (30,696) and edit field (60,696) (:541-553).
- **Setup panel** `Panel_Setup` at (725,30), 270 x 723 (:561). Contains: map-type radio (10, 96 px high, six
  items), map drop list `DropCol_Maps`, map name label, minimap panel (270 x 200), download button and progress bar,
  tabs Map description / Options (125 px each), description memo (250 x 218), README button, difficulty drop list
  (`Panel_Difficulty`, 27 px), game options panel (150 px: peacetime trackbar, speed PT, speed after PT) (:601-652).
- **Buttons** at y 723, 30 px high: Back "Quit" (30, 220 wide), room settings (265), Start (500) (:655-663).
- **Player menu** popup for host: kick, ban, set host (:689-697). Settings popup `CreateSettingsPopUp` (:711).
- **Fonts** (by code): `fntMetal` for labels, `fntOutline` for headers, `fntGrey` for slot rows, `fntArial` for chat,
  `fntGame` for description and progress. **Sprites:** `rxGuiMain` 32/33 (ready icons), 73 (password lock), 74/62
  (AI icons), 77 (host star) (`KM_GUIMenuLobby.pas:450-463`, `KM_NetTypes.pas:365-369`, `KM_GUIMenuLobby.pas:536`).
  The sprite sheet itself was not checked against assets.
- Not read: exact widget colours, margins and the `CW` value (widget table is for the UI brief).

## 5. Owner decisions (summary)

1. **Start presets.** Remake has none. Do we add "from zero / developed economy / armies only", or keep map choice
   only? A preset adds map-independent start content and needs a deviation entry.
2. **Solo path.** Remake has a single-map list, not a skirmish lobby. Do we build a skirmish lobby for solo, or do solo
   games use the same lobby with one human?
3. **Team rule.** Remake has no "all teams same" or min-player rule beyond one active slot. Do we add one?
4. **AI types.** Remake offers classic and advanced AI in the slot list. Do we keep both?
5. **Peacetime.** Remake default 0, range 0-120 step 5, speeds shown only when peacetime > 0. Keep as-is (Remake match)?

## Not verified

- Remake single-player skirmish code path (none found by name; not searched further).
- `MAX_LOBBY_SPECTATORS`, `SPEED_STEP` and the speed table values (`KM_Defaults.pas`, not read).
- Map script commands for starting resources (only pointers above).
- Sprite sheet contents for the icon numbers.
- Build and run of Remake: not done, by rule.
