# Phase 8 risk audit, risks 4 and 5: open review fixes and the long determinism run

Read-only audit of `main`. Reports read: sim-determinism.md, protocol-snapshot.md, turn-gate.md, ext-tool-review.md,
ext-tool-review-8.8-8.9a.md, and docs/backlog.md. Nothing was built or run.

## Risk 5: open review fixes

Result: 0 blocker, 0 major open. 3 minor and 2 nits open. Everything else from the five reports is fixed on `main`,
or covered by a test.

### Open, ranked

1. [minor] tests/net/message_test.cpp (no mutation test) - protocol-snapshot.md "missing tests": there is no seeded
   random single-byte mutation loop over `decodeMessage` (grep for mutat/flip/fuzz in tests/net finds nothing). Fix: add
   a case that mutates each sample message 10k times from a fixed seed and asserts no crash and, when it decodes,
   that re-encoding gives the same bytes. The decoder has grown many messages since (protocol 12, kinds 21-25), so
   this is the cheapest guard.
2. [minor] src/net/src/enet_transport.cpp:212 - `disconnect` still uses `enet_peer_disconnect_later`, which waits for
   queued reliable packets. For a dead peer the `Disconnected` event arrives only at ENet's timeout (the default
   `timeoutMinimumMs` is now 30000, enet_transport.hpp:21). The 8.8 Away and DropRequest design avoids the 15 s race
   (a drop goes through `peerLost`), so this is only a delay in freeing the slot or the transport entry. Uncertain
   whether any caller still waits on the event. Fix: for a drop of a peer already declared lost, call
   `enet_peer_disconnect_now` (it is used at :36) or `enet_peer_disconnect`, not `_later`.
3. [minor] tests/content (no snapshot + turn pipeline test) - sim-determinism.md finding 1 asked for
   `snapshot_peers_run_test.cpp`; it does not exist. The join is now covered in part by
   tests/server/lobby_server_test.cpp:422 (a guest built from the real start snapshot, ENet, hash every 10 ticks, about
   100 ticks) and by tests/game/guest_start_test.cpp. Missing: two guests with different hands issuing commands,
   compared at every tick (not every 10). Fix: see the long-run test below, which should absorb it.
4. [nit] src/server/src/serve_options.cpp:73-82 - the `--help` text does not say that `data-dir` and `maps-dir` from
   `server.properties` resolve against the exe dir, while the same flags on the command line resolve against the cwd
   (ext-tool-review nit 4; main.cpp:104-105 shows the exe-dir rule). Fix: add one line to the help text.
5. [nit] src/net/src/beacon.cpp:42 - `tick` returns false both for an invalid snapshot and for a send failure, so the
   log cannot tell them apart (ext-tool-review nit 5; not re-read, assumed unchanged). Fix: return a distinct status or
   log the reason at the call sites.

### Fixed or consciously deferred (verified in code)

- host leaves the match and freezes the guests (turn-gate, major): fixed. `Shell::returnToLobby` calls
  `PeerRouter::endMatch(KeepPeers, ReturnToLobby)` (shell.cpp:1437, peer_router.cpp:135), and `RemoteLobby::m_turns` is
  cleared (remote_lobby.cpp:220, 247).
- ENet decides the drop (turn-gate, major): fixed in substance. `EnetOptions` has explicit timeouts, 8.8 added Away and
  DropRequest (the remaining part is open finding 2).
- speed change not sent to guests: fixed. `Host::requestSpeed` sends `GameSpeed` to every connected peer (host.cpp:411).
- terrain editor on a networked match: fixed (shell.cpp:1970-1971 `!remotePlayers && inputDelay == 1`).
- turn-gate missing tests 1 and 2: present (host_pacing_run_test.cpp:238 peer lost; match_pacer_test.cpp:357 D raised
  and lowered).
- lobby policy-less room: fixed (lobby_room.cpp:301 refuses unless `m_acceptAnyBuild` is set on purpose).
- kMaxPacketBytes vs snapshot cap: fixed (enet_transport.hpp:17 `kMaxSnapshotBytes + 4096`).
- guest_start fightMode check: fixed (guest_start.cpp:29). Snapshot world version: fixed (`worldVersion` in
  `MatchSnapshot`, message.hpp:250).
- decodeCommands hand range: fixed (message.cpp:58, 372).
- peer that never sends LobbyJoin: fixed (peer_router.cpp:15, 83 `kPendingLimitMs` 60 s).
- no runtime hash exchange: fixed (StateHash messages, match_pacer_test.cpp:297, 324).
- overview.md stale text: fixed (overview.md:40, 51).
- deviations #98 rewritten (deviations.md:99). #102 now matches the code (the details exchange exists in
  net/lan_details.hpp).
