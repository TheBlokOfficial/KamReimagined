# Reconnect to a running lockstep match: engine practice

Stage 8.8 input. Researched on the web on 2026-12-19. Source quality is mixed: Wildfire Games' trac and the Spring forum
blocked fetching (Anubis), so some items rest on search summaries and are marked "unverified". Findings about Age of
Empires II DE and StarCraft II are thin and mostly player reports.

## Per engine

### 0 A.D. (verified from source; best-documented rejoin)

- Supported. `OnAuthenticate` sets `isRejoining` when a disabled player assignment has the same name; the client then goes
  `HANDSHAKE -> AUTHENTICATE -> PREGAME -> JOIN_SYNCING -> INGAME`.
- State transfer: snapshot plus command tail. The server asks a connected in-game session (`m_Sessions.at(0)`, assumed to
  be the local player) for a serialized simulation state (`CNetFileTransferer`, request type REJOIN), stores it as
  `m_JoinSyncFile` and sends it to the rejoiner. The server also keeps every command per turn (`m_SavedCommands[turn]`).
  After the rejoiner loads, `OnJoinSyncingLoadedGame` replays the saved commands after its turn, then registers the client
  with the turn manager.
- Match keeps running; the rejoiner deserializes (long) and then simulates the missed turns. Source:
  [NetServer.cpp](https://sources.debian.org/src/0ad/0.28.0-3/source/network/NetServer.cpp); a trac ticket summary (search
  result, unverified) says the same flow and that some players "can't rejoin anymore ... due to extensive lag after the
  loading screen" ([ticket 3643](https://trac.wildfiregames.com/ticket/3643)).
- Slot: held by the disabled assignment, matched by old GUID, then by username. GUIDs are regenerated per connection (code
  TODO: "if GUIDs were stable, we should use them instead"). So identity is the name: weak.
- Pause: pausing is client-driven (`m_PausingPlayers`); the source shows no automatic pause on a disconnect. The rejoiner
  is told who is currently pausing.
