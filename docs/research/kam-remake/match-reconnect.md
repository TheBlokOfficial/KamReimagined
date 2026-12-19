# Match reconnect: returning to a running multiplayer game (stage 8.8)

Extends [match-network.md](match-network.md) section 3 (timeouts, `mkAskToReconnect`, chat block, drop without AI); not repeated here. Paths are in `D:\Projekty\kam_remake_ref` (`c24539f`). Tags: **O** Observable, **I** Internal. Changelog: no entry after r16397 touches reconnect (the "r_____" block has 3 unrelated fixes, `Changelog.txt:17-21`). The fix "crash on a player reconnecting while the Host already quit to the lobby" is inside r16397 (`Changelog.txt:44`).

## 1. Model: there is no state transfer

- **I** Reconnect is a socket re-join by the same live game process. The client keeps its whole simulation and stops ticking; nothing but the missed commands is sent. No save, no world snapshot, no hash check on return. The tick gate is `NetGameState = lgsGame` (`src/game/KM_Game.pas:3259`), so while `lgsReconnecting` the client's tick does not advance.
- **O** A new process cannot rejoin: the join path (menu, server list "State: Game", `KM_GUIMenuMultiplayer.pas:524,844,937`) goes through `HandleMessageAskToJoin`, which refuses with `TX_NET_GAME_IN_PROGRESS` (742 "Cannot join while the game is in progress") when the host is not in the lobby (`KM_Networking.pas:1260-1261`). There is no menu entry, no rejoin button and no saved "last match" for reconnecting. A crashed client that restarts the game is out for good.
- **O** Trigger is automatic only: socket loss or server-side kick during `lgsGame`/`lgsReconnecting` calls `GameMPDisconnect` (`KM_Game.pas:984,1095-1104`), which sets `OnJoinFail` to itself and calls `AttemptReconnection`. Outside those states it is a normal disconnect: `StopGame(grDisconnect, TX_GAME_ERROR_NETWORK(347) + reason)` (`:1105-1109`).

## 2. Sequence (client C, host H, server S)

1. **I** `AttemptReconnection` stores a timestamp (`KM_Networking.pas:1225-1229`). After `RECONNECT_PAUSE` 3000 ms (`KM_NetConsts.pas:37`, checked `KM_Networking.pas:2649`) `DoReconnection` runs (`:1232-1244`): local chat line `TX_NET_RECONNECTING` (754, "Attempting to reconnect to the game...", system colour), drops the old client socket without freeing state, calls `Join(sameAddress, samePort, sameNick, sameRoom, aIsReconnection=True)` and restores the old slot index. State becomes `lgsReconnecting` (`:359-360`).
2. **I** S `mkJoinRoom`: no password once the game has started (`KM_NetServer.pas:865-870`); only the game revision is compared, mismatch -> `TX_NET_HOST_GAME_VERSION_DONT_MATCH` (1362) and kick (`:547-552`). S answers `mkConnectedToRoom` (`:557-561`).
3. **I** C in `lgsReconnecting` skips the auth challenge and sends `mkAskToReconnect(nickname)` to the host, then resets `fJoinTimeout` (`KM_Networking.pas:1721-1738`). Only a small packet set is accepted in this state (`KM_NetConsts.pas:31-33`).
4. **I** H `CheckCanReconnect(slot)` (`KM_NetRoom.pas:774-786`): unknown nickname -> -2 silent; slot still marked `Connected` (the old socket not yet noticed lost) -> -2 silent; slot `Dropped` -> `TX_NET_RECONNECTION_DROPPED` (757); else OK.
5. **I** On OK (`KM_Networking.pas:1766-1781`): H sets the slot's new server index and `Connected := True`, resends the player list, sends C `mkReconnectionAccepted`, sends all others `mkClientReconnected(C)`, sends C `mkResyncFromTick(H.fLastProcessedTick)`, and posts `TX_NET_HAS_RECONNECTED` (741 "%s has reconnected", join colour).
6. **I** C on accept: state `lgsGame`, retry cancelled, C sends all others `mkResyncFromTick(C.fLastProcessedTick)` (`:2213-2221`). Each other client on `mkClientReconnected` sends C a `mkResyncFromTick` too (`:2223-2230`).
7. **I** A `mkResyncFromTick(t)` receiver resends its own commands for ticks `t..fLastSentCmdsTick` to that peer (`KM_GameInputProcess_Multi.pas:400-406`). Catch-up is therefore each peer's own command stream, in both directions; ticks already past on the receiver are ignored (`:376-385`, "receiving commands too late will happen during reconnections"). Random-check CRCs missed meanwhile are tolerated, desync shows later (`:478`).
8. **O** After step 6 the lockstep resumes by itself: the first tick whose commands all arrived clears the wait overlay (`KM_Game.pas:3073-3074`). There is no "synchronising" screen or progress bar, and no fast-forward: the client had not advanced, others had not advanced either (see 4).

