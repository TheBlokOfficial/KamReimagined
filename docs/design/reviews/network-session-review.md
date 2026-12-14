# Review: network-session.md (phase 8, stage 8.1)

Design review of [network-session.md](../network-session.md) (uncommitted, on main `50a4190c`), checked against the
contract (`## Research and review`, `## Workflow`), CLAUDE.md, [ADR-0041](../../decisions/0041-match-loop-and-multiplayer.md)
and [multiplayer.md](../multiplayer.md). Part 1 checks the note's claims about our code and Remake. Part 2 lists findings,
most severe first, each with a fix. Part 3 answers the questions the brief asked. Part 4 lists what to pin with tests.
Remake claims were checked in `D:\Projekty\kam_remake_ref` (read only). ENet claims could not be checked against source: no
copy of `enet.h` exists locally. They are marked *uncertain*.

**Verdict: request changes.** The direction is sound: ENet alone, two reliable channels, peer events in `Transport`, the
host's snapshot, progress reports for host pacing, and a thin path first. But five major holes need fixing in the note
before the ADR addendum and the mapping. Findings: 0 blocker, 5 major, 10 minor.

## 1. Fact table

C = confirmed, W = wrong or wrong in part.

| # | Claim (note line) | V | Evidence |
|---|---|---|---|
| 1 | `Transport` = send + poll, reliable ordered, one thread (:24-25) | C | `src/net/include/kr/net/transport.hpp:18-30` |
| 2 | `LobbyRoom::removePeer` exists, `Host` has no remove (:28) | C | `lobby_room.hpp:59-61`; `host.hpp:32-115` |
| 3 | Five `poll()` consumers (:35, :196) | W | There are seven readers: `dev_guest.cpp:51`, `game_session.cpp:165`, `:171`, `lobby_session.cpp:353`, `:355`, `server/src/soak.cpp:176-178`, plus `Host::poll` (`host.cpp:39`), `LobbyRoom::poll` (`lobby_room.cpp:100`) and `TurnInbox::receive` (`turn_inbox.cpp:18`) inside them |
| 4 | Peers already gate on `TurnInbox::ready` (:152-153) | C | `game_session.cpp:75-81` |
| 5 | After a stall `FixedStepLoop` catches up at 5 ticks per frame (:173) | W | `m_loop.advance` has already taken the frame's ticks out of the accumulator (`fixed_step_loop.hpp:42-44`, "always < tickNs()"), and the `break` at `game_session.cpp:79-81` throws the rest away. A stall drops time. There is no catch-up (M3) |
| 6 | The host seals key `nextKey + D - 1` (:139) | C | `turn_scheduler.hpp:26-29`, `:44-47` |
| 7 | Mission events **and the rules** travel in the world blob (:135-136) | W | Mission events and the seed are world state (`world.hpp:100`, `world_assembly.cpp:520`). The rules do not travel: `loadWorld` "keeps its definitions" of the target world (`world_save.hpp:25-28`), so the peer's rules come from its own `makeRulesWorld(data)` (m1) |
| 8 | Remake delay `Ceil(speed*(maxRTT/200+1.2))`, range 2..32 (:142) | C | `KM_GameInputProcess_Multi.pas:12-13`, `:276-285`. Single human: `MIN_DELAY` |
| 9 | Remake join timeout 8 s, used as the host's pending-peer timeout (:90, :100-101) | W | The 8 s is the **joiner's** timeout waiting for an answer. It is paused while the joiner types a password (`KM_Networking.pas:2651-2655`, `:354`, `:854`) |
| 10 | Remake checks the password before the join (:89-90) | C, but | The server answers `mkReqPassword`. A wrong password gets `mkReqPassword` again, and the joiner stays connected and may retry (`KM_NetServer.pas:865-882`) (M4) |
| 11 | Wire form: u8 version, u8 kind, fields (`message.hpp:170-183`) (:58) | C | `kProtocolVersion` is a `u8` = 3 (`message.hpp:16`) |
| 12 | `MapMissing` (`message.hpp:107`) (:103) | C | It is a `LobbyRequestKind`, not a message kind |
| 13 | zlib is already a dependency (:76-77) | C, but | It is linked only by `data`, privately, and only the inflater exists (`src/data/CMakeLists.txt`, `target_link_libraries(kr_data PRIVATE thirdparty::zlib ...)`). `content` has no zlib and there is no deflate API (M5) |
| 14 | The build label carries a dirty flag (:230) | C, but | The flag is read at configure time. "A plain edit of the tree does not" re-run it (`cmake/KrBuildInfo.cmake:1-3`, `:14-20`) (Q2) |
| 15 | Default port 56789 (:200) | C | `src/menu/include/kr/menu/server_port.hpp:10` |
| 16 | Tick-0 start snapshot taken per match (`game_session.cpp:47`) (:128) | C | As cited |
| 17 | `content::assembleMatch` at `shell.cpp:760-761` (:127) | C | `shell.cpp:761` |
| 18 | Backlog citations `backlog.md:28`, `:140`, `:141-145`, B-066 (:15, :19, :66, :106) | W | `backlog.md` is being edited in the working tree. B-066 is at HEAD `:133` and is gone from the working copy. B-092 is HEAD `:143` and working-copy `:97`. B-062 is HEAD `:142` and working-copy `:96`. Only `:28` matches the working copy (m9) |
| 19 | Content builds a `MatchSnapshot` (slice 8.1d) | W | `content` DEPS are `core data sim` (`src/content/CMakeLists.txt`). A `net` message type is out of its reach (M5) |
| 20 | The 8.1 start is a host-from-game; the menu has create/join dialogs (:200) | C | `src/menu/include/kr/menu/server_windows.hpp:21-33`: Create, Find (join by address) and a **Password** window with `PasswordOk`/`PasswordCancel` |