- UI: `CRejoinedMessage` is multicast to all; late observers are governed by a lobby option (`network.lateobservers`).
- Pitfalls: ten-year-old ticket, rejoin gave an out-of-sync hash for all players (search summary,
  [ticket 2588](https://trac.wildfiregames.com/ticket/2588), unverified, since fixed); rejoin with AI players was
  historically broken (same source); a forum thread reports rejoin as spectator instead of player in some cases
  ([topic 125366](https://wildfiregames.com/forum/topic/125366-rejoining-games-as-spectators-instead-of-player-in-some-cases)).

### Factorio (lockstep; developer posts)

- Supported; this is the normal join path, also used for late joiners. State transfer: full map (save) from the server,
  uploaded in the background "while others are playing the game"; the server stores the inputs made meanwhile and sends
  them after. Source: [FFF-149](https://factorio.com/blog/post/fff-149), [FFF-147](https://factorio.com/blog/post/fff-147).
- Catch-up: the client loads the map and then runs the simulation "as fast as possible" (no rendering pacing) until it
  reaches the server tick. Existing players are not held back; the server does not slow for slow clients (wiki).
  A joining player who cannot catch up or has a too-slow download can cancel without affecting others (FFF-149). The
  drop threshold is doubled during map transfer
  ([wiki, version note 0.11.19](https://wiki.factorio.com/Multiplayer)).
- Pitfalls (forum reports, unverified): catch-up uses one CPU core and fails when the server ticks faster than the client
  can simulate; the workaround is that another player pauses the game
  ([thread](https://forums.factorio.com/32384)); slow map transfer, about 10 minutes for 22 MB in one 2.0.8 report
  ([thread](https://forums.factorio.com/viewtopic.php?p=627689)). FFF-415 describes fixing edge cases where a joiner made
  an auto-paused server resume too early (search summary).
- Slot/identity: not comparable (co-op, no AI takeover; a character persists).

### Spring / Recoil (partly unverified)

- Late join and rejoin exist; state transfer is replay of the command log from the start ("join in progress via
  re-simulation"), not a snapshot. Source: [Forrest Thoughts](https://www.forrestthewoods.com/blog/synchronous_rts_engines_2_sync_harder/)
  quotes a reader saying so; Spring forum threads (search summaries, unverified:
  [thread](https://springrts.com/phpbb/viewtopic.php?p=292039)) say a snapshot was rejected because assembling state by a
  different path risks obscure desyncs and the state is tens of MB.
- Catch-up: the client re-simulates the full history at maximum speed; the server once sent the current frame so the
  client could measure its lag, but that was reported broken from 96.0 (search summary, unverified). The Recoil netcode
  overview says that jumping to a time (replay, or rejoin at the current state) is not possible
  ([netcode overview](https://beyond-all-reason.github.io/spring/articles/netcode-overview), search summary only; the
  page itself returned 404 when fetched).
- Slot: a dropped player's units stay idle; identity by name and password in the lobby (general knowledge, unverified).

### OpenRA (verified from source)

- No mid-game join or rejoin in the current core. `OrderManager` creates order queues only for clients present at
  `StartGame`; a packet from an unknown client throws "Received packet from disconnected client". A disconnect is a marker
  on a shared frame, after which the client's queue is removed and `World.OnClientDisconnected` runs (the slot's units
  can be handed to the game's rules, for example defeat). A sync mismatch makes the game "unusable".
  Source: [OrderManager.cs](https://github.com/OpenRA/OpenRA/blob/bleed/OpenRA.Game/Network/OrderManager.cs).

### Age of Empires II DE and StarCraft II (unverified)

- AoE2 DE: no evidence of rejoin; player reports say a disconnected player is out of the match. AoE3 DE added "reconnect"
  after out-of-sync (title only, mechanism not described:
  [forum](https://forums.ageofempires.com/t/aoe-3-de-got-reconnect-feature-to-multiplayer/170548.md)). No AI takeover found.
- StarCraft II: ladder "Attempting to Reconnect" is about transport; a post on CoH2.org (secondhand, unverified) says SC2
  has a replay-based reconnect that fast-forwards to the disconnect point, mainly used in tournaments. Forrest Thoughts
  says he does not believe any Blizzard game supports reconnection. Disconnected players are dropped after a timeout
  (Blizzard staff, forum).

## General approaches (Forrest Thoughts, 2011 article)

Full resync from peers "a few minutes to half an hour"; re-simulation from scratch about an hour for a two-hour game on
many machines; best idea (untested by him): save at disconnect, reload on reconnect, then only a few minutes of ticks to
catch up. Source: [article](https://www.forrestthewoods.com/blog/synchronous_rts_engines_2_sync_harder/).

## Comparison

| Engine | Rejoin | State transfer | Match during catch-up | Catch-up | Identity | Confidence |
|---|---|---|---|---|---|---|
| 0 A.D. | yes | snapshot from a peer + command tail from server | runs on, pause is manual | simulate missed turns | name (GUID regenerated) | source |
| Factorio | yes | save from server + queued inputs | runs on | uncapped simulation, one core | n/a | dev posts |
| Spring | yes | command log from start (reported) | runs on | re-simulate everything | name/password (unverified) | mixed |
| OpenRA | no | none | n/a | n/a | n/a | source |
| AoE2 DE / SC2 | not found / tournament only | unknown | unknown | replay fast-forward (SC2, unverified) | unknown | weak |

## Takeaways for this project

1. Snapshot plus command tail is the only variant that scales with match length. Log-from-start grows with the match
   (Spring, Forrest Thoughts); this project's save is deterministic state, so the host can send its own save (the host is
   authoritative, so no peer has to be asked, unlike 0 A.D.'s `m_Sessions.at(0)` assumption that fails when the rejoiner is
   alone).
2. The match must not wait for the rejoiner unless the design chooses to: Factorio and 0 A.D. keep running, and the
   host queues all commands issued during transfer. The host needs a cap on the queued tail and an owner-visible way to
   cancel (Factorio: cancelling bothers nobody). A manual pause by others is the common rescue when catch-up cannot
   converge.
3. Catch-up needs simulation without rendering or pacing, and a stop condition: if the rejoiner's tick rate is below the
   host's, the tail never ends (Factorio forum, 0 A.D. ticket). Measure the lag per second and abort or request a pause
   when it does not shrink.
4. Identity must not be a name or a per-connection id (0 A.D.'s weakness). Issue a secret token or slot key at match start
   and match it on return; hold the slot frozen or AI-controlled with a timeout.
5. Verify immediately after catch-up with the state hash at a known tick; desync after rejoin is the recurring bug
   (0 A.D. ticket 2588, Spring's "different assembly path" argument, AoE3 DE adding reconnect after out-of-sync). A rejoin
   test, "save, load, continue gives the same hash", belongs in the critical tests.
