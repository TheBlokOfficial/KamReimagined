# Match network: in-game multiplayer features (P7-R, network half)

Remake r16397 behaviour, read from `D:\Projekty\kam_remake_ref` (checkout `c24539f`, read only). Tags: **O** Observable,
**I** Internal. Lobby, slots and match end are in [match-lobby.md](match-lobby.md) and [match-end.md](match-end.md) and are
not repeated. Lockstep basics (input delay formula, command timing) are in [simulation.md](simulation.md) section 2.
Changelog check after r16397 is in section 7. Tag **[C]** marks a finding touched by a later changelog entry.

## 1. In-match features

- **O Chat modes.** Four modes: All, Team, Spectators, Whisper (`src/gui/pages_game/KM_GUIGameChat.pas:300-330`).
  Team is offered only if the player has a team (`:361`); Spectators only to spectators (`:365`). Whisper targets one
  player; it is refused if that player is disconnected or dropped (`:210-221`). Sending: `src/net/KM_Networking.pas:1130-1168`.
  Chat cooldown 500 ms (`src/KM_Console.pas:73`). A message starting with `/` runs a local script console command, not
  a chat post (`src/KM_Console.pas:186-197`).
- **O Pause in MP.** Pause is local: `fIsPaused` stops only this client's `PlayGameTick` (`src/game/KM_Game.pas:3241`),
  and the lockstep then stalls everyone else. The pause key is enabled only if `SpeedChangeAllowedInMP`
  (`src/gui/KM_InterfaceGamePlay.pas:3317-3318`), which is the host alone when at most one human is connected or
  undefeated (`:3287-3291`; `src/game/KM_Game.pas:1643-1685`). There is no vote for pause. The command `gicGamePause`
  is a no-op (`src/game/gip/KM_GameInputProcess.pas:1075`).
- **O Game speed in MP.** Host only (`src/game/KM_Game.pas:1649`), and only while `IsMPGameSpeedChangeAllowed` holds
  (`:1658-1685`). Range 1x to 2.5x, step 0.1 (`src/common/KM_Defaults.pas:317`; `src/gui/pages_menu/KM_GUIMenuLobby.pas:235,641`).
  Lobby sets two speeds: peacetime and after peacetime (`KM_GUIMenuLobby.pas:643-653`). Speed changes are commands
  (`gicGameSpeed`, `KM_GameInputProcess.pas:1076`). A non-host F-key speed change is ignored (`KM_Game.pas:1930-1936`).
- **O Player list and ping.** The Allies panel shows colour, name, team, ping/FPS, host star, win/loss mark and mute
  toggle (`src/gui/pages_game/KM_GUIGameAllies.pas:72-103`). Ping is the max of the last 20 samples, one per second
  (`src/net/KM_NetRoom.pas:14-20`).
- **O Alliances mid-game.** No UI sets alliances in MP. `CmdPlayerAllianceSet` exists (`KM_GameInputProcess.pas:1378-1380`)
  but no caller was found; alliances change only via mission script (`src/scripting/KM_ScriptingActions.pas:595`).
- **I AFK notice.** After 5 min without user action, others get a system message, repeated at most every 5 min
  (`src/game/KM_Game.pas:3350-3367`). Nothing is dropped.

## 2. Lag and sync

- **O Waiting screen.** A player waits when the next tick's commands are missing. After more than
  `max(10, speed)` consecutive waits the "waiting for players" overlay appears (`src/game/KM_Game.pas:3259-3267`,
  `:1304-1308`). The host sees a drop button, enabled 15 s after the overlay started (`src/common/KM_Defaults.pas:399`;
  `src/gui/KM_InterfaceGamePlay.pas:4316-4324`). Dropping is the host's choice; no automatic kick was found.
- **O Input delay.** Commands are planned `delay` ticks ahead, `MIN_DELAY 2` to `MAX_DELAY 32` ticks (3.2 s), adjusted
  every 40 ticks (`src/game/gip/KM_GameInputProcess_Multi.pas:10-13`; formula in simulation.md).
- **O Desync.** Each side sends a random-check value; on mismatch the game raises an exception, asks the other side to
  send a crash report, and stops (`KM_GameInputProcess_Multi.pas:323-358`; `src/net/KM_NetTypes.pas:139`). The player sees
  a crash, not a friendly desync message.
