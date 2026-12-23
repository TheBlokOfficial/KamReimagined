# Network transport and session (phase 8, stage 8.1)

Design note for the thin end-to-end network path: two machines, join by IP, network lobby, Start, play with a fixed
input delay D, each peer ticking only when turn k is present. It feeds the addendum to
[ADR-0041](../decisions/0041-match-loop-and-multiplayer.md) (section 9) and the slices (section 10). Written at main
`50a4190c` (2026-12-14) and revised twice the same day after the design review
`docs/design/reviews/network-session-review.md` in git at `2672b98a` ("Review": M1-M5, m1-m10; second pass S-M1, S-M2,
S-m1-S-m8). Stage 8.1 is built; the text now describes the code of main `a9d0385f` (2026-12-16): where it says what
a type "does", that is the implementation, and the review reasoning stays where it still explains a choice.
"Design" = [multiplayer.md](multiplayer.md); "Recon" = the readiness note `readiness.md` (removed at the close of phase 8, kept in git history). Backlog
items are cited by id. Remake findings are tagged **O** (Observable) or **I** (Internal) and cite `ref:` =
`D:\Projekty\kam_remake_ref`. Practice of other engines marked *(knowledge)* comes from published descriptions, not
fetched this session.

## 0. Decided (not reopened)

- ENet alone, the `zpl-c` fork pinned at **v2.7.3**, commit **`0f2cd89ece8d2c626d5aaef3a748ea888de388d8`** (ADR-0041
  decision 4, `0041-...md:28`); tech-note question 5 (a TCP lobby channel, `multiplayer-networking.md:138`) closes.
- Peers receive the host's start snapshot instead of assembling (B-066, the owner's decision, recorded by the
  addendum): a local `--hand` changes hashed state (controller type, fog). This supersedes Design collision 8
  (`multiplayer.md:170`) and "Each peer calls `assembleMatch`" in Design "Lobby: Start" (`:244-246`).
- Replays and saves bound to the exact build (B-085) do not block phase 8; no host migration (ADR-0041 decision 9).
- **Decided after the review:** D from Remake's formula once at Start (section 5); the build-label policy and Remake's
  password flow (section 3); module dependencies as overview.md allows, slices cut to fit one agent (sections 7, 10).

## 1. Where connection life lives

**Facts.** `Transport` is `send(PeerId, bytes, Lane)`, `poll() -> vector<Received>`, `disconnect(PeerId, data)` and
`roundTripMs(PeerId)`, reliable and ordered per pair and lane, one thread (`src/net/include/kr/net/transport.hpp:51-71`).
`PeerId` is a bare `u32` owned by the transport's owner (`:11`). Implementations: `LoopbackEndpoint` (one remote per
endpoint, never emits peer events) and `EnetTransport` (`enet_transport.hpp:34`). `Host` and `LobbyRoom` register
`(Transport&, PeerId)` and require ids unique across transports (`host.hpp:40-45`); `LobbyRoom::removePeer`
(`lobby_room.cpp:81`) and `Host::peerLost` (`host.cpp:96`) take a peer out. Each endpoint has exactly one reader,
because `poll()` takes everything (`Host::poll`, `LobbyRoom::poll`, `TurnInbox::receive`, `PeerRouter::poll`,
`RemoteLobby::poll`, `JoinFlow::poll`; callers `dev_guest.cpp:51`, `match_pacer.cpp:31`, `:37`,
`lobby_session.cpp:354`, `:364`, `:367`, `peer_router.cpp:66`, `remote_lobby.cpp:58`, `join_flow.cpp:61`,
`soak.cpp:176-178`); each drops the kinds it does not know (`turn_inbox.cpp:18`, `host.cpp:57-70`). ENet reports
CONNECT, DISCONNECT, RECEIVE, DISCONNECT_TIMEOUT, `ENetPeer::roundTripTime` (mean RTT, ms) and a 32-bit `data` on
connect and disconnect (`zpl-c/enet` v2.7.3 `include/enet.h`).

| Variant | What it is | For | Against |
|---|---|---|---|
| **A. Peer events in `Transport`** | `Received` gains a kind (`Message`, `Connected`, `Disconnected{reason}`); `Transport` gains `disconnect(PeerId, data)` and `roundTripMs(PeerId)`; listen/connect are constructors of `EnetTransport`, not the interface | One ordered stream: a peer's last messages come before its disconnect, as ENet delivers them; ENet already does the work; loopback stays trivial (never emits peer events, RTT 0) | Every endpoint needs one reader that routes entries by kind and peer event (dispatch rule below), not a per-reader skip |
| B. Session layer above `Transport` | A `net::Session` per process wraps a raw transport, runs the handshake, keeps per-peer state (pending, joined, lost) and exposes joined peers only | Host and room never see an unchecked peer; 0 A.D. keeps a per-client session state machine on the server *(knowledge)* | A second peer table beside `LobbyRoom`'s and `Host`'s; the join check needs lobby facts (password, room full), so it leaks upward anyway; speculative for one transport |
| C. Separate `Connections` interface | Transport stays bytes-only; a parallel interface yields connect/disconnect events | `Transport` untouched | Two queues: ordering between "last message" and "disconnect" is lost; two objects per endpoint to keep in step |

**Decided: A.** Connection *life* (connect, disconnect, timeout, RTT) is transport fact and belongs in
`Transport`; connection *admission* (protocol, build, password, room full) is lobby policy and belongs in
`LobbyRoom` (section 3). `Received` has a `kind` (`Data`, `Connected`, `Disconnected` with `reason` and
`remoteVersion`); `send` takes a `Lane` (`Control` by default, `Bulk`, section 2). Loopback never emits peer events,
ignores the lane and returns RTT 0, so the solo wiring (`game_session.cpp:42`, `:226`) is the same as before.
`EnetTransport` takes a first `PeerId`, so ids stay unique beside the host-from-game's loopback (ids 0 and 1,
`lobby_session.hpp:91-92`; the listener counts up from 3, `shell.cpp:735`, a joiner knows its host as 1); ids are
never reused within a run. Runner-up: B; against it, a second peer table the dispatch rule does not need.

