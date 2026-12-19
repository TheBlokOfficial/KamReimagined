# Match reconnect: returning to a running multiplayer game (stage 8.8)

Extends [match-network.md](match-network.md) section 3 (timeouts, `mkAskToReconnect`, chat block, drop without AI). Paths in `D:\Projekty\kam_remake_ref` (`c24539f`). **O** Observable, **I** Internal. No changelog entry after r16397 touches reconnect (`Changelog.txt:17-21`); the fix of a crash on a player reconnecting while the host already quit to the lobby is in r16397 (`Changelog.txt:44`).

## 1. Model: there is no state transfer

- **I** Reconnect is a socket re-join by the same live process. The client keeps its simulation and stops ticking (tick gate `NetGameState = lgsGame`, `src/game/KM_Game.pas:3259`); only missed commands are sent. No save, snapshot or hash check on return.
- **O** A new process cannot rejoin: the join path (server list "State: Game", `KM_GUIMenuMultiplayer.pas:524,844,937`) refuses with 742 "Cannot join while the game is in progress" when the host is not in the lobby (`KM_Networking.pas:1260-1261`). No menu entry, no rejoin button, no saved "last match"; a restarted client is out for good.
- **O** Trigger is automatic only: socket loss or server kick during `lgsGame`/`lgsReconnecting` calls `GameMPDisconnect` (`KM_Game.pas:984,1095-1104`), which re-arms itself as `OnJoinFail` and calls `AttemptReconnection`. Otherwise `StopGame(grDisconnect, 347 + reason)` (`:1105-1109`).

## 2. Sequence (client C, host H, server S)

1. **I** After `RECONNECT_PAUSE` 3000 ms (`KM_NetConsts.pas:37`; `KM_Networking.pas:1225-1229,2649`) `DoReconnection` (`:1232-1244`) posts local chat 754 "Attempting to reconnect to the game..." (system colour), drops the old socket keeping state, and joins the same address, port, nick and room with `aIsReconnection`, keeping the slot index; state `lgsReconnecting` (`:359-360`).
2. **I** S: no password after start (`KM_NetServer.pas:865-870`); revision mismatch -> 1362 and kick (`:547-552`); else `mkConnectedToRoom` (`:557-561`).
3. **I** C skips the auth challenge, sends `mkAskToReconnect(nickname)`, resets `fJoinTimeout` (`KM_Networking.pas:1721-1738`); only a small packet set is accepted meanwhile (`KM_NetConsts.pas:31-33`).
4. **I** H `CheckCanReconnect` (`KM_NetRoom.pas:774-786`): unknown nickname, or slot still `Connected` (old socket not yet noticed lost) -> -2 silent; `Dropped` -> 757; else OK.
5. **I** On OK (`KM_Networking.pas:1766-1781`) H rebinds the slot, resends the player list, sends C `mkReconnectionAccepted`, others `mkClientReconnected`, C `mkResyncFromTick(H.fLastProcessedTick)`, and posts 741 "%s has reconnected" (join colour). C goes to `lgsGame` and asks every peer to resync from its own last tick (`:2213-2230`).
6. **I** A `mkResyncFromTick(t)` receiver resends its own commands for ticks `t..fLastSentCmdsTick` (`KM_GameInputProcess_Multi.pas:400-406`); ticks already past are ignored (`:376-385`); missed random-check CRCs are tolerated (`:478`).
7. **O** Lockstep resumes by itself: the first tick with all commands clears the wait overlay (`KM_Game.pas:3073-3074`). No "synchronising" screen, no progress bar, no fast-forward: nobody advanced meanwhile (section 3).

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

- **I** A refusal does not stop the loop: `OnJoinFail('')` re-arms the retry (`:1795-1796`, `KM_Game.pas:1097-1103`), so a dropped player sees the failure line every ~3 s until Quit (inference, not run).
- **I** A server hosted in the host's game dies with it: clients get 760 "Server stopped responding" and a retry loop that cannot succeed (`KM_Networking.pas:473-476`). On a dedicated server a lost host is replaced by the first client (`mkReassignHost`, `KM_NetServer.pas:598-622`), who then accepts reconnects and defeats the old host's hand if it quit deliberately (`KM_Networking.pas:1364-1370`). If every client lost the server, the first to return becomes host and marks the others disconnected (`:1721-1731`; `KM_NetRoom.pas:659-667`).
- **O** If the host had meanwhile returned to the lobby, the late client would receive a player list without itself and leave (`KM_GUIGameAllies.pas:171`, `KM_Networking.pas:1397-1399`); the crash on that path is fixed in r16397.

## 6. Widgets: wait overlay (shared with reconnect), `KM_InterfaceGamePlay.pas:1090-1118`

Coordinates in the parent; W/H = `Panel_Main` (full game view) size; `cx` = `W div 2`; anchors default unless noted.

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