## 2. Findings

### Major

**M1 Peer events have no defined reader: "skip non-message entries" silently loses disconnects and start messages.**
`network-session.md:35`, `:39-46`, `:196`, `:201`. Each endpoint has exactly one reader, because `poll()` takes
everything (`transport.hpp:28-29`). Today those readers drop every kind they do not know:
- `TurnInbox::receive` counts non-bundles as dropped (`turn_inbox.cpp:16-26`).
- `Host::poll`/`receive` drops everything but `Intent` (`host.cpp:31-59`).
- `LobbyRoom::poll` stops reading once `started()` (`lobby_room.cpp:94`, `lobby_room.hpp:63-66`).

Under variant A as written, these failures follow:
- On a client, `TurnInbox::receive` swallows `Disconnected`, so 8.1g's "disconnect ends the match with a message"
  (:201) never fires.
- At the host, `Host::poll` swallows `Disconnected`, so P1 keeps waiting for a dead peer's `TickDone`. Everyone freezes
  until 8.2, not only "the others stall".
- Between Start and `MatchBegin`, nobody reads `MatchLoaded` or `StartFailed`. The room has stopped polling and `Host`
  drops them, so the start state machine of 8.1e cannot receive its inputs.
- A mid-match `Connected` from a new joiner is skipped. The ENet peer stays connected in a slot, while Remake refuses
  it with "game in progress" (`KM_Networking.pas:1260-1261`).

The note's A-vs-B comparison rates A's cost as "skip"; the real cost is routing.

Fix:
- Keep variant A (peer events in `Transport`), and add one **dispatch rule** to the note. Per process, one owner polls
  each endpoint once per frame and routes each entry:
  - `TurnBundle` goes to `TurnInbox::push`.
  - Lobby kinds go to `LobbyRoom::receive`.
  - `Intent`/`TickDone` go to `Host::receive`.
  - Start kinds go to the start state machine.
  - `Connected`/`Disconnected` go to new `LobbyRoom::peerLost`, `Host::peerLost(PeerId)` and the game.
- `TurnInbox::receive(Transport&)` and the `poll()` loops in `Host`/`LobbyRoom` stay for loopback-only wiring (solo,
  soak, tests).
- Name the owner of the start state machine. Recommendation: `LobbyRoom` keeps the peers until `MatchBegin`, and the
  handover moves from Start to `MatchBegin`.
- Add `Host::peerLost`, which takes the peer out of the pacing set and logs it.
- Answer `Connected` after Start with `enet_peer_disconnect(reason = GameInProgress)`.

This replaces "the five consumers skip non-message entries" in 8.1b. Per M5, 8.1b then touches only `net`.

**M2 The host plays the assembled world while every peer plays the loaded one, and the planned test cannot see the
difference.** `network-session.md:127-135`, `:198`. Step 2 assembles the host's world and step 4 has peers
`loadWorld` the snapshot. Any derived, unsaved state that assembly and load build differently is invisible to the
tick-0 hash: the hash is the save visit, equal by construction. Such state includes passability, region and path
caches, and logistics marks. Commit `e639cc7a` is exactly this class: setup writes reached the passability cache only at
the end of tick 1 on the assembled world, while a loaded world rebuilt it. Hashes were equal at tick 0 and diverged in
tick 1. Slice 8.1d's test ("loaded world hashes equal to the assembled one") would have passed on that bug. In 8.1
there is no hash report (8.3), so such a desync "goes unnoticed" (:182).

Fix:
- The host also starts from the snapshot. After step 3 it replaces its world with `makeRulesWorld(data)` +
  `loadWorld(snapshotBytes)`, so the host, every peer and the replay run one code path from one byte string. This costs
  one load of ~1 MB at Start. AI controllers are outside the world (`save_file.hpp:148-149`) and are unaffected.
- Keep the 8.1d test, but make it compare the **assembled** and the **loaded** world after N ticks (≥ 50, on a real
  `MapsMP` map with commands) tick by tick. That pins the class for solo replays too.
- Carry the host's tick-0 state hash in `MatchSnapshot`. The peer checks it after the load, before `MatchLoaded`. This is
  a cheap guard against a loader that reads the same bytes differently (different build).

**M3 The D reasoning and the owner question rest on a per-peer model that P1 changes, and the catch-up it assumes does
not exist.** `network-session.md:138-145`, `:173`, `:228-229`. Three issues:
- **(a) Stall limit.** With P1, the host waits for `TickDone >= t - D`, so the stall limit is joint, not "RTT/2 >
  (D - 1) ticks". Let g be the host's lead over a peer in ticks and l the one-way latency in ticks:
  - The peer runs when g ≥ l - D + 1.
  - The host runs when g ≤ D - l.
  - A no-stall steady state exists while RTT ≤ (2D - 1) × 100 ms: 500 ms at D = 3, 300 ms at D = 2. The peer starts
    with g = l (it hears `MatchBegin` l later), so above RTT = D × 100 ms the host stalls at first until g settles.
- **(b) Two lag figures.** "300 ms of input lag" is only the host's own player: (D - 1) to D ticks. A remote player's
  command waits RTT more, because its intent first travels to the host, which then keys it `hostTick + D - 1`. The note
  shows the owner one figure where there are two.
- **(c) No catch-up.** A stall drops time (row 5). A peer that stalled stays that much later for good, and the gap is
  closed only by the host stalling under P1. That is fine, and Remake-like (everyone slows), but it contradicts :173.