**Dispatch rule (Review M1).** In network wiring one router per process is the only reader of every endpoint it
holds: it calls `poll()` once per frame on each and routes every entry. `Host::poll`, `LobbyRoom::poll` and
`TurnInbox::receive(Transport&)` stay for loopback-only wiring (solo, soak, tests) and are never called on an
endpoint a router holds. The host side is `host::PeerRouter` (`peer_router.hpp`, in `host`, so the 8.5 server reuses
it). It holds the room's loopback end for the local owner (`addLocal`: a loopback end never reports `Connected`), the
ENet listener (`addEndpoint`) and, in developer mode, the test guest's room end (`addStandIn`); `poll(nowMs)` reads
each once, in registration order (`peer_router.cpp:60-69`). A message counts only from a peer that registered through
the same endpoint. The router sets the room's delay source and refuses its `Promote` for as long as it lives
(`peer_router.cpp:35-38`): the match runs on the host machine, so the room owner has to stay its local player.
`LobbyRoom::setPromoteAllowed(false)` is the switch. The guest side has its own single reader, `RemoteLobby` (below).

**The host-from-game's match (Review S-M2).** `GameSession` polls its own loopback end only: `MatchPacer::deliverTurns`
calls `Host::poll(net::Transport& endpoint)` on the host's end (`match_pacer.cpp:31`), never `Host::poll()`, which would
drain the router's ENet endpoint and drop `Disconnected`, the M1 freeze. The router feeds the same `Host` through
`receive` and `peerLost`. `LobbyRoom::handOver(Host&, std::optional<PeerId> local, std::span<const PeerId> standIns)`
(`lobby_room.cpp:621`) registers every Human slot as a paced peer except the local owner and the stand-ins;
`GameSession::setViewpoint` registers the owner once as `kPlayerPeer` 1 on the session's own loopback, unpaced, and
makes it the `Host`'s owner (`game_session.cpp:225-228`). Each endpoint has one reader: the router (ENet, room
loopback, test guest's end), `GameSession` (both ends of its loopback), `LobbySession` (the owner's room end,
`lobby_session.cpp:354`, `:367`; its `poll()` skips the room's own poll when routed, `:363`).

**The guest's link.** A guest holds one ENet endpoint to the host, opened by `JoinFlow` and passed on as a
`JoinedLink`. `RemoteLobby` (`remote_lobby.hpp`) is its only reader, in the lobby and in the match
(`remote_lobby.cpp:45-62`). It turns lobby messages into events for the page, keeps the start's messages for its
accessors (`start`, `takeSnapshot`, `reportLoad`, `takeBegun`, `takeAbort`) and queues every `TurnBundle` it reads
(`:100`), whatever the start's state: the host seals the first bundles before the guest hears `MatchBegin`. The shell
pushes them to the match with `takeTurns()` and `GameSession::pushTurn` (`shell.cpp:865-872`), and the guest session
sends intents and `TickDone` over `RemoteLobby::transport()`.

**The developer guest.** In a non-player build the hosted lobby also seats `DevGuest` (`dev_guest.hpp`), a second human
on its own loopback pair, to try the lobby by hand. The router holds its room end through `addStandIn`
(`shell.cpp:763-766`): it gets the start snapshot and its `MatchLoaded` counts like a remote human's (the guest
answers at once), but it is never handed to the `Host` (`peer_router.cpp:153-159`), so no turn goes to it, the host
neither waits for its `TickDone` nor counts it as a human, its messages in the match are dropped, and its hand idles.
It is not paced, so pause and speed requests stay allowed beside it, and `shell.cpp:1143-1147` does not count it as a
remote human for D and saves.

| Entry | Lobby | Start .. `MatchBegin` | Match |
|---|---|---|---|
| `Connected` | `LobbyRoom::addPeer`, pending (section 3) | `disconnect(GameInProgress)` | pending `Rejoin`, then `disconnect(GameInProgress)` on expiry |
| `Disconnected` | `LobbyRoom::removePeer` (the slot opens) | a peer of a `MatchStart` Human slot: `MatchStarter::peerLost`, the start aborts (section 4); any other: `removePeer` | `TimedOut` makes the slot Away. A deliberate close makes it Left |
| `LobbyJoin`, `LobbyRequest`, `LobbyChatPost` | `LobbyRoom::receive` | dropped | dropped |
| `MatchLoaded`, `StartFailed` | dropped | `MatchStarter` | dropped |
| `Intent`, `TickDone` | dropped | dropped | `Host::receive`, from a handed-over peer only (`peer_router.cpp:270-275`) |

At Start the router disconnects, with `GameInProgress`, every registered peer without a `MatchStart` slot (still
pending, Review S-m1). Kick and Ban drop the peer from the room (`lobby_room.cpp:361-381`); the room reports it
(`LobbyRoom::takeDropped()`, peer and reason), and the router disconnects it with `Kicked` or `Banned`
(`peer_router.cpp:70-76`), shown as `TX_NET_KICK_BY_HOST` or `TX_NET_BANNED_BY_HOST` (`ref:src/net/KM_NetServer.pas:902`,
`:913`, **O**; Review S-m2).

Client side (`game`, one endpoint: the host): `JoinFlow` reads the link until the host seats the peer (`JoinAccepted`,
`PasswordRequired`, `JoinRefused`), then `RemoteLobby` takes over (above): lobby kinds become page events;
`MatchStart`, `MatchSnapshot`, `StartAborted` and `MatchBegin` are kept for the client start (`Shell::remoteLobbyFrame`,
`Shell::startGuestMatch`); `TurnBundle`s are queued and pushed to `GameSession::pushTurn`, which hands them to
`TurnInbox::push` (`turn_inbox.hpp:28`). A disconnect ends the lobby. A timeout during the match starts automatic
reconnect ([ADR-0047](../decisions/0047-match-reconnect.md)).
When a peer leaves deliberately or is dropped, `Host::peerLost(PeerId)` takes it out of the pacing set (section 5),
sends it no more turns and reports it once through `Host::takeLostPeers()`. The shell logs one line,
"player of hand N left the match; the hand idles"
(`shell.cpp:269-272`). The host seals `HandLeft{hand}` (hand `kNoHand`) into the next turn, so every machine shows
"<name> has quit" on the same tick; the hand is not defeated (the network never decides an outcome, ADR-0044): it keeps
its outcome, houses and units and stands idle, without commands. The lost peer stops counting as a human for the pause
and speed gates at once (`Host::humanCount`), and the others play on. A player is defeated by his own choice only through
the hand command `Surrender{}`, which goes through the turns like any intent.

