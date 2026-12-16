# Risk audit 8.1, risk 1: lockstep turn gate

Scope: `git diff 40e0da2b..main`, turn pacing and command scheduling only (`MatchPacer`, `Host::mayRun`/`seal`,
`TurnScheduler`, `TurnInbox`, `PeerRouter` in the Match phase, `GameSession::advance`, the shell's guest/host match
service). Lobby, menu and render code are out of scope. Every finding below was checked in the code.

Verdict: **approve with fixes**: 0 blocker, 2 major, 3 minor.

## What holds (verified, no finding)

- Same turn at the same tick on every peer. Every command goes through `Host::seal`, which sends one bundle per key to
  every peer that is not lost, including the host's own player over loopback (`host.cpp:131-151`). Each machine
  enqueues the bundle in `preTick` at its key (`match_pacer.cpp:50-62`). `mayTick` blocks a tick whose bundle is
  missing (`match_pacer.cpp:44-48`, `turn_inbox.cpp:28-30`).
- No lost or duplicated turns. Keys are sealed contiguously (`turn_scheduler.cpp:22-28`), sent over a reliable,
  ordered ENet channel and flushed at once (`enet_transport.cpp:174-190`). The inbox refuses stale and duplicate keys
  (`turn_inbox.cpp:8-14`). The decoder checks that the ack count equals the command count (`message.cpp:38-51`).
- Host controllers run only on the host and reach the world through the scheduler (`host.cpp:114-129`). The guest has
  none (`game_session.cpp:108-117`).
- No hashed containers, floats, addresses or wall-clock time reach the sim on this path. The inbox uses `std::map`.
  RTT and `nowMs` only choose D, at Start (`input_delay.cpp`, `peer_router.cpp:84-92`).
- Peers are added to the host at MatchBegin, before the host's first frame, so turns 0..D-1 go to everyone
  (`shell.cpp:256-284`, `peer_router.cpp:151-162`). Peer ids do not collide: loopback 1, stand-in 2, ENet from 3.
- `setDelay` keeps sealing gap-free when D grows or shrinks, and `mayRun` reads the current D (`host.cpp:89-94`), so
  the adaptive D of 8.4 fits the current code.
- Test `tests/game/match_pacer_test.cpp:118` checks that a host with AI and a lagging guest have equal hashes at every
  tick.

## Findings

**[major] src/game/src/shell.cpp:444-449, 965-970: a host that leaves the match freezes its guests for good.**
Defect: with remote humans, `EndMatch` on the host runs `returnToLobby()`. That closes the match and reopens the room
but keeps the guests connected. On the router's next poll, `enterLobby()` runs (`peer_router.cpp:62-64`), and from then
on the guests' `TickDone` and `Intent` messages are dropped. The guest throws away every lobby event during its match
(`shell.cpp:855`, `static_cast<void>(m_remote->poll())`), so it never sees the reopened state. It keeps waiting for
turn k+1 and shows nothing, because 8.1 has no waiting overlay.
Failure: the host loses, opens Results and clicks Back. Every guest stands still forever. If the host then starts again,
`MatchStarter` waits for `MatchLoaded` from those guests. Nothing sends it, because `takeSnapshot` is read only in
`remoteLobbyFrame`, and there is no start timeout. The host hangs on the loading page until the guests quit.
A related trap: `TurnBundle` carries no match or start id, and `RemoteLobby` keeps every bundle in `m_turns` across
starts (`remote_lobby.cpp:100-101`). Once 8.2/8.7 add a way back to the lobby, bundles left over from the old match can
reach the next match's inbox, and keys above 0 would be taken as future turns.
Fix: in `Shell::returnToLobby` (`shell.cpp:965-970`), when `m_router` is in the `Match` phase, disconnect each
handed-over peer with `DisconnectReason::Closed`. Guests already map that to TX 610 (`shell.cpp:857-862`). This needs a
`PeerRouter::endMatch()` that disconnects `m_handedOver` (`peer_router.cpp:151-162`). Also clear `m_turns` in
`RemoteLobby::handleStart` on `MatchStart` (`remote_lobby.cpp:108-119`). 8.2 decides whether this becomes a
`MatchEnded` message instead.
Missing test: in `tests/game/join_flow_test.cpp`, a host router in the Match phase, then `endMatch()`, then the guest's
`RemoteLobby::left()` is set.