Fix:
- Rewrite :138-145 with the joint condition and both lag figures.
- Replace the fixed `ceil(3 × speed)` with Remake's own formula, evaluated once at Start and fixed for the match:
  `D = clamp(ceil(speed × (maxRTT/200 + 1.2)), 2, 32)`, with maxRTT from ENet's per-peer RTT measured in the lobby,
  and D = 2 with one human (`KM_GameInputProcess_Multi.pas:281-284`). This is Remake-consistent, so by the contract
  (`## User decisions`) it is the default without asking. It gives Remake's LAN value of 2 at x1, which is what the
  owner's first check (two LAN machines, :204) observes. It survives internet tests by construction, and 8.4 only adds
  the re-evaluation every 40 ticks. *Uncertain*: ENet starts a peer's RTT at a default before samples arrive. Use the
  value after the lobby's ping history (Remake takes the max of the last 20 one-second samples, match-network.md:25), not
  the first reading.
- Strike "caps the catch-up after a stall" at :173 and state "a stall drops time, as a pause does".

**M4 The password and refusal flow differs from Remake's observable one and from the existing Password window.**
`network-session.md:97-101`. The note sends the password inside `LobbyJoin` ("empty for none"). A refusal is
`JoinRefused` followed by a disconnect. Remake connects first. A locked room then answers `mkReqPassword`, the joiner's
Password window opens, and a wrong password asks again on the same connection (`KM_NetServer.pas:865-882`;
`KM_Networking.pas:842-855`). Our menu already has that window (`server_windows.hpp:21-33`: `Password`, `PasswordOk`,
`PasswordCancel`). Under the note, a joiner to a locked room is refused and disconnected without ever seeing the
window, and a typo costs a reconnect. Remake's 8 s timeout is the joiner's. It is paused while the password is typed
(row 9), and the note has no joiner-side timeout at all.

Fix:
- Add a `PasswordRequired` answer that keeps the peer *pending*, not disconnected. The joiner opens the existing
  Password window and re-sends `LobbyJoin` with the password. A wrong password answers `PasswordRequired` again.
- Only the final refusals disconnect: build, fingerprint, room full, name taken, game running.
- Add the joiner-side 8 s timeout, paused while the Password window is open. The host-side pending timeout can stay as
  a guard, longer than 8 s plus typing time, or only while no `PasswordRequired` is outstanding.
- Map each refusal reason to Remake's text id: `TX_NET_YOUR_DATA_FILES` for fingerprint, `TX_NET_GAME_IN_PROGRESS`
  (`KM_Networking.pas:1255`, `:1261`), and the room-full and name texts of `KM_NetRoom.pas:753-770`.
- Wire (8.1c): `JoinRefused{reason}` plus the `PasswordRequired` kind.

**M5 The slice cut breaks a module boundary and two slices exceed one subsystem or the budget.** `network-session.md:193-206`.
- **8.1d** "build `MatchSnapshot` ... (zlib deflate)" in `content`. `content` cannot see `net` types (DEPS `core data
  sim`), and has neither zlib nor a deflate function (row 13). As written, the implementer must either add a dependency
  overview.md does not allow, or stop.
- **8.1b** spans `net`, `host` and `game` ("the five `poll()` consumers", :196). Per M1, the consumers' change is
  routing, not skipping, and it belongs with the wiring slices.
- **8.1e** holds three topics (join check, start state machine, pacing) plus log lines and tests: ~400 lines to write.
  It must also read `lobby_room.cpp` (514 non-blank lines), `host.cpp` and `tests/host/lobby_room_test.cpp` (475). That
  is over the ~22k left after the fixed ~88k + ~40k of the contract's Mapping.

Fix:
- 8.1d produces a plain `content` struct and byte string, `{rulesFingerprint, mapKey, mapHash, mode, colours, start
  tiles, world bytes}`. The `net::MatchSnapshot` message wraps the same fields in 8.1c, and `game`/`host` convert between
  them.
- Compression gets a home: a public `deflate`/`inflate` pair with an output cap in `data`, next to
  `src/data/src/zlib_inflater.cpp`. Otherwise send the snapshot uncompressed in 8.1 (≤ ~1 MB on LAN, :82) and compress
  later. The inflate cap must be explicit, or a small packet can inflate without bound.
- 8.1b becomes `net` only. `Received` gains a kind that defaults to `Message`, and loopback never emits the others, so
  no consumer changes in this slice.
- Split 8.1e along its seams: **8.1e1** join check and pending peers (`LobbyRoom`, M4); **8.1e2** start state machine
  and `Host::peerLost` plus pacing on `TickDone` (`host`).
- 8.1c is codec-only and does not depend on 8.1b, so it can run in parallel with 8.1b (m10).

### Minor

- **m1 The rules do not travel in the world blob.** `network-session.md:135-136`. `loadWorld` keeps the target world's
  definitions (`world_save.hpp:25-28`). Fix: strike "and the rules"; say the fingerprint check at step 4 is the only
  guard for rules equality.
- **m2 Real-socket tests will collide and may trigger the firewall prompt.** Slices 8.1a and 8.1b. `tools/check.ps1`
  runs up to three builds and test runs at once machine-wide (contract `## Checks`), so a fixed test port makes the quick
  suite flaky. Fix:
  - Tests bind `127.0.0.1` (not `ENET_HOST_ANY`, which also avoids Windows' firewall prompt for each new test binary in
    each slot) with port 0, then read the bound port back from the host's address.
  - The fork is IPv6 dual-stack (tech note `:36`), so the 8.1a smoke test connects through an IPv4 literal, which is
    what the join dialog sends. *Uncertain*: exact field names in v2.7.3.