## 2. ENet use

**Lanes and channels.** Two ENet channels, both reliable (`ENET_PACKET_FLAG_RELIABLE`, ordered within a channel):
`Lane::Control` = channel 0 (lobby, intents, bundles, start messages, `TickDone`); `Lane::Bulk` = channel 1 (the start
snapshot), so a large transfer never blocks turns behind it. Order holds within a lane,
not across lanes: the only cross-lane pair in 8.1 is `MatchStart` then `MatchSnapshot`, and the peer accepts them in
either order. A snapshot of an aborted start can still be on the bulk lane when the next `MatchStart` arrives (Review
S-m3), so `MatchStart`, `MatchSnapshot`, `MatchLoaded` and `StartFailed` carry the room's `startId` (u32, +1 per
Start): the peer drops a snapshot of another id or outside a start, and `MatchStarter` drops replies of another id.
No unreliable traffic in 8.1 (as 0 A.D. and Spring *(knowledge)*); RTT comes from ENet's pings (500 ms). The LAN
beacon (8.6) is a plain UDP broadcast socket (tech note `:117`).

**Framing.** One ENet packet = one `encodeMessage` result. ENet keeps packet boundaries, so no length prefix is
added; the wire form (u8 version, u8 kind, fields, `message.hpp:267-272`) is the one `encodeMessage` writes, and
`decodeMessage` rejects malformed bytes before anything reads them. **Protocol version 7** (`kProtocolVersion`,
`message.hpp:16`); the wire kind is the alternative's index in `net::Message` (`message.hpp:263-265`), so kinds are
only appended: `Intent`, `TurnBundle`, `LobbyJoin`, `LobbyRequest`, `LobbyChatPost`, `LobbyStateMsg`, `LobbyChatLine`,
`MatchStart`, `PasswordRequired`, `JoinRefused`, `MatchSnapshot`, `MatchLoaded`, `StartFailed`, `StartAborted`,
`MatchBegin`, `TickDone`, `JoinAccepted` (the last, v5, tells a joiner the peer id its row carries).

**Threading and cadence.** Single-threaded, as `Transport` promises (`transport.hpp:53`). `EnetTransport` has no
public `service()`: it services the socket inside `poll()` and `send()` on the calling thread
(`enet_transport.hpp:28-33`), and the shell polls the router and the guest's lobby once per frame: at 60 fps ~16 ms at
worst against the 100 ms tick. Every page from Start to the first tick keeps polling (`Shell::currentFrame`,
`shell.cpp:255-279`); the 8.5 server will block in `enet_host_service` until its next tick. No network thread in 8.1: it
needs a locked queue before a non-thread-safe interface and buys nothing at 10 ticks/s (0 A.D. has one
*(knowledge)*; it can come later behind the same interface).

**Blocking frames and timeouts (Review m4).** The host's Start blocks frames (assembly, save, deflate, its own load,
section 4); so do a debugger break and, on Windows, dragging the window. ENet drops a peer that acknowledges nothing
for between its minimum and maximum timeout (5 s and 30 s, the fork's defaults). `EnetTransport` sets
`enet_peer_timeout` explicitly on every peer once it is connected. Both bounds are 30 s in the lobby and on the host
side, which gives the host time to offer Drop after 15 s of waiting. A guest uses 10 s for both bounds from
`MatchBegin` and after each accepted rejoin. A connect in progress keeps the 5 s default. The debug-build start of the
largest `MapsMP` map is measured below. See [ADR-0047](../decisions/0047-match-reconnect.md).

**Large transfer.** Estimate of the world blob at tick 0 from the save visit, per tile: terrain 2 vertex bytes + 6
tile bytes (`src/sim/src/terrain.cpp:131-138`), jam meter 3 bytes (`jam_meter.cpp:52-54`), explored fog 1 bit per
hand (`fog.cpp:833-835`), plus entities and mission events: about 12-14 bytes/tile, ~0.2 MB for 128x128, ~0.9 MB for
256x256 (Remake's largest MP maps), uncompressed, mostly zero planes that deflate shrinks several times (inference).
**Measured** (debug build, zlib default level, two Human locations, tick 0): Across the Desert 175x175, world 383 KB,
deflated 39 KB (9.7x); E-Day 255x255 (the largest `MapsMP` file), 762 KB, deflated 85 KB (9.0x). E-Day's debug start
on the host: assembly 139 ms, pack (save, hash, deflate) 35 ms, load (inflate, load, hash) 43 ms, ~0.2 s in all before
the GPU upload, far below the 30 s peer timeout and the 16 MB packet cap.
Compression lives in `data` (Review M5), a public `deflate`/`inflate` pair next to `zlib_inflater.cpp`: `deflate.c`
is already in `kr_zlib` (`cmake/Dependencies.cmake:24-35`), which only `data` links. The inflate takes an output cap
(64 MB, far above any map). ENet fragments a reliable packet itself (MTU 1392, 32 MB by default,
`ENET_HOST_DEFAULT_MAXIMUM_PACKET_SIZE`). **Recommendation:** one deflated `MatchSnapshot` on the bulk lane, the
host's maximum packet size 16 MB, a bound `decodeMessage` also enforces. Own chunking (Remake's acknowledged map
chunks, `ref:src/net/KM_Networking.pas:1805-1824`, **I**) only for a progress bar. **Known limit (Review m8,
*uncertain*):** the packet cap also bounds what the host reassembles from a pending peer, up to 16 MB; acceptable
among known players, revisited for the 8.5 public server.

**ENet build and tests (Review m2, m3).**
- One header, compiled once in a generated TU with `#define ENET_IMPLEMENTATION` like `kr_miniaudio`
  (`Dependencies.cmake:56-69`), pinned by archive URL + `URL_HASH` (`:75-87`); `ws2_32` and `winmm` linked in CMake
  (`:89`; GCC ignores the header's `#pragma comment(lib)`).
- Only `enet_transport.cpp` includes `enet.h` (`winsock2.h`/`windows.h`, with `NOMINMAX`, `WIN32_LEAN_AND_MEAN`);
  `enet_transport.hpp` stays ENet-free (pimpl). `enet_initialize`/`enet_deinitialize` are process-global: an RAII
  `net::EnetLibrary`, created by the owner of the network wiring and passed to each `EnetTransport` (no singleton).
- The fork's `enet_initialize()` calls `timeBeginPeriod(1)` (process-wide timer resolution,
  `Dependencies.cmake:74`); the MinGW build works.
- Real-socket tests bind `::1`, port 0, and read the port back (`enet_socket_get_address`), so parallel
  `tools/check.ps1` runs cannot collide and no firewall prompt shows. The fork's sockets are dual-stack IPv6 and
  Windows refuses to bind an IPv4-mapped address, so the host binds `ENET_HOST_ANY` (or `::1` in tests) and tests
  connect over `::1` (`enet_v6_localhost`); a client given an IPv4 address such as `127.0.0.1` converts it to an
  IPv4-mapped IPv6 address before connecting.

## 3. Handshake and join check

**Remake (O).** A protocol mismatch fails the join with `TX_MP_MENU_WRONG_VERSION` naming both revisions
(`ref:src/net/KM_NetServer.pas:485`, `KM_Networking.pas:1670-1673`). A locked room in the lobby answers "password
required", the Password window opens, a wrong one is asked again on the same connection (`KM_NetServer.pas:859-883`,
`KM_Networking.pas:842-855`, `:1879-1883`). Then data files (`TX_NET_YOUR_DATA_FILES`), full room (`TX_NET_ROOM_FULL`),
nickname (`TX_NET_SAME_NAME`), running game (`TX_NET_GAME_IN_PROGRESS`); a refused joiner disconnects and sees the text
(`KM_Networking.pas:1247-1270`, `:1871-1877`, `KM_NetRoom.pas:753-770`). The joiner's 8 s timeout
(`TX_NET_QUERY_TIMED_OUT`, `match-network.md:48`) restarts at each password sent and pauses while the window is open
(`KM_Networking.pas:854`, `:2651-2656`). A guest without the map joins but cannot ready (`KM_Networking.pas:926`).