- **I Resync.** A dropped player asks others to resend commands from a tick (`mkResyncFromTick`, `src/net/KM_NetTypes.pas:119`;
  `src/game/gip/KM_GameInputProcess_Multi.pas:400`).

## 3. Disconnect, reconnect, host, save

- **O Timeouts.** Join query 8 s, reconnect retry pause 3 s, vote 60 s (`src/net/KM_NetConsts.pas:36-38`).
- **O Reconnect.** A dropped player may rejoin a running game with host permission (`mkAskToReconnect`,
  `mkReconnectionAccepted`, `KM_NetTypes.pas:117-120`; state list `KM_NetConsts.pas:31-33`). Chat is blocked while reconnecting
  (`src/net/KM_Networking.pas:1136`).
- **O Host leaving.** Hosting passes to the first client in the room (`src/net/KM_NetServer.pas:611`), announced with
  `mkReassignHost` (`:618`). The host can also hand over the role (`src/net/KM_NetTypes.pas:71`).
- **O Return to lobby vote.** In game, any majority of human voters (`total div 2 + 1`) returns all to the lobby
  (`src/net/KM_NetRoom.pas:962-979`); spectators vote only when only spectators are left
  (`src/net/KM_Networking.pas:2238`). A vote expires after 60 s (`KM_NetConsts.pas:38`).
- **O Save in MP.** Save and return to lobby is a game command (`gicGameSaveReturnLobby`,
  `KM_GameInputProcess.pas:1081-1085`); who may issue it was not checked. Autosave runs as a command only in recording (`:1077-1080`).
- **O Dropped player, no AI.** A disconnect sends `gicGamePlayerDefeat` for the hand (`src/net/KM_Networking.pas:1369-1370`,
  `:1442-1443`; `src/game/KM_Game.pas:1040-1043`), which calls `AI.Defeat(False)` (`src/game/gip/KM_GameInputProcess.pas:1105-1108`).
  The hand is defeated, not handed to AI. The slot stops being waited for (`src/net/KM_NetRoom.pas:677-679`, `:219-221`),
  so the others continue. Not verified: whether a host drop (`DropPlayers`, `KM_Networking.pas:443-461`) also sends the
  defeat, and what `AI.Defeat` changes.

## 4. Replays [C]

Touched by an unreleased entry: "Fixed error in watching replays without AI opponents" (Changelog.txt:20). The code
behind that fix was not looked for; the behaviour above is r16397 only.

- **I Files.** A save is `<name>.sav` plus `<name>.bas` (copy of the start state, `src/game/KM_Game.pas:2397-2423`) and
  `<name>.rpl` (commands, `:2426`), in `Saves` or `SavesMP` (`src/common/KM_Defaults.pas:550-551`). A replay is listed
  when `.bas` and `.rpl` exist (`src/res/KM_Saves.pas:344-348`). The base save is written in single, campaign, MP and
  MP spectate (`KM_Game.pas:778-786`).
- **I .rpl format.** Compressed (`src/game/gip/KM_GameInputProcess.pas:1465, 1507`). Header is the GAME_REVISION string,
  which must match (`:1482-1488`), then a count and records `{Tick, Rand, Command}` (`:353-357, 1417-1440`). `Rand` is
  checked after each command (`src/game/gip/KM_GameInputProcess_Single.pas:55-69`); a mismatch calls
  `ReplayInconsistency` (`src/game/KM_Game.pas:1114-1180`). See simulation.md section 2.
- **I Playback.** Stored commands run at their tick (`KM_GameInputProcess_Single.pas:37-69`); the last tick ends the
  replay with `grReplayEnd` (`KM_Game.pas:2976-2985, 3209-3210`).
- **O Controls.** Replay bar (`src/gui/KM_InterfaceGamePlay.pas:1163-1234`): Restart goes to tick 1 (`:1981-1984`),
  Pause, Step (one tick, `src/game/KM_Game.pas:2026-2031`), Resume, Quit (`KM_InterfaceGamePlay.pas:2009-2012`, holds with `grReplayEnd`), stats; player view dropdown, fog checkbox, colour mode (`:1175-1203`). The
  pause key toggles (`:3313-3316`).