**[major, trap for 8.2] src/net/include/kr/net/enet_transport.hpp:21-25, src/net/src/enet_transport.cpp:202-206: ENet
decides the drop, not the 15 s rule.**
Defect: listeners and joiners are built with the default `EnetOptions` (`shell.cpp:750`). That means ENet's own timeout
(32 retries, at least 5 s, at most 30 s) is the only way a peer is lost today. Servicing is single-threaded, so a guest
whose main loop is blocked (a Windows modal window drag, a long load) stops answering. ENet then drops it somewhere
between 5 and 30 s depending on its RTT. The exact moment is not measured here (uncertain).
There is a second problem for 8.2. `disconnect()` uses `enet_peer_disconnect_later`, which waits until the queued
reliable packets are delivered. For a dead peer they never are, so the `Disconnected` event, and with it
`PeerRouter::lose` and `Host::peerLost`, arrives only when ENet times out. A 15 s drop sent through the router would
keep the host gated for up to another 30 s.
Failure: a guest drags its window for about 10 s and is thrown out with no drop button. Or the host drops a dead peer
after 15 s and everyone still waits.
Fix for 8.2: set `EnetOptions::timeoutMinimumMs`/`timeoutMaximumMs` explicitly above the app's drop time, in
`shell.cpp:750` and in the joiner's `connect`. Give the drop path a `PeerRouter::drop(peer)` that calls
`Host::peerLost` at once, then `enet_peer_disconnect` (not `_later`).
Missing test: `tests/host/peer_router_test.cpp`, a dropped match peer frees `Host::mayRun` in the same poll.

**[minor] src/host/src/host.cpp:183-189 with src/game/src/game_session.cpp:110: a speed change is not sent to the
guests.**
Defect: `requestSpeed` counts only undefeated humans. Once every remote human is defeated but still connected (still
paced), the host accepts F5-F8, while each guest keeps the speed from `MatchStart` (`m_guestSpeed`).
Failure: the host shows x3 but the gate holds it to the guest's x1 rate, in bursts of D ticks followed by stalls. There
is no desync.
Fix until 8.4: in `requestSpeed`, also refuse while any peer is `paced && !lost`. 8.4 must send the speed (and the
pause) to the peers. A held host already stalls guests correctly, because it seals nothing.
Missing test: in `tests/host/host_pacing_test.cpp`, `requestSpeed` is refused while a paced peer is still in the match.

**[minor, trap for 8.2/8.4] src/host/include/kr/host/host.hpp:60-64: only the host knows who is being waited for.**
`TickDone` goes only to the host. A guest sees only a missing turn and cannot tell a lagging peer from a host pause (a
held host just stops sealing). Remake's overlay lists the waited-for players on every machine.
Fix for 8.2: a host-to-peer message (for example `Waiting{peers}`, with a protocol bump). Expose the blocking peers
from `Host`, for example `blockingPeers(tickCount)` beside `mayRun`. 8.4 should send the pause on the wire so that a
guest's 15 s timer does not run during a pause.
Missing test: none until the message exists.

**[minor] src/game/src/match_screen.cpp:564-567, src/game/src/shell.cpp:1365: terrain edits skip the host.**
Defect: with `--terrain-editor`, `queueEdit` calls `world.enqueue` directly on the local world, not through the host.
`--terrain-editor` excludes only `--scenario` (`command_line.cpp:232-241`), so a developer can host or join with it.
Failure: one edit, and the machines diverge silently. This affects development runs only.
Fix: in `enterMatch`, pass `.terrainEditor = m_options.terrainEditor && !guest && inputDelay == 1`, or better a
`remoteHumans` flag (`shell.cpp:1364-1369`, call site `shell.cpp:1252-1256`).
Missing test: the 8.3 hash report will catch this class. No separate test.

## Missing critical tests (determinism)

1. Host + 2 guests, guest B lost mid-match (`Host::peerLost`). Host and guest A keep equal state hashes at every tick,
   and the host is no longer gated by B. Today only the gate is unit-tested (`tests/host/host_pacing_test.cpp:79`); the
   pacer run has one guest (`tests/game/match_pacer_test.cpp:118`). Place: `match_pacer_test.cpp`, the same harness.
2. The same harness with D changed mid-run (`scheduler().setDelay` up and down). Equal hashes and no tick without its
   turn. This pins what 8.4 builds on.

## Notes for 8.2-8.4 (no defect)

- Deviation #96 (a remote player's extra lag) is the largest rework in line: option (b) of
  `network-session.md` section 11 rewrites `TurnScheduler`, `TurnInbox`, `TurnBundle` and `SavedTurns`. Decide (a) or
  (b) before any 8.4 slice builds on `TurnScheduler::sealThrough`'s single key per seal.
- RTT is sampled only in the Lobby phase (`peer_router.cpp:84-92`). The adaptive D needs Match-phase samples, a one-line
  gate change.
- A stall drops time on both sides with no catch-up (`game_session.cpp:80-86`). The rejoin in 8.8 needs its own
  catch-up, as ADR-0043 point 2 already says.