## 3. What others see; does the match pause

- **O** Lockstep means the match pauses for everyone. Server broadcasts `mkClientLost`; each peer only marks the slot `Connected=False`, not `Dropped` (`KM_Networking.pas:1923-1959`; host also posts `TX_NET_LOST_CONNECTION` 739 "%s lost connection" in the chat). `NoNeedToWait` is false for a non-dropped human (`KM_NetRoom.pas:219-222`), so every tick waits for that slot (`KM_GameInputProcess_Multi.pas:410-417`).
- **O** After more than `max(10, speed)` consecutive waiting ticks the wait overlay opens (`KM_Game.pas:3265-3267`): "Waiting for players:" (577) + names; names of `Dropped` players go on a second line under "Waiting for disconnected players data:" (964) (`KM_InterfaceGamePlay.pas:2693-2712`). It closes as soon as commands arrive (`KM_Game.pas:3073`).
- **O** Host-only button "Drop Players" (607) is disabled for `NET_DROP_PLAYER_MIN_WAIT` = 15 s (`KM_Defaults.pas:399`) with the label "The host will be allowed to drop these players after %d seconds" (608), then "The host is now allowed to drop these players" (609) (`KM_InterfaceGamePlay.pas:2716-2724, 4313-4326`). Confirm text 613 "Are you sure you want to permanently drop these players?". Button hidden for non-hosts.
- **O** Drop is final: `DropPlayers` kicks the socket and sets `Dropped=True`, chat `TX_NET_DROPPED` (752 "The host dropped %s from the game") (`KM_Networking.pas:443-465`). The hand is not defeated here (compare match-network.md 3: voluntary quit does defeat). Nothing is held for the slot beyond that: the slot is held indefinitely until the host drops it.

## 4. The reconnecting player's screen

- **O** Same overlay as above (the player is also waiting for commands), but while `IsReconnecting` (`lgsReconnecting` or retry timer set) the text is `TX_MULTIPLAYER_ATTEMPT_RECONNECTING` (611, "The connection to the server was lost. Attempting to reconnect...", `libx` line 600), Drop button hidden, delay label empty (`KM_InterfaceGamePlay.pas:2685-2691, 4315-4316`). "Quit to Menu" (336) stays; it asks 612 "Are you sure you want to quit?" and then `StopPlay(grCancel)` (`:2789-2817`).
- **O** Chat input is blocked while reconnecting (`KM_GUIGameChat.pas:143-145`, `KM_Networking.pas:1135`).

## 5. Limits, timeouts, failures

| Case | Value / text | Source |
|---|---|---|
| Pause before each attempt | 3 s | `KM_NetConsts.pas:37` |
| Per-attempt query timeout | 8 s `JOIN_TIMEOUT`, then `TX_NET_QUERY_TIMED_OUT` (751 "Query timed out") -> `OnJoinFail` -> next attempt | `KM_NetConsts.pas:36`, `KM_Networking.pas:2652-2656` |
| Number of attempts / total window | None: `OnJoinFail` is `GameMPDisconnect`, which re-arms the retry (`KM_Game.pas:1100`). Unlimited until accepted, refused hard, or the player quits | **I** |
| Server drops a silent client | `AutoKickTimeout`, default 20 s, `mkKicked(TX_NET_KICK_TIMEOUT 758 "Disconnected by the server: Timeout detected")` | `KM_ServerSettings.pas:165`, `KM_NetServer.pas:428-431` |
| Slot held | Until the host drops it (15 s minimum wait, then manual) | section 3 |
| Left voluntarily (menu quit, grWin/grDefeat exit) | `AnnounceDisconnect(lastSentCmdsTick)` then `Disconnect` (`KM_GameApp.pas:609-620`); host sets `Dropped` and defeats the hand (`KM_Networking.pas:1440-1447`); a later attempt only comes from the same process, which has stopped the game, so voluntary return is impossible | **O/I** |
| Dropped by host, then client tries | `mkRefuseReconnect(757)`: chat "Reconnection failed: The host decided to continue playing without you :(" (756 + 757) (`KM_Networking.pas:1789-1797`) | **O** |
| Silent refusals (-2, or id <= 0) | no message; client retries | `:1792` |
| Game version mismatch | 1362, kick; same for a different `.exe` CRC at the first join (747 "Your data files do not match the host") | `KM_NetServer.pas:547`, `KM_Networking.pas:1914` |
| Desync after return | none checked at accept; random check mismatch reported later as in match-network.md section 2 | **I** |