- beacon name over 64 bytes: fixed (`net::lanLabel` in lobby_server.cpp:159). `exeDir` from argv[0]: fixed
  (main.cpp:55 `absolute`).
- `decodeSession` hand mismatch: fixed (save_file.cpp:305). `awaitingRejoin` surviving into the Lobby phase: handled
  (peer_router.cpp:483 accepts a LobbyJoin when the phase is not Match).
- Deferred with a backlog entry: B-098 (max-players on admission), B-092 (silent refusals, nick names in outcome
  lines), B-095 (equal lag, deviation #96), B-096 (Linux gate), B-097 (compatibility version), B-100 (chat line
  dropped with a rejoin acceptance). The backlog's own items are not review findings of these reports.
- Not verified: sim-determinism finding 4 (deleted architecture sub-trees; the reports call it "confirm intentional").

## Risk 4: long determinism run with a mid-game save and load

Existing tests, none run:

- tests/content/mission_determinism_test.cpp:254 `[game][determinism][mission][kam][slow]`: a real mission, 9000 ticks,
  save at 4500, hashes every 10 ticks, run A against the loaded run C, with queued commands at the save. Line 583
  (`[... ][ai][save][kam][slow]`, 12000 ticks, save at 6000, controllers saved) adds AI, events and unlocks. Both are
  solo: one hand, no `Host`, no turns, no MP save block.
- tests/game/match_pacer_test.cpp:440 `[game][net][save][determinism]` (no `[slow]`): an MP host save and resume
  through 600 more ticks, gated and ungated, on a multiplayer map ("Across the Desert") with an AI hand; line 737 a
  guest's save continued as host. This is the only MP save and resume with a long tail, but 600 ticks is a minute of
  game time and the tail is short next to the 9000 and 12000 tick solo runs.
- tests/game/match_pacer_test.cpp:126 (host + one guest, 120 ticks, hash at every tick), :357 (D raised and lowered
  mid-run), :297 and :324 (desync hash exchange).
- tests/content/host_delay_test.cpp:301 `[content][host][save][determinism]`, 60 ticks on a small scenario
  ("school_queue_vocabulary"), D 1 to 3, save with turns sealed ahead. host_rejoin_run_test.cpp:257 (cut and rejoin, 60
  ticks).
- tests/server/lobby_server_test.cpp:422, 860, 958 `[server][kam][determinism][slow]`: real ENet match with a guest,
  second match from a clean state, save on a return vote and continue (about 40-100 ticks). soak_test.cpp:105
  `[server][determinism][kam][slow]`: 3000 ticks twice, same hash log, no save, no guest.

Verdict: no single test covers the whole. Phase 8 additions are covered only in short pieces.

Missing:

- A long run (at least 9000 ticks, as the solo test) of a real mission or multiplayer map in a networked match: the
  host plus at least two guests with different hands, all fed only by `TurnBundle`s.
- Commands from several players in the same turns during that long run, not only the host's AI and one scripted hand.
- A mid-game MP save (host and, separately, a guest's save, container 9 with the MP block) followed by a resume through
  the real `PeerRouter`/`LobbyRoom` path, and a rejoin of a guest after the resume, compared to the uninterrupted run.
- Speed changes mid-run (`Host::requestSpeed` through x1 to x3 and back, F5-F8), including a save taken at a changed
  speed (the saved `speedTenths` must come back). Speed only changes pacing, so the check is that hashes stay equal
  and the speed is restored, which no test does beyond host_clock_test.cpp unit tests.
- A D change (`adjustDelay`) in the same long run together with the save and resume (today only the 120-tick run).

What the new test should do: tests/game/mp_long_run_test.cpp (register in tests/CMakeLists.txt), tags
`[game][net][save][determinism][kam][slow]`. Run a networked match of a real multiplayer map for at least 9000 ticks
with host plus two guests; script commands for all three hands from a fixed table and a speed change at about 2000
and 5000 and an `adjustDelay` at about 3000. Hash every 10 ticks on all ends. At tick 4500 save the host (and a
guest), resume from the file through the lobby path, and let one guest drop and rejoin after the resume. Compare the
hash log of the resumed run, tick by tick, with an uninterrupted control run of the same seed and commands (the
`mission_determinism_test.cpp` A/C pattern), and assert equal hashes at every tick after the save, and equal at the end
between host and guests. Reuse the Wire and PeerEnd helpers of host_pacing_run_test.cpp (move them to tests/support/).