- **m3 ENet build details under-specified.** :195. Fix in the 8.1a brief:
  - The fork is a single header. It is "built like `kr_miniaudio`" (a generated TU with `#define ENET_IMPLEMENTATION`,
    `Dependencies.cmake:63-69`), not like `kr_zlib`.
  - `enet.h` pulls in `winsock2.h`/`windows.h`, so only `src/net/src/enet_transport.cpp` includes it, with
    `NOMINMAX`/`WIN32_LEAN_AND_MEAN`. The public `enet_transport.hpp` stays ENet-free (pimpl).
  - `enet_initialize`/`enet_deinitialize` are process-global, so an RAII `EnetLibrary` object is created once by the
    owner of the network wiring and passed to each `EnetTransport` (no singleton).
  - Pin like `stb`: the commit archive URL + `URL_HASH` (`Dependencies.cmake:114-117`).
  - *Uncertain*: whether the fork's `enet_initialize` calls `timeBeginPeriod(1)` on Windows, which would change the
    frame loop's sleep granularity process-wide. Check it in 8.1a.
- **m4 ENet timeouts vs blocking frames.** :61-67. The host's step 2 (assembly) and step 3 (save + deflate) block a
  frame. A window drag blocks the message loop on Windows, and a debugger break stops everything. ENet drops a peer
  between the 5 s minimum and the 30 s maximum timeout (*uncertain* defaults in the fork). Fix: measure the debug-build
  assembly time of the largest `MapsMP` map in 8.1d. Set `enet_peer_timeout` explicitly at connect (e.g. 30 s, near
  Remake's server `AutoKickTimeout` 20 s, match-network.md:107) and note it in the 8.1b brief.
- **m5 Protocol-version refusal should name both versions.** :94-96. Remake's message names both revisions
  (`KM_Networking.pas:1670-1673`, Observable). Fix: the host's `enet_peer_disconnect` data carries the host's
  `kProtocolVersion`, not a bare reason code, so the joiner can show "host vX, you vY". The connect-data value is a u32
  and the message version byte a u8, so keep one constant and widen on the wire.
- **m6 The build label misses dirty edits made after configure.** `KrBuildInfo.cmake:1-3`. This bears on Q2 (Part 3).
  Fix: state it in the note; there is no code change for 8.1.
- **m7 Define `TickDone` precisely.** :164, :168. Fix:
  - The value is the reporter's `tickCount()` after the tick (ticks done), so "reported ≥ t - D" has one meaning.
  - The host-from-game's local player on loopback is not in the pacing set: it shares the world.
  - The gate sits after `deliverTurns` (as `TurnInbox::ready` does at `game_session.cpp:76-81`). A gated host's repeated
    `seal(tickCount)` then seals nothing new (`turn_scheduler.hpp:44-46`), so no scheduler invariant changes.
  - The gate itself lives in `host` (`Host::mayRun(tick)`), so the 8.5 server reuses it.
  - Reserve an optional hash field for 8.3, so 8.3 extends `TickDone` instead of adding a kind.
- **m8 Maximum packet size applies before the join check.** :78-80. *Uncertain* (ENet behaviour from knowledge, not
  source): the host's `maximumPacketSize` bounds both what it may send (the snapshot) and what it reassembles. A pending,
  unchecked peer can therefore make the host allocate up to that bound per fragmented packet. Fix: note it as a known
  limit for 8.1 (LAN/IP with known players), and revisit for the 8.5 public server.
- **m9 Backlog citations.** Row 18. Fix: cite backlog items by id only, or by HEAD line numbers once the working-copy
  edit of `backlog.md` is committed. B-066 needs a new home (status or the ADR addendum) if the working copy removes it.
- **m10 Order.** :203. 8.1c (codec) does not depend on 8.1b (transport). Fix: a → (b ∥ c) → (d ∥ e1) → e2 → f → g.

## 3. Questions the brief asked

**`TickDone` (P1): needed, fits, cost, alternatives.**
- **Needed.** The host is the only clock that seals turns. Without a progress signal it never learns a peer is behind,
  and a slow peer drifts without bound. Remake gets the signal for free, because every player sends its (possibly empty)
  commands each tick and everyone waits for them (match-network.md:34-37). In our star, peers send intents only when
  they have some. So a report is needed. Factorio's per-tick client heartbeat and 0 A.D.'s per-turn "turn finished"
  message are the same pattern *(knowledge)*.
- **Fits.** It touches neither `TurnScheduler` nor `TurnInbox`. Their invariants (gapless sealing, sealed turns
  immutable, take-in-key-order) are unaffected if the gate sits where m7 says.
- **Cost.** ~10 payload bytes, but ~45-55 bytes per UDP datagram with IP/UDP and ENet reliable-command headers. ENet
  coalesces it with intents and acks sent in the same flush. That is ≤ 0.5 kB/s up per peer, negligible. It adds no
  command latency: it can only hold the host back.
- **Alternatives.** P3 (piggyback on the 8.3 hash every 10 ticks) is too coarse at D = 2-3. A report every D ticks would
  work but makes the gate condition depend on D. Keep P1 and reserve the 8.3 field (m7).

**Transport events vs a session layer.** A is right. The missing piece is the per-endpoint dispatch (M1), which is not
a second peer table, so B stays rejected.

**Single-threaded servicing.** It is adequate at 10 ticks/s and 60 fps. The real risk is blocking frames, not frame
rate (m4).

**~1 MB snapshot via ENet fragmentation.** It is adequate on channel 1, with explicit size and inflate caps (M5, m8).

**Protocol version bump.** 4, with both versions shown on refusal (m5).

**Determinism and save.** The snapshot equals what save/load gives only if the host loads it too (M2). Add the hash at
tick 0 (M2). The rules fingerprint stays the only rules guard (m1).

**Q1, fixed D.** Neither 300 nor 200 ms as a constant. Use Remake's formula once at Start (M3). On the owner's LAN
test it gives D = 2, Remake's observed LAN lag, and on the internet it gives whatever the measured RTT needs. If the
owner still wants a constant, take D = 2 at x1, scaled `ceil(2 × speed)`: under P1 it sustains RTT ≤ ~300 ms, enough
for LAN and most home internet. D = 3 costs every LAN player 100 ms of extra lag that Remake does not have.

**Q2, dirty builds joining.** Accept equal labels in development builds, as the note recommends, and refuse
"-dirty" or "unknown" only in release packages. But the note should say plainly what the label does not catch:
- edits after configure (m6);
- two different dirty trees at one commit;
- any code-only change.

In 8.1 nothing catches a resulting desync, which is the cost of deferring 8.3. A stronger dev check (a hash of the game
executable) would refuse the same commit built on two machines, which is the owner's likely test setup, so it is not
recommended.

**ENet pin v2.7.3 / MinGW.** The pin by commit is sound. Under-addressed (m3, m2):
- the single-header implementation TU;
- `windows.h` leakage;
- the process-global init;
- IPv6 dual-stack behaviour for IPv4 literals;
- an unverified MinGW build, which the 8.1a smoke test settles.

The brief must restate the owner's consent (CLAUDE.md), as the note says.

## 4. What to pin with tests (critical only)

- **Determinism:** two or three peers over a delaying, reordering test transport, with the host pacing on `TickDone`,
  end with equal state hashes on every peer and the host. The host never runs tick t without reports ≥ t - D from every
  remote peer (8.1e2).
- **Snapshot (M2):** the assembled and loaded worlds of a real `MapsMP` map, run N ≥ 50 ticks with the same commands,
  have equal hashes every tick. The peer refuses a snapshot on fingerprint, map hash, tick-0 hash, truncation or inflate
  over the cap (8.1d).
- **Formats:** round-trip and malformed-input rejection for every new kind: `JoinRefused`, `PasswordRequired`,
  `MatchSnapshot`, `MatchLoaded`, `StartFailed`, `MatchBegin`, `TickDone`, and `LobbyJoin` v4 (8.1c).
- **Join check from Remake's observable rules:** a table test over refusal reasons (build, fingerprint, full, name
  taken, in progress). Password: no or wrong password keeps the peer pending and asks again; a right one joins (M4).