- **I** A refusal does not stop the loop: after `mkRefuseReconnect` the code still calls `OnJoinFail('')`, i.e. `GameMPDisconnect`, which keeps the state `lgsReconnecting` and retries (`:1795-1796`, `KM_Game.pas:1097-1103`). A dropped player therefore sees the failure line every ~3 s until choosing Quit (inference from code, not run).
- **I** Hosted server on the host's PC dies with the host: clients get `ForcedDisconnect` -> `TX_NET_SERVER_STOPPED` (760 "Server stopped responding") -> same retry loop, which cannot succeed (`KM_Networking.pas:473-476`). On a dedicated server the host drop is `mkReassignHost` to the first client in the room (`KM_NetServer.pas:598-622`), the new host then accepts reconnects; if the old host had quit deliberately, the new host defeats its hand (`KM_Networking.pas:1364-1370`). If every client lost the server and one returns first, it becomes host, marks all other humans disconnected and carries on (`:1721-1731`; `KM_NetRoom.pas:659-667`).
- **O** If the host had meanwhile returned to the lobby, the late client would receive a player list without itself and leave (`KM_GUIGameAllies.pas:171`, `KM_Networking.pas:1397-1399`); the crash on that path is fixed in r16397.

## 6. Widgets: wait overlay (shared with reconnect), `KM_InterfaceGamePlay.pas:1090-1118`

`Panel_Main` is the full game view. Coordinates are in the child's parent; W/H = `Panel_Main.Width/Height`; `cx` = `W div 2`.

| Widget | Type | Pos / size | Anchors | Content |
|---|---|---|---|---|
| `Panel_NetWait` | TKMPanel | 0,0 / W x H | stretch | hidden at start |
| `Bevel_NetWait` | TKMBevel | -1,-1 / W+2 x H+2 | stretch | default back/edge alpha (`KM_ControlsBase.pas:245-251`), default colour black (`:266-269`) |
| `Panel_NetWaitMsg` | TKMPanel | 0, H/2-200 / W x 400 | centre | container |
| `Image_NetWait` | TKMImage | cx,40 / 0x0, texture 556, `rxGui` (default RX), centred | default | hourglass-type sprite; not opened here |
| `Label_NetWait` | TKMLabel | cx,77 | default | `fntOutline`, `taCenter`; message; `|` splits lines |
| `Label_NetDropPlayersDelay` | TKMLabel | cx,115 | default | `fntOutline`, `taCenter`; empty while reconnecting |
| `Panel_NetWaitButtons` | TKMPanel | 0,140 / W x 80 | default | |
| `Button_NetQuit` | TKMButton | cx-150,0 / 300x30 | default | `bsGame`, text 336 |
| `Button_NetDropPlayers` | TKMButton | cx-150,40 / 300x30 | default | `bsGame`, text 607, host only |
| `Panel_NetWaitConfirm` | TKMPanel | 0,180 / W x 140 | default | hidden |
| `Label_NetWaitConfirm` | TKMLabel | cx,10 | default | `fntOutline`, `taCenter`; 612 or 613 |
| `Button_NetConfirmYes` | TKMButton | cx-150,40 / 300x30 | default | `bsGame`; caption 336 or 607 |
| `Button_NetConfirmNo` | TKMButton | cx-150,80 / 300x30 | default | `bsGame`, text 614 "Cancel" |

Label colour is the `fntOutline` default (no colour argument passed). There is no reconnect-only screen.