**Design (decided: Remake's flow on the existing window, Review M4).**
1. *Transport.* `enet_host_connect`'s `data` carries `kProtocolVersion`. The host answers another version, and any
   connect after Start, with `enet_peer_disconnect(peer, data)`, `data = reason | hostProtocolVersion << 8`. The
   joiner's DISCONNECT event carries it, so the joiner shows `TX_MP_MENU_WRONG_VERSION` with both versions, or
   `TX_NET_GAME_IN_PROGRESS`, though it cannot decode a message of another version (Review m5). The u8 constant is
   widened on the connect data; there is one constant.
2. *Lobby.* A connected peer is *pending* in `LobbyRoom` until its `LobbyJoin{name, flag, build label
   (core::versionLabel()), rulesFingerprint, password}` passes. The checks run in Remake's order:
   a. The room is locked and the password is missing or wrong: `PasswordRequired`. The peer stays connected and
      pending; the joiner opens the existing Password window (`server_windows.hpp:21-33`), whose Join re-sends
      `LobbyJoin` with the password and whose Cancel disconnects.
   b. The build label differs: `JoinRefused{WrongVersion, host label}`, shown as `TX_MP_MENU_WRONG_VERSION` with both
      labels. The fingerprint differs: `JoinRefused{DataFiles}`, shown as `TX_NET_YOUR_DATA_FILES`.
   c. The room is full or the name taken: `JoinRefused` with `TX_NET_ROOM_FULL` or `TX_NET_SAME_NAME`. A started
      room never reads a `LobbyJoin` (`lobby_room.cpp:130`); its pending peers are disconnected at Start (section 1).
   Only the refusals of b and c disconnect, after the send is flushed (`enet_peer_disconnect_later`). The owner joins
   over loopback and is never asked for the password. When a remote peer passes the checks, the room sends it
   `JoinAccepted{peer}` once, before the first `LobbyState` it receives (`lobby_room.cpp:142-144`), so the guest knows
   the id its own row carries (`JoinedLink::self`, `RemoteLobby::self()`); the `peer` of a lobby row is otherwise
   only a number to it.
3. *Password.* The owner sets it in the existing Room settings popup (`room_settings.hpp:14-26`). It reaches the room
   as an owner-only `LobbyRequest` `SetPassword` (`lobby_page.cpp:222-227`; Remake's `mkSetPassword`, `KM_NetServer.pas:884-889`), and `LobbyState` carries `locked` for the guests' lock icon
   (`players_panel.cpp:250`). Guests get only `locked`, never the password.
4. *Timeouts.* The joiner: 8 s from the connect and from each password sent, paused while the Password window is
   open, then `TX_NET_QUERY_TIMED_OUT` (`kJoinTimeoutMs`, `join_flow.hpp:15`). The host (**I**, a guard against stuck
   sockets, not a rule): a pending peer not joined 60 s after its connect is disconnected, well above 8 s plus typing
   (`kPendingLimitMs`, `peer_router.cpp:14`, `:77-83`).
5. *Map.* Not a join condition (Remake). The guest compares `LobbyState.mapHash` with its own map's content hash and
   sends the `MapMissing` lobby request (a `LobbyRequestKind`, `message.hpp:121`) when absent or different
   (`RemoteLobby::reportMissingMap`); `LobbyRoom` refuses its ready without the map, so Start cannot happen without it. Map
   download stays out (ADR-0041 9). The Find window's room field is ignored: a host has one room in 8.1.

**Development builds (decided; Review m6).** Equal build labels join in development builds. A player build
(`KR_PLAYER_BUILD`, set by the release package, `CMakeLists.txt:32`; `playerBuild`, `application.hpp:63-64`) refuses a
label with `-dirty` or `unknown` as in 2b, so a package from a dirty or git-less tree refuses every joiner, identical
copies included (Review S-m6), and `tools/package.ps1` does not check the tree. Recommended: a separate `chore` makes
it refuse a dirty tree (the alternative, player builds accepting equal dirty labels, is an owner choice). The label
misses edits after configure (`cmake/KrBuildInfo.cmake:1-3`), two dirty trees at one commit and, in general, code
changes the data fingerprint does not cover; 8.1 catches none of the resulting desyncs (8.3 does). An executable hash
would refuse one commit built on two machines, the owner's likely test setup.

**B-092 gaps.**

| Gap | Lands | How |
|---|---|---|
| `MatchStart` has no room owner | 8.1 | `MatchStart.owner` (the room's owner peer), for peers and the 8.5 server's `setOwner`; the host-from-game's owner is its local player (section 1) |
| MP outcome lines lack nicknames | 8.1 (wire), text change with it | `MatchStartSlot.name` |
| Silent refusal of a start on map-hash mismatch | 8.1 | The peer refuses a *snapshot* (fingerprint, map hash, tick-0 hash, decode error) by `StartFailed{reason}`; the start aborts for everyone (section 4) with a system line naming the peer and the reason |
| Commands from a Lost hand not refused | 8.2 | Refused at execution; `HandLeft` leaves the hand undefeated, surrender is the hand's `Surrender` |

## 4. Start sequence

**Remake (O/I).** Every peer loads the map itself (`KM_Networking.pas:2475-2488`), sends "ready to play" (`:1515-1530`),
and the host sends "play" once all are ready (`:2491-2497`). Factorio's joiners download a save from the server
*(knowledge)*, the B-066 model.

**Sequence (Review M2: the host starts from the snapshot too).** Host = host-from-game in 8.1; the 8.5 server runs
the same steps.

| # | Host | Peer |
|---|---|---|
| 1 | Owner's Start: `LobbyRoom` checks all ready (so all hold the map), resolves Random locations, draws the seed (as today), takes D from its delay source and the speed from `speedStep` (section 5) and sends `MatchStart{..., owner, slot names, startId, inputDelay, speedTenths}`. The room stays started and keeps its peers; the router disconnects slotless ones (section 1); a `host::MatchStarter` takes the remote human peers | Leaves the lobby page for the loading page |
| 2 | `game` assembles with `content::assembleMatch` (`shell.cpp:1129`), packs a `content::StartSnapshot` (`sim::saveWorld`, deflate, tick-0 state hash, `shell.cpp:1173`) and **replaces its world** by `content::loadStartSnapshot` into `content::makeRulesWorld(data)`, the function every peer runs (`shell.cpp:1175-1184`). AI controllers come from the assembly and live outside the world (`save_file.hpp:148-149`), so they stay. A failure here aborts the start for everyone (`PeerRouter::abortStart`). The same bytes are the replay's start snapshot (`game_session.cpp:52`) | Waits |
| 3 | `GameSession` is built with the `MatchStart`'s D and speed; the shell calls `PeerRouter::startMatch(Host&, snapshot)`, and `MatchStarter` sends one `MatchSnapshot` to each remote human peer on the bulk lane | Receives it, in either order with `MatchStart` (`RemoteLobby::takeSnapshot`) |
| 4 | Waits | `loadGuestStart` (`guest_start.hpp`) checks `rulesFingerprint` and the map hash; loads with `loadStartSnapshot` into its own `makeRulesWorld(data)`; compares the loaded world's state hash with the snapshot's; takes the terrain look from `content::assembleMatch` of the request the `MatchStart` gives this peer, because the mission lays the enabled hands' fields on the map file's look; uploads to the GPU; sends `MatchLoaded` (`reportLoad`, after the match is built, `shell.cpp:947`). Any failure: `StartFailed{reason}` |
| 5 | Every remote human sent `MatchLoaded`: `MatchStarter` sends `MatchBegin` and the router hands the remote peers over (`LobbyRoom::handOver(host, local, standIns)`, at `MatchBegin`, not at Start; the stand-in is skipped) to the `Host` that `GameSession` built with `TurnScheduler(inputDelay, tick)` and `Host::setSpeed(speedTenths)` (section 5). With no remote human this happens at once. The host seals turns 0..D-1 (`turn_scheduler.hpp:44-47`) once `PeerRouter::phase()` is `Match` | On `MatchBegin`: starts its frame loop at tick 0 |

**Abort.** A `StartFailed`, or a peer lost before `MatchBegin`: `StartAborted{row, reason}` to every peer, which
returns to the lobby page; a lost peer is removed (`removePeer`, which does not broadcast in a started room,
`lobby_room.cpp:81-91`), then `LobbyRoom::reopen` broadcasts once (`lobby_room.cpp:611-619`; `PeerRouter::finishAbort`,
`peer_router.cpp:164-172`); a system line names the peer and the reason (B-092, `startAbortLine`), and the host logs it.
An abort caused by the host's own failed load (`abortStart`) is reported as a failure of the local player's row.

**Snapshot.** `content::StartSnapshot` = `{rulesFingerprint, mapKey, mapHash, mode, playerColors, start tile per hand,
tick-0 state hash, deflated world bytes}`; `net::MatchSnapshot` repeats them plus `startId`, `host` converts
(`host::toMatchSnapshot`). The look (`tile_look.hpp:29-37`) is not sent: the peer builds it by assembling the same
request from its own copy of the map (step 4). Mission events and the seed travel in the blob
(`world.hpp:100`, `world_assembly.cpp:520`); the rules do not (`loadWorld` keeps the target's definitions,
`world_save.hpp:25-28`), so the fingerprint is the only rules guard (Review m1); the tick-0 hash guards the loader.

**Why the host loads too.** Unsaved derived state (passability, region and path caches, logistics marks) can differ
between an assembled and a loaded world while the tick-0 hash agrees (commit `e639cc7a`: setup writes reached the
passability cache only after tick 1). One load path for host, peers and replay removes the class, for one ~1 MB load.
The 8.1d test pins it for solo too: an assembled and a loaded `MapsMP` world, same commands, equal hashes every tick
for 50+ ticks; a C++ test in `tests/content`, as scenario files never run `assembleMatch`.

**While waiting** (steps 1-5): the existing `menu::LoadingScreen` status line (`loading_screen.hpp:20-21`) shows
`TX_MULTIPLAYER_WAITING` (Remake's in-game waiting text, `ref:src/gui/KM_InterfaceGamePlay.pas:2704`); no new
graphics. The host's player sees the same page.

## 5. Input delay and the loop over a real network

**D (decided).** `D = clamp(ceil(speed x (maxRTT/200 + 1.2)), 2, 32)`, and 2 with one human: Remake's formula
(`ref:src/game/gip/KM_GameInputProcess_Multi.pas:276-285`, range `:12-13`, **O** as input lag), evaluated at Start
and re-evaluated in the match. In integers it is
`ceil(speedTenths x (maxRttMs + 240) / 2000)`, so no float enters. maxRTT: `PeerRouter` samples
`roundTripMs` of every remote peer once a second (by a `nowMs` the game passes; `host` reads no clock) and keeps the
last 20 (Remake's ping, `match-network.md:24-25`), skipping the first 2 s after a connect, while ENet's mean starts
at 500 ms (`RttHistory`, `input_delay.hpp`; `enet_transport.hpp:63`). It samples in the lobby and in the match, not
during a start nor in the first 2 s after `MatchBegin`, since the frames the host's loading blocked read as latency;
meanwhile the lobby's samples stand. maxRTT is the highest kept sample of any remote human still in the match (a peer
without one: its current value), not Remake's sum of the two worst (`KM_NetRoom.pas:846-865`, **I**): in a star every
command passes the host once each way. A LAN gives D = 2 at x1, Remake's LAN value.
`host::inputDelay(speedTenths, maxRttMs, humans)` is pure, with a table test: (x1, 0) 2, (x1, 160) 2, (x1, 161) 3,
(x1, 360) 3, (x2.5, 0) 3, a huge RTT 32, one human 2.

**D in the match.** As Remake (`KM_GameInputProcess_Multi.pas:494-495`, `KM_Game.pas:1887-1889`), the host
re-evaluates D every 40 ticks (`Host::kDelayAdjustTicks`, between two ticks of `GameSession::advance`) and at once when
the host changes the speed (`GameSession::requestSpeed`), through `Host::adjustDelay(maxRttMs)`, the only place a
running match's D changes; the shell passes `PeerRouter::matchRttMs()` to the session each frame. The new D is
`host::adjustedInputDelay(D, speed, maxRtt, humans)`: the formula's D when that is higher (a worse link is followed at
once), otherwise D lowered only as far as the formula gives for maxRTT + 50 ms (`kDelayHysteresisMs`), so an RTT
hovering at a boundary does not flap D (Remake has no band; the 20-sample maximum already holds a spike for 20 s).
One human left gives 2. A match without a paced peer ever registered (solo, the stand-in) keeps D = 1. No message
carries D: `TurnScheduler::setDelay` only moves how far ahead later turns are sealed, every `TurnBundle` carries its
key and the guests run each turn at its key, so a change needs no agreement. Growing, the next seal adds the empty
turns up to the new horizon and puts the waiting intents into the last; shrinking, nothing is sealed until the horizon
passes the last sealed key, and the gate (`mayRun`, live D) holds the host until the guests catch up. Test: a host and
a lagging guest with D raised to 7 and lowered to 2 mid-run keep equal hashes at every tick
(`match_pacer_test.cpp`).

**How D and the speed reach the match (Review S-M1).** `MatchStart` carries `inputDelay` (u8, 2..32) and `speedTenths`
(u8, 10 + `speedStep`, 10..25, `message.hpp:54-58`), decoder-bounded, under `kProtocolVersion` 5 (`message.hpp:16`).
`LobbyRoom` takes an optional delay source (`LobbyDelaySource`, `setDelaySource`) and stamps both fields at Start;
`PeerRouter` supplies it from the humans' RTT history through `inputDelay`; without one (solo lobby, tests) it stamps 2.
The host's `GameSession` builds its `Host` with `TurnScheduler(inputDelay, tick)` and sets the speed by the ungated
`Host::setSpeed(tenths)` (`game_session.cpp:46-47`), since `requestSpeed`, the in-match gate, refuses with two humans
(`host.hpp:104-108`). The shell passes the `MatchStart`'s D only when a remote human sits in it, otherwise 1, and its
speed to every start from a hosted lobby (`shell.cpp:1255-1256`); the stand-in alone does not count as a remote human
(`shell.cpp:1143-1147`). A guest's `GameSession` has no `Host`: it keeps the `MatchStart`'s speed for the whole match
(`m_guestSpeed`, `speed()`) and passes it to `FixedStepLoop::advance` (`game_session.cpp:73`); its `inputDelay` is
unused.

**Joint stall limit (Review M3; inference from the scheduler rules).** The host seals key `tickCount + D - 1`
(`turn_scheduler.hpp:26-29`) and, under P1 below, runs only while every remote peer reported at least `tickCount - D`
ticks done. Let g be the host's lead over a peer and l the one-way latency, both in ticks. The peer has its turn when
g >= l - D + 1; the host has the peer's report when g <= D - l. Both hold, and nobody stalls in steady state, while
RTT = 2l <= 2D - 1 ticks: 300 ms at D = 2, 500 ms at D = 3, less up to a frame at each end. The peer hears
`MatchBegin` l late, so it starts with g = l; above RTT = D x 100 ms the host stalls at first until g falls to D - l.
Remake's formula asks D >= RTT/200 + 1.2 ticks where the joint limit needs RTT/200 + 0.5: 0.7 tick of margin.

**Two lag figures.** The host's own player: D - 1 to D ticks. A remote player's intent first travels to the host,
which keys it `tickCount + D - 1`, and the bundle travels back: about RTT + (D - 1 to D) ticks while RTT <= D x 100 ms,
about 2D ticks above (inference). LAN, D = 2: both about 100-200 ms; Remake gives everyone D = 200 ms. Internet, RTT
200 ms, D = 3: the host's player 200-300 ms, a remote one 400-500 ms; Remake gives everyone 300 ms (owner question 1).

**Peers gate on their turn.** `GameSession::advance` breaks out of the frame's ticks when `MatchPacer::mayTick` is
false (`game_session.cpp:80-86`), which for a peer means `TurnInbox::ready` is false, so a peer never runs a tick without
its turn; the inbox refuses duplicates and stale keys (`turn_inbox.hpp:26-41`). This closes Recon's "not verified" item
(`readiness.md:155`) for the game.

**The host waits for its peers (P1, as built).** Without a gate the host would seal on its own clock and a slow peer
would fall behind without bound. Remake
waits for every non-dropped player's commands of the next tick (`research/kam-remake/simulation.md:40`, **O**:
everyone freezes), as 0 A.D.'s server does; Factorio drops clients that fall too far behind *(knowledge)*.

| Variant | Host pacing | For | Against |
|---|---|---|---|
| **P1. Progress reports** | Each peer sends `TickDone{tick}` after each tick (10 small messages/s); the host runs its tick t only when every paced human peer reported >= t - D | Everyone stalls together, as Remake; the same data feeds the 15 s drop timer (8.2) and the adaptive D (8.4) | One message kind more, ~10 bytes x 10/s per peer |
| P2. Host never waits | As today | No change | Unbounded lag for a slow peer; contradicts Remake's observable freeze |
| P3. Piggyback on hash reports | Pacing from the 8.3 hash report every 10 ticks | No extra message | 1 s granularity; couples pacing to desync detection |

**Decided: P1, defined (Review m7).** A peer sends `TickDone{ticks}` after each tick, `ticks` = its
`tickCount()` after the tick (`MatchPacer::runTick`, `match_pacer.cpp:81-84`; once per tick, never repeated).
`Host::mayRun(tickCount)` is true when every paced peer that is not lost reported at least `tickCount - D` (always
while tickCount <= D and without paced peers, `host.cpp:89-94`). `Host::receive` only raises a peer's mark
(`host.cpp:75-79`). The pacing set is the peers registered `paced` (`Host::addPeer`): the remote human peers handed
over at `MatchBegin`; the host's local player on loopback and the developer's stand-in are not in it, and
`Host::peerLost` removes a peer when the slot becomes Left. An Away slot stays in the gate. The gate lives in `host`
(the 8.5 server reuses it).

**`MatchPacer` (`src/game/src/match_pacer.hpp`).** The turn flow of one machine's match, free of rendering so a test
runs a host and a guest against each other; a non-owning view that `GameSession::pacer()` builds where it is used.
- *Host role* (`forHost`): `deliverTurns` polls the one endpoint `Host::poll(hostEnd)`, seals through
  `tickCount + D - 1` (`seal`, or `sealNow` for a save made during a pause) and moves the local player's bundles into
  its inbox. A tick then runs only when `mayTick` holds: the gate order is seal, then `Host::mayRun`, then
  `TurnInbox::ready`. Sealing comes first so a gated host still seals what its peers wait for (a repeated
  `seal(tickCount)` seals nothing new, `turn_scheduler.hpp:44-46`). The host also runs its controllers after each tick.
- *Peer role* (`forPeer`): no `Host`; turns arrive by `pushTurn` (accepted before `MatchBegin` too), a tick runs once
  its turn is in the inbox, and `TickDone` goes to the host after every tick.

Cost of P1: at most 0.5 kB/s per peer with headers. 8.3 adds its hash to `TickDone` under its own protocol bump; no
field is reserved now.

**Renderer while stalled (8.1).** A stalled frame runs no tick and shows the last state (the frame's events are cleared
at the start of `advance`, `game_session.cpp:76-77`); camera, selection, UI and sending intents keep working. A stall
drops time: `FixedStepLoop::advance` has already taken the frame's ticks (`game_session.cpp:73`) and the break at
`:84-86` discards the rest, so there is no catch-up; P1 slows everyone to a peer that stalled, as in Remake. The waiting overlay after `max(10, speed)` missed
ticks and the 15 s drop button (`match-network.md:34-37`) are 8.2.

## 6. Out of 8.1

| Out | Stage | What 8.1 does instead |
|---|---|---|
| Waiting overlay, 15 s drop button, `DefeatHand`, Lost-hand refusal, B-089 ghost cleanup | 8.2 | Stall silently; a guest that loses the host during the match gets TX 610 (`TX_MULTIPLAYER_HOST_DISCONNECTED`, "The host (%s) has quit", `KM_Networking.pas:1423`) on the menu's error page (`Shell::serviceGuestMatch`, `shell.cpp:853-863`); a guest that quits goes to the menu (`shell.cpp:452-455`); at the host `Host::peerLost` takes a lost peer out of pacing, the shell logs one line "player of hand N left the match" (`shell.cpp:269-272`), its hand idles, the others play on. The same TX 610 names the host when it leaves during a start (`shell.cpp:889-896`) |
| Hash report, desync freeze, diagnostic saves | 8.3 | Only the tick-0 hash check at load; a later desync goes unnoticed |
| Adaptive D, ping display, pause/speed requests over the wire | 8.4 | Fixed D; speed is the lobby's; pause refused with more than one human (already the gate, `host.hpp:98-108`); a guest's pause and speed requests are refused, as it has no `Host` (`game_session.cpp:232-238`); a developer stand-in is not a human, so pause and speed stay allowed beside it |
| Saves of a match with players on other machines | later | None: no save template is kept for a match with a remote human or for a guest (`shell.cpp:940`, `:1195`); a hosted match with only the stand-in saves as before |
| Dedicated server executable, Linux gate | 8.5 | Host-from-game only |
| LAN beacon, server list, bans by address | 8.5, 8.6 | Join by IP and port; a ban holds a `PeerId` (`LobbyRoom::addPeer` refuses a banned id, `lobby_room.cpp:66`), and ENet never reuses an id, so a banned player who reconnects gets a fresh id and is let in (Review S-m2; deferred to 8.5/8.6) |
| Replays viewer, MP save, return-to-lobby vote, host-leave autosave | 8.7, 8.9 | Host keeps its command log as today |
| Rejoin | 8.8 | Added by [ADR-0047](../decisions/0047-match-reconnect.md). |
| Spectators, map download, encryption, NAT | 8.8+ | |

## 7. Module placement (Review M5)

All within overview.md (`docs/architecture/overview.md:46-58`): `data` deps `core`; `content` `core data sim`; `net`
`core sim`; `host` `core data sim ai content net`.

| Piece | Module | Why there |
|---|---|---|
| `deflate`/`inflate` with an output cap | data | already links zlib; `content` reaches it |
| `StartSnapshot`, pack and `loadStartSnapshot` | content | needs `saveWorld`, `makeRulesWorld`, the rules fingerprint |
| `EnetLibrary`, `EnetTransport`, peer events, lanes; every wire kind incl. `MatchSnapshot` | net | sees no `content`, so `MatchSnapshot` repeats the fields |
| `StartSnapshot` <-> `MatchSnapshot`, join check, `MatchStarter`, `PeerRouter`, `Host` pacing (`mayRun`, `peerLost`), `inputDelay`, `RttHistory` | host | sees both `content` and `net`; the 8.5 server reuses it |
| Join by address, Password window events, `SetPassword` request | menu | the pages own their widgets |
| `JoinFlow`, `RemoteLobby`, `loadGuestStart`, `MatchPacer`, `GameSession` (host and guest), `DevGuest`, host-from-game wiring | game | the only module that sees all of them |

## 8. Not verified

- The fork: its behaviour beyond the declarations and paths the code uses, and the reassembly bound of a pending
  peer's packet (m8). Snapshot size, deflate ratio and debug start time are measured (section 2).
- Section 5's stall limit and lag figures are a model; *(knowledge)* items (0 A.D., Spring, Factorio) were not fetched.
- What Remake's loading page shows while waiting; whether it shows the room password to guests (it sends it to a
  joiner, `KM_Networking.pas:1270`).

## 9. ADR-0041 addendum

1. Collision 8 and Lobby "Start" (records B-066): the host assembles and packs the tick-0 snapshot; the host and every
   peer load it with one function, from one byte string that is also the replay's start; the snapshot carries the
   tick-0 state hash; the rules fingerprint is the only rules guard; the map hash is a ready condition and peers still
   need the map files for the look and texts.
2. Reconnect is governed by [ADR-0047](../decisions/0047-match-reconnect.md). The same live process keeps its world
   and resumes with the missing turns and resent intents. See [match-reconnect.md](match-reconnect.md) for the wire
   protocol and sequence.
3. Transport: peer events and RTT in `Transport`; `send` lanes = two reliable ENet channels; one message per packet;
   in network wiring one router per process is the only reader of an endpoint (dispatch table, section 1), and a
   networked `GameSession` reads only its own loopback (`Host::poll(endpoint)`); single-threaded servicing, no
   network thread in 8.1.
4. Join: protocol version at the ENet connect, refusal naming both versions; `LobbyJoin` with build label,
   fingerprint and password; Remake's password flow (`PasswordRequired` keeps the peer pending); final refusals with
   Remake's texts; equal labels join in development, player builds refuse dirty or unknown labels; kick and ban
   disconnect with Remake's texts; a ban holds a `PeerId` and does not survive a reconnect until 8.5/8.6.
5. Start: `MatchStart` (owner, names, `startId`), `MatchSnapshot` (`startId`), `MatchLoaded`, `MatchBegin`; peers
   still pending at Start are disconnected with `GameInProgress`; `StartFailed` or a lost slot peer aborts with
   `StartAborted` (remove, then reopen); handover of the remote peers to `Host` at `MatchBegin`, the owner registered
   once by its own session.
6. Pacing: `TickDone` every tick. The host runs only while every paced human reported at least `tickCount - D`.
   A stall drops time. See section 1 for how leaving or losing the link affects the pacing set.
7. D: Remake's formula once at Start from the lobby's RTT samples, fixed for the match, 2 with one human; adaptive
   in 8.4. `MatchStart` carries D and the lobby's speed; the match's `Host` is built with that D and set to that speed
   (`Host::setSpeed`).
8. ENet alone, `zpl-c` v2.7.3 at `0f2cd89ece8d2c626d5aaef3a748ea888de388d8`; compression in `data`, the snapshot in
   `content`, the start, routing and pacing in `host`. The snapshot is one deflated message, packets capped at 16 MB,
   inflate at 64 MB, no own chunking.
9. The remote player's extra lag of section 5, as the owner answers question 1 (recommended: a deviation in 8.1).
10. Guest mode: a guest's `GameSession` has no `Host`; its `MatchPacer` has the peer role (`src/game/src/match_pacer.hpp`):
    bundles are pushed in, `TurnInbox::ready` gates each tick, `TickDone` follows every tick. `RemoteLobby` is the only
    reader of the guest's endpoint and queues the bundles, which the shell hands over by `takeTurns` and
    `GameSession::pushTurn`. The speed is the `MatchStart`'s; pause and speed requests are refused; the match is not saved.

## 10. Slices for 8.1

The code slices of 8.1 (ENet and transport, wire v5, snapshot, router and join check, pacing, start, menu, host
listening, joiner, networked start and match) are built; the stage's status lives in `docs/status.md`, the code maps of
each slice in `docs/recon/net8-recon/` in git at `2672b98a`. Still open from this plan, outside the stage: a `chore` that makes
`tools/package.ps1` refuse a dirty tree (section 3), and the update of overview.md (`net`, `host`, `data`, `game`) and
Design's Lobby section, which do not yet describe this code.

## 11. Open questions for the owner

1. **A remote player's extra lag on the internet.** In our star a remote player's command waits about one RTT more
   than the host's player's (section 5): the host keys an intent when it arrives, and a peer learns even its own
   commands from the bundle. Remake gives everyone the same D: each player keeps its own commands locally at tick + D
   (`ref:src/game/gip/KM_GameInputProcess_Multi.pas:288-300`, **I**). Invisible on a LAN (D = 2, both 100-200 ms),
   about +200 ms at an RTT of 200 ms. Two ways to equal delay (Review second pass, section 3):
   - (a) *The peer keys its intent `p + D`; the host seals key k once every peer declared it.* A peer still waits for
     its own commands to come back, so the stall limit falls from 2D - 1 to about D ticks of RTT and D must grow to
     about RTT/100 + margin (Remake's D = 3 at x1 stalls at RTT 360 ms): everyone, the host's player included, gets a
     much larger delay than today and than Remake. Cost: a new D formula (owner decision), sealing on reports, a key
     in `Intent`; about one more `host` slice.
   - (b) *Remake's model:* per-hand input streams relayed when complete, merged per key in hand order, each peer
     applying its own from a local schedule. Remake's equal D at its RTT/2 cost, but it undoes ADR-0041 decision 1
     (one host-sealed bundle per key) and rewrites `TurnScheduler`, `TurnInbox`, `TurnBundle`, `SavedTurns` and
     their invariants: two or three opus slices before the first network match, and an ADR change.

   **Decided by the owner (2026-12-14, ADR-0043 decision 9, deviation #96):** the extra lag is accepted for 8.1;
   8.4, which owns the adaptive D, revisits it, where (b) can be done once with it (a protocol bump costs nothing then).