- **Game-data transformation (if M3 is adopted):** D from Remake's formula: (x1, 0 ms) → 2, (x1, 160 ms) → 2,
  (x1, 161 ms) → 3, (x1, 360 ms) → 3, (x2.5, 0 ms) → 3, a large RTT → 32, one human → 2.
- Not tested (constants): port 56789, 8 s join timeout, ENet timeouts.

## Resolution

- M1: section 1 adds the dispatch rule (one router per process, host-side `PeerRouter` table, client routing), `Host::peerLost`, `MatchStarter`, handover at `MatchBegin`, `GameInProgress` after Start.
- M2: section 4 has the host load its own snapshot; tick-0 hash in the snapshot; 8.1d tests assembled vs loaded worlds tick by tick for 50+ ticks.
- M3: section 5 uses Remake's formula once at Start (decided), states the joint limit (2D - 1) x 100 ms, both lag figures, and "a stall drops time".
- M4: section 3 follows Remake's password flow on the existing window (`PasswordRequired` keeps the peer pending, `SetPassword`, `locked`), joiner 8 s timeout paused while typing, Remake text per refusal.
- M5: section 7 places compression in `data`, the snapshot in `content`, conversion in `host`; 8.1b is `net` only; 8.1e split into e1/e2/e3, 8.1f into f1/f2, 8.1g into g1/g2.
- m1-m6, m8, m9, m10: accepted (sections 4, 2, 2, 2, 3, 3, 2, header and 0, 10).
- m7: accepted except the reserved hash field: any wire change bumps `kProtocolVersion`, so 8.3 adds the field then at no extra cost; reserving it now is speculative.

## Second pass

Second-pass review of the revised [network-session.md](../network-session.md) (uncommitted, on main `d0de2d47`). It checks
the Resolution lines above against the note, the note's internal consistency, the slice table, the addendum list and the
remote-lag question. Code, overview.md and Remake (`D:\Projekty\kam_remake_ref`, read only) were spot-checked.

**Verdict: request changes (narrow).** Every first-pass Resolution is in the note and correct as far as checked. Two new
major gaps remain in how the host-from-game's match is wired. Both are fixed by edits to the note and the slice rows; no
variant changes. Findings: 0 blocker, 2 major, 8 minor.

### 1. Resolutions

| Finding | In the note | Check |
|---|---|---|
| M1 | :60-78 dispatch rule, `PeerRouter`, `MatchStarter`, `Host::peerLost`, handover at `MatchBegin` (:218), `GameInProgress` (:68, :156-159) | Reflected. Gaps: S-M2, S-m1, S-m2 |
| M2 | :215 host loads its snapshot, :224 tick-0 hash, :232-238 assembled vs loaded test | Reflected. `makeRulesWorld` (`world_assembly.hpp:108`) and `loadWorld` keeping definitions (`world_save.hpp:25-29`) confirmed |
| M3 | :246-268 formula, integer form, joint limit, two lag figures; :298-300 a stall drops time | Reflected. Formula matches `KM_GameInputProcess_Multi.pas:276-285` and `:12-13`. The integer form `ceil(speedTenths x (maxRttMs + 240) / 2000)` and the test table are exact. The model (g >= l - D + 1, g <= D - l) re-derived: correct. Gap: S-M1 |
| M4 | :143-178 | Reflected. Remake's order (server password, then data files, `CheckCanJoin`, game in progress) confirmed at `KM_NetServer.pas:859-889` and `KM_Networking.pas:1247-1270`. The joiner's timeout is paused by `fEnteringPassword` (`:2653`). Gap: S-m1 |
| M5 | :316-328, :371-383 | Reflected. `deflate.c` is in `kr_zlib` (`Dependencies.cmake:24-35`); module deps match `overview.md:46-56` |
| m1-m6, m8 | :228-229, :136-139, :126-135, :102-106, :156-160, :184-191, :120-123 | Reflected. `KR_PLAYER_BUILD` (`CMakeLists.txt:28`) and `playerBuild` (`application.hpp:63-64`) confirmed. Gap: S-m6 |
| m7 | :286-294 | Reflected. Rejecting the reserved hash field is sound: peers must match `kProtocolVersion` exactly, so 8.3 adds the field under its own bump at no extra cost |
| m9 | :8 | Reflected. The header's "`backlog.md` is being edited" is now stale: the working tree is clean apart from the note and this review |
| m10 | :367 | Reflected, but misses b as a prerequisite of e1/e2 (S-m4) |