- **O Speed.** Local, with no host rule (`KM_Game.pas:1930-1931, 1938-1941`). Hotkeys set 1x, Medium, Fast or VeryFast,
  defaults 1, 3, 6, 10 (`src/settings/KM_GameSettings.pas:435-437`; `KM_InterfaceGamePlay.pas:3449-3459`). No clamp seen
  in `SetSpeedActual` (`KM_Game.pas:1870-1897`).
- **O Checkpoints.** In-memory savepoints, shown as marks; clicking one reloads it (`KM_InterfaceGamePlay.pas:2293-2317`).
  Made at tick 1, at peacetime end, and every `ReplaySavepointFrequency`: default 5 min, min 30 s, max 1 h
  (`src/common/KM_Defaults.pas:334-336`; `src/settings/KM_GameSettings.pas:503-504`). Capped at 60 (`KM_Defaults.pas:337`;
  `KM_Game.pas:3161`); the interval grows to fit and rounds to 30 s (`:3319-3326`).
- **O Autopause.** MP replays only, at peacetime end, default off (`KM_GameSettings.pas:501`; `KM_Game.pas:3011-3017`).
- **O Save from replay.** Gated by `ALLOW_SAVE_IN_REPLAY`, which is `DEBUG_CFG` (`KM_Defaults.pas:274`), off in release
  (`:66-68`).
- **Not verified:** the fog rules behind the player view, and what the replay bar looks like.

## 5. Spectators

- **O Spectators.** May chat to spectators and, while only spectators remain, vote (`KM_Networking.pas:2238`).
  They may send only commands in the spectator list: alert beacon, speed, autosave, save return, load save, player change,
  defeat (`src/game/gip/KM_GameInputProcess.pas:165-167`). Speed still needs the host (`KM_Game.pas:1649`).
- Spectator's view and fog were not checked.

## 6. Server (Internal)

- **I Relay.** The server relays messages (`KM_Networking.pas:1216-1222`, via simulation.md); it does not run the simulation.
  Clients run identical lockstep ticks.
- **I Dedicated server.** INI settings `src/settings/KM_ServerSettings.pas:150-166`: `ServerPort` 56789, `UDPScanPort`,
  `MaxRooms` 16, `AutoKickTimeout` 20 (seconds), `PingMeasurementInterval` 1000 ms, `PacketsAccumulatingDelay` 20,
  `ServerName`, `MasterServerAddressNew` (`http://master.kamremake.com/`), `AnnounceDedicatedServer`.
- **I LAN and master.** UDP scan for LAN servers and announcements to the master (`src/net/KM_NetServerLocator.pas`).
  Master server: announcements, public server list, crash-report intake (`Utils/MasterServer/readme.md:3-7`). The
  master is a third-party service, which Remake's default points at.
- **I Server logs.** The server uses the client's `gLog` (`src/net/KM_NetRoom.pas:1628`); most server log lines are
  commented out (`src/net/KM_NetServer.pas:216, 414`). No separate server log file or config path was found.

## 7. Changelog after r16397

Entries above the r16397 header (Changelog.txt:17-22, unnumbered) are: terrain brushes, the replay error (line 20,
see section 4 [C]) and animals. No other later entry touches sections 1-3 or 5-6. In r16397 itself (Changelog.txt:44)
a crash on reconnect after the host returned to the lobby was fixed; it is context for section 3, not a later change.

## Facts most relevant to the design

1. Host alone controls speed and effectively pause; pause freezes every client (lockstep), and no pause vote exists.
2. A desync stops the game with a crash, not a message; Remake asks for a crash report from the other side.
3. Players can leave and rejoin mid-game; host migration goes to the first client in the room.
4. Waiting overlay after about 10 missed ticks; the host may drop the slow player after 15 s; no automatic kick.
5. Remake's server relays only; the simulation runs on each client, and the master server is an external list service.
6. A disconnected player's hand is defeated, not given to AI; the others continue (section 3).
7. A replay is the base save plus the command file (`.rpl`) and in-memory checkpoints; replay speed is local; saving from a replay is debug-only.