### 2. Findings

Ids are prefixed S- to keep them apart from the first pass.

**[major] S-M1 network-session.md:214, :375, :378, :382 — D and the match speed are computed but never carried or
applied.**
- Step 1 (:214) has `LobbyRoom` compute D. But `MatchStart` has no delay or speed field (`message.hpp:157-164`), and
  8.1c (:375) adds only owner and slot names.
- No slice makes `LobbyRoom` call `inputDelay` with the RTT history. e2 builds the function and the history; f2 samples
  RTT in `game`.
- The match's `Host` is built with `TurnScheduler(1, ...)` (`game_session.cpp:42`) at speed x1. `Host::requestSpeed`
  refuses with more than one human (`host.hpp:76-80`). The lobby's `speedStep` reaches no match today: its only reader
  is the menu model (`lobby_session.cpp:164`).
- Failure: built as the rows say, the network match runs at D = 1 and x1. The joint limit is then RTT <= 100 ms. The
  owner's LAN check passes, but internet play stalls on every tick. Remake's formula never takes effect, and §6's
  "speed is the lobby's" is not true.
- Fix:
  1. :375 (8.1c): add `MatchStart.inputDelay` (u8, 2..32) and `MatchStart.speedTenths` (u8, 10 + `speedStep`), with
     codec bounds.
  2. :214 and :378 (8.1e2): `LobbyRoom` gets the D to stamp from its caller. For example the router passes
     `host::inputDelay(10 + speedStep, maxRtt, humans)` from the RTT history before it routes the owner's Start, or
     `LobbyRoom` takes an `std::function<u32()>` delay source. Name one in the note.
  3. :382 (8.1g1): the host-from-game builds `GameSession`'s `Host` with `TurnScheduler(start.inputDelay, tick)` and
     sets the speed through a new ungated `Host::setSpeed(tenths)` (`requestSpeed` stays the in-match gate,
     `host.hpp:76-80`). The peer's `GameSession` passes `start.speedTenths` to `FixedStepLoop::advance`
     (`game_session.cpp:68`).
  4. :357 (addendum 7): add "`MatchStart` carries D and the speed".

**[major] S-M2 network-session.md:60-64, :218, :379, :383 — the host-from-game's `GameSession` is a second reader of
the router's endpoint and registers the owner twice.**
- `GameSession::deliverTurns` calls `m_host.poll()` every tick (`game_session.cpp:165`). `Host::poll` reads every
  registered peer's transport (`host.hpp:37-39`).
- Once `LobbyRoom::handOver` has registered the ENet peers at that `Host` (:218), `Host::poll` drains the ENet endpoint
  the router owns. It drops `Disconnected`, keeping only messages (`host.cpp:31-59`). `Host::peerLost` then never runs,
  and the host waits forever for a dead peer's `TickDone`. This is the original M1 freeze, back through existing code.
- `handOver` registers every Human slot, the owner included (`lobby_room.hpp:72-74`). The owner is `kOwnerPeer` = 1 on
  the room's loopback (`lobby_session.hpp:91-92`). `GameSession::setViewpoint` also registers `kPlayerPeer` = 1 on its
  own loopback (`game_session.cpp:33`, `:218-219`). One id on two transports breaks `host.hpp:32-34`, and bundles pile
  up unread in the room's loopback.
- The dispatch rule (:61-63) forbids `Host::poll` on a router endpoint, but no slice row says which existing call
  changes.
- Fix:
  1. :63-64: in network wiring the owner's match link is `GameSession`'s own loopback. `GameSession` reads only that
     end and hands its entries to `Host::receive`, never calling `Host::poll`. For example `deliverTurns` polls
     `m_link.first` itself when a router is present.
  2. :218: `handOver` skips the owner's slot, via a new `except` parameter or a `handOverRemote`.
  3. Add both to 8.1e3 (:379, `handOver`) and 8.1g2 (:383, `deliverTurns`).

**[minor] S-m1 network-session.md:68-72, :168-169, :220-221 — pending peers at Start are never resolved, and a
non-player's disconnect aborts the start.**
- After Start the table drops `LobbyJoin`, and `LobbyRoom::receive` ignores everything once started
  (`lobby_room.cpp:114`). So 2c's "the room started" refusal can never fire.
- A peer still pending at Start stays connected and slotless. After `MatchBegin`, nothing runs its 60 s guard.
- If that peer drops between Start and `MatchBegin`, the table sends it to `MatchStarter::peerLost` and the whole start
  aborts.
- The abort order "reopen, then remove" broadcasts twice, the first time with the lost row still present
  (`lobby_room.cpp:65-73`, `:525-533`).
- Fix:
  - At Start, the router disconnects every registered peer without a slot, with `GameInProgress`. Strike "or the room
    started" from 2c, or say it is reached only that way.
  - Only peers in `MatchStart`'s Human slots go to `MatchStarter::peerLost`; any other goes to `removePeer`.
  - In the abort: `removePeer`, then `reopen`.

**[minor] S-m2 network-session.md:57, :66-72 — kick and ban leave the ENet peer connected.**
- Kick and Ban only `dropPeer` (`lobby_room.cpp:318-338`, `:494-498`). The kicked guest stays connected, unregistered,
  with a frozen lobby page.
- A banned guest reconnects under a fresh `PeerId` (ids are never reused, :57) and passes the ban.
- Remake's server disconnects the target with a text (`KM_Networking.pas:806-821`, `:1917-1920`, **O**).
- Fix:
  - `LobbyRoom` reports the peers it dropped and why, e.g. `takeDropped()`. The router calls
    `disconnect(peer, Kicked | Banned)`, and the joiner shows Remake's text.
  - State in §6 that bans by `PeerId` do not survive a reconnect in 8.1; bans by address come with 8.5/8.6.
  - Add this to 8.1e1 (:377) and addendum item 4.

**[minor] S-m3 network-session.md:84-86, :216-217 — a snapshot from an aborted start can be taken for the next one.**
- Lanes are ordered separately, and the peer accepts `MatchStart` and `MatchSnapshot` in either order.
- Failure: start #1 is aborted while its ~1 MB snapshot is still on the bulk lane (seconds on a slow link). The owner
  starts again after the guests re-ready. The peer gets `MatchStart` #2, then the late snapshot #1.
- Fingerprint, map hash and the snapshot's own tick-0 hash all pass. The peer plays the wrong seed and locations, and
  in 8.1 the desync goes unnoticed.
- Fix:
  - `MatchSnapshot` (and `content::StartSnapshot`) carries the `MatchStart` seed or a start counter. The peer drops a
    snapshot that does not match its current `MatchStart`, and any snapshot outside the start state.
  - Add the field to 8.1c (:375) and the check to 8.1g1 (:382).

**[minor] S-m4 network-session.md:367, :377-378 — e1 and e2 need 8.1b.**
- e1 sends `JoinRefused` and then disconnects. `Transport::disconnect` arrives only with b.
- e2's delaying test transport implements `Transport`. If b changes `send` (lane) and adds virtuals while e2 is built
  in parallel, then after b merges, e2's overrides no longer compile and `main` breaks.
- Fix: the order becomes "a -> b; c, d, f1 at any time; (b, c) -> (e1 || e2)", and both rows read "b, c".

**[minor] S-m5 network-session.md:363-383 — nothing is visible in game until f2, which waits for every host slice.**
- f2 depends on e3, so on d (snapshot) and e2 (pacing), although a network lobby needs neither. Seven slices,
  including two opus ones, come before the first thing the owner can see. The contract asks for a visible thin path
  first.
- f2 also holds two topics: host listening and the joiner's join flow with a remote lobby. At ~1,100 read it is
  undercounted: `shell.cpp` is 986 lines and `lobby_session.cpp` 385.
- e1's ~1,150 read is also low. `lobby_room.cpp` (546), `lobby_room_test.cpp` (531), `lobby_room.hpp` (120) and
  `message.hpp` (186) already make 1,383. That is still within ~2,000 but over the note's "every row below ~1,500".
- Fix:
  - Move the router's Lobby column (:68-70) into e1, or a small e0 after b and c. f2 then depends on b, c, e1, f1, and
    e3 keeps the Start and Match columns.
  - Split f2 into f2a (host listens: `EnetLibrary`, router, room, RTT sampling, servicing) and f2b (joiner: connect,
    join flow, Password window, remote lobby, client router). This makes the network lobby the first owner check.
  - Correct e1's estimate. Mapping measures it.

**[minor] S-m6 network-session.md:184-186 — a player package built from a dirty tree cannot play multiplayer at all.**
- The policy refuses any label with `-dirty`/`unknown`. Equal labels are required to pass 2b, so a dirty or git-less
  release refuses every joiner, identical copies included.
- `tools/package.ps1` does not check for a dirty tree (no match for `dirty`/`status`).
- Fix: state it in §3. Add a refusal of a dirty tree to `package.ps1` as a separate `chore`, or let the player build
  accept equal dirty labels and refuse only a mismatch. That second option is an owner choice, so recommend the first.

**[minor] S-m7 network-session.md:340-361 — the addendum list is incomplete.** Missing:
1. `MatchStart` carries D and the speed (S-M1).
2. Design collision 4 (`multiplayer.md:166`, "caps catch-up at 0.5 s") and Reconnect (`:275`, "catches up at the
   catch-up cap") are wrong: a stall drops time, so the 8.8 rejoin needs its own catch-up. Item 6 states the rule but
   does not name the corrected Design lines.
3. Single-threaded servicing, with no network thread in 8.1 (§2).
4. The snapshot bounds: one deflated message, a 16 MB packet cap, a 64 MB inflate cap, no own chunking. 8.8's rejoin
   snapshot inherits them.
5. Kick/ban disconnect and bans not surviving a reconnect (S-m2).
6. A pending peer is refused at Start (S-m1).

- Fix: append these to items 2, 3, 5, 7 and 8.

**[minor] S-m8 network-session.md:385-391 — question 1's example for removing the lag is incomplete.** See §3. Fix: add
the two options and their costs (§3) to question 1, so the owner chooses with the trade-off in view.

### 3. The remote player's extra lag (brief question 5)

**Is it inherent?** Not to the star: Remake also routes through a server. It is inherent to two choices together: the
host assigns the key when an intent arrives (`turn_scheduler.hpp:26-29`), and a peer learns even its own commands
from the bundle.
- In Remake each player schedules its own commands at tick + D and keeps them locally (`fSchedule[...,
  MySlotIndex]`, `KM_GameInputProcess_Multi.pas:288-300`). The commands need only reach the others one way. Hence
  RTT/2 in the formula.
- In our design a remote command goes to the host and back. The re-derived figures in the note's §5 are right: D - 1
  + g + l ticks, so about RTT + (D - 1 .. D) while RTT <= D x 100 ms.

**What equal delay would cost in 8.1.**
- (a) *Peer-chosen key plus a waiting host.* The peer keys its intent `p + D`, and `TickDone` means "my inputs through
  `p + D` are complete". The host seals key k only once every peer declared k.
  - Every player then gets D. But the peer still waits for its own commands to come back, so the stall limit falls
    from (2D - 1) to about D ticks of RTT.
  - Remake's formula then stalls: at x1 with RTT 360 ms it gives D = 3, which holds only up to 300 ms.
  - So D would have to grow to about RTT/100 + margin, which makes the host's player slower than today and than
    Remake.
  - Cost: `TurnScheduler` seals on reports instead of the clock, and `Intent` gets a key. About one extra slice in
    `host`, plus a new D formula, which is an owner decision.
- (b) *Remake's model.* Per-hand input streams. The host relays each hand's inputs for k as soon as they are complete,
  and each peer merges a key's commands in hand order and applies its own from a local schedule.
  - This gives Remake's equal D at Remake's RTT/2 cost.
  - It reverses ADR-0041 decision 1 (the host seals one bundle per key). It rewrites `TurnScheduler`, `TurnInbox`,
    `TurnBundle` and `SavedTurns` with their invariants. The host must also check a peer-chosen key (>= the next
    unsealed key).
  - Cost: two or three opus slices before the first network match, and an ADR change.

**Is deferring to 8.4 sound?** Yes:
- On a LAN, the owner's first check and Remake's usual setting, both figures are 100-200 ms (D = 2), plus a frame.
- 8.4 already owns the adaptive D, and a later protocol bump costs nothing, since versions must match exactly.
- (b) touches the scheduler's invariants and is best done once, together with the adaptive D.

Two conditions:
- Input lag is **O**, so the deviation needs the owner's answer before it goes into `deviations.md`. The note asks it
  as question 1, so the reviser recommended rather than decided. That is acceptable.
- Question 1 should show options (a) and (b) with their costs (S-m8). The current example, "a peer proposing its own
  target key", is option (a) without its stall-limit penalty.

### 4. Pin with tests (additions)

- `MatchStart` round trip with `inputDelay` and `speedTenths` at their bounds (8.1c).
- A snapshot whose seed or start id differs from the current `MatchStart` is refused (8.1g1, or a host-side test of the
  peer start logic).
- The router at Start disconnects slotless peers with `GameInProgress`, and a non-player's disconnect between Start and
  `MatchBegin` does not abort (8.1e3).

### Resolution (second pass)

- S-M1: accepted. Section 5 "How D and the speed reach the match": `MatchStart.inputDelay` (2..32) and `speedTenths` (10..25) under v4; `LobbyRoom` takes a delay source that `PeerRouter` supplies from the RTT history (stamps 2 without one); the networked host `GameSession` builds `TurnScheduler(start.inputDelay, tick)` and calls a new ungated `Host::setSpeed`; the peer passes `speedTenths` to `FixedStepLoop::advance`; solo from the lobby also starts at the lobby speed, D = 1. Slices c, e2, e3, g1; addendum 7.
- S-M2: accepted. Section 1 "The host-from-game's match": new `Host::poll(Transport& endpoint)`; a networked `GameSession` reads only its own loopback and never calls `Host::poll()`; `handOver(Host&, PeerId except)` skips the owner, registered once by `setViewpoint`. Slices e2, e3, g2; addendum 3, 5.
- S-m1: accepted. Section 1: slotless peers disconnected at Start with `GameInProgress`; the dispatch table sends only `MatchStart` Human-slot losses to `MatchStarter::peerLost`, others to `removePeer`; 2c no longer names a started room; abort is remove then reopen (section 4). Slice e3; addendum 5.
- S-m2: accepted. Section 1: `LobbyRoom::takeDropped()`, the router disconnects with `Kicked`/`Banned`, shown as `TX_NET_KICK_BY_HOST`/`TX_NET_BANNED_BY_HOST`; section 6 states bans by `PeerId` do not survive a reconnect until 8.5/8.6. Slices b, e1; addendum 4.
- S-m3: accepted with a counter instead of the seed: `startId` (+1 per Start) in `MatchStart`, `MatchSnapshot`, and also `MatchLoaded` and `StartFailed`, so a late reply of an aborted start cannot count for the next one; `content::StartSnapshot` stays without it (a transfer fact). Section 2; slices c, e3, g1.
- S-m4: accepted. e1 and e2 depend on b and c.
- S-m5: accepted. New 8.1e0 (`PeerRouter` with the Lobby column); f2 split into f2a (host listens, after e0) and f2b (joiner); the owner's first check is the network lobby after f2b; e1 re-estimated at ~1,500 read.
- S-m6: accepted. Section 3 states the consequence and recommends a separate `chore` making `package.ps1` refuse a dirty tree (noted under section 10).
- S-m7: accepted. Addendum items 2, 3, 4, 5, 7 and 8 extended as listed.
- S-m8: accepted. Question 1 lists (a) and (b) with their costs; recommendation unchanged: accept for 8.1 as a deviation, revisit in 8.4.
- m9 staleness: the header no longer says `backlog.md` is being edited.
