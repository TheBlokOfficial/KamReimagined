# LAN beacon (phase 8, stage 8.6)

Design note for the source of the in-game server list: how a game finds dedicated servers and locally hosted games on the
local network. Reviewed in [lan-beacon-review.md](reviews/lan-beacon-review.md); the decision is
[ADR-0045](../decisions/0045-lan-beacon.md). Based on the mapping note
[8.6-map.md](../recon/phase8-recon/8.6-map.md) (main `b94f033b`, Remake excerpts and our hooks; "map" below) and on
[multiplayer.md](multiplayer.md) (Dedicated server) and [ADR-0041](../decisions/0041-match-loop-and-multiplayer.md). The
owner decided the points marked "decided" on 2026-12-18; the player-visible differences from Remake are
[deviation #102](deviations.md#d102). Practice of other engines is from knowledge, not fetched.

## 1. Goal

The server list page (done, stage 7.1b) already models Remake's list and joins a selected row, but nothing feeds it. The
beacon is that source for the local network: a player opens the list and sees every dedicated server and every game
hosted on the network, with name, state and player count, and joins with a click. Out of scope: the internet list
(master server, multiplayer.md "Dedicated server"), ban by address (the beacon never sees a joiner) and a scan datagram
that makes announcers answer at once.

## 2. What Remake does (r16397)

Detail and citations in map section 1.

- Request/response. Every server and locally hosted game listens on UDP 56789; the game opens a scan port, broadcasts one
  datagram to 255.255.255.255:56789 when the page opens or Refresh is pressed, and each announcer answers by unicast
  with its game port and name.
- The answer carries only address, port and name. The game then connects to each server over TCP, 16 at a time with a 5 s
  timeout, and asks for its info; the rows (state, players, ping) and the details panel come from that query.
- Entries never expire; Refresh clears and scans again. Local servers sort on top. Rooms of another game revision are
  skipped. Announcing is a setting (`UDPAnnounce`, default on). A second server on one machine cannot bind the announce
  port, and Remake only logs it.
- A failed listen shows nothing to the player; the list stays empty.

## 3. Variants

All variants stay outside `sim` (no state, no hash), use no Windows-only API outside `platform`, keep the server free of
`platform`, and add no dependency.

| Variant | How it works | For | Against |
|---|---|---|---|
| A. Request/response broadcast (Remake) | Servers listen on a fixed port; the game broadcasts a scan; servers answer by unicast | Same behaviour as Remake; the list fills at once | Every announcer needs a listening socket on the shared port, so a second server or hosted game on a machine fails to bind; no expiry model; our design runs one match per process, so several per machine is normal |
| B. Push beacon | Every announcer broadcasts a small datagram every ~2 s to a fixed port; the game listens only while the list page is open | Announcers only send, so any number per machine; expiry follows from silence; state and player count stay fresh without a query | The list fills over ~2 s, not at once; constant ~100 B per 2 s per announcer |
| C. Multicast or ENet intercept | Multicast group with TTL 1, or answering scans through ENet's intercept hook on the game port | Multicast avoids the broadcast address | Multicast needs IGMP and some Wi-Fi and virtual adapters drop it; a scan to the game port must know a port that varies per host |

Other engines: Unreal's LAN sessions (`OnlineSubsystemNull`) use a broadcast beacon answering a query; the Quake 2/3 and
Source browsers broadcast a query to a fixed port and servers answer by unicast; ENet ships socket wrappers but no
discovery. Both are variant A; B trades the query for a periodic announce, which is the simplest model with expiry and
several servers per machine. The research note
[multiplayer-networking.md](../research/tech-stack/multiplayer-networking.md) section 5 recommends an own UDP broadcast
beacon with a versioned payload (runner-up `mjansson/mdns`).

## 4. Chosen variant (decided)

Variant B. Remake's request/response (A) stays the documented runner-up: a scan datagram that makes announcers send
their beacon at once can be added later if the owner wants an instant fill, without changing the payload.

1. **Push.** The dedicated server and a locally hosted game announce about every 2 s by UDP broadcast; the game listens.
2. **Port.** UDP 56790, fixed. Our ENet game port 56789 is UDP and would collide with Remake's announce port number.
3. **Expiry.** An entry disappears after 6 s without an announce (3 intervals). Refresh clears the list; the listener
   keeps listening (section 7).
4. **List first, details last.** The list shows columns (name, state, player count); the details panel (map, players,
   ping) comes in the last slice.
5. **Opt-out.** `beacon=true` in `server.properties`, on by default; `false` makes the server silent. A hosted game
   always announces.
6. **Sockets.** ENet's socket calls inside `net` (section 5), no platform-specific code.
7. **Foreign protocol hidden.** The listener drops a beacon whose protocol version differs from the game's.
8. **Ping** only for the selected row (details slice).

The announcer lives as long as the lobby or match it announces (Remake: as long as the in-process server) and sends in
lobby, loading and game, so the list shows a game in progress with its state. It is owned by one object (the server's
`runServe` or the game's Shell); its destructor closes the socket, so leaving the lobby, or starting a join instead of a
host, stops the beacon with no separate call.

## 5. Socket API check

Checked in the fetched sources, `build/debug/_deps/enet-src/include/enet.h` (zpl-c fork 2.7.3, the commit pinned in
`cmake/Dependencies.cmake`). Present, all `ENET_API`:

| Need | ENet call |
|---|---|
| Create a UDP socket | `enet_socket_create(ENET_SOCKET_TYPE_DATAGRAM)` |
| Broadcast option | `enet_socket_set_option(s, ENET_SOCKOPT_BROADCAST, 1)` (Windows: `SO_BROADCAST`) |
| Dual-stack | `enet_socket_set_option(s, ENET_SOCKOPT_IPV6_V6ONLY, 0)` |
| Shared bind | `enet_socket_set_option(s, ENET_SOCKOPT_REUSEADDR, 1)` |
| Bind | `enet_socket_bind(s, &address)` |
| Non-blocking receive | `ENET_SOCKOPT_NONBLOCK`, then `enet_socket_receive` (fills the sender address) |
| Send | `enet_socket_send(s, &address, buffers, count)` |
| Close | `enet_socket_destroy(s)` |
| Address from text and back | `enet_address_set_host_ip`, `enet_address_get_host_ip` |

Result: every call exists, so `net` needs no platform-specific code and the server needs no new module. The existing
`EnetTransport` already links `ws2_32` and `winmm` for Windows, so linking is unchanged.

Dual-stack. The build has `ENET_IPV6` on (`ENET_IPV4_ONLY` is not defined), so `ENetAddress` holds an IPv6 address and
the IPv4 broadcast is the v4-mapped form `::ffff:255.255.255.255` (`enet_v4_noaddr`). ENet clears
`ENET_SOCKOPT_IPV6_V6ONLY` only inside `enet_host_create`, not in `enet_socket_create`, which makes a bare `PF_INET6`
socket; on Windows such a socket is IPv6-only, so it could neither send to the mapped broadcast address nor receive an
IPv4 broadcast, and the beacon would work on no LAN. The beacon socket therefore sets `V6ONLY` to 0 explicitly, before
bind and before send. The 8.6a loopback test goes through the real broadcast address `enet_v4_noaddr` (not `::1`) and
must fail without that option.

Interfaces. On Windows `255.255.255.255` leaves through one interface only, the best route. A PC with a VPN, Hyper-V or
WSL adapter may announce on the wrong network. The first version accepts this; the two-machine run (before 8.6c) is made
on a machine with such an adapter if the owner has one. Per-interface enumeration stays out, since it needs platform
code.

## 6. Beacon payload

One datagram, one packet, at most 81 B, little-endian fixed fields, built and parsed by one codec in `net`:

| Field | Type | Meaning |
|---|---|---|
| magic | 4 bytes | `KRBC`; anything else is dropped |
| beacon version | u8 | layout of this datagram; unknown versions are dropped |
| protocol version | u8 | `kProtocolVersion`, the net protocol the server speaks (the handshake's own number) |
| instance id | u32 | random per announcer, drawn once from an OS source (never the sim RNG) |
| game port | u16 | ENet port to connect to; must not be 0 |
| state | u8 | Lobby, Loading, Game |
| players | u8 | connected players |
| max players | u8 | slots, 1 to `kMaxLobbySlots` |
| flags | u8 | bit 0 locked (password) |
| name | length byte + UTF-8 | server or game name, capped at 64 bytes |

Source of the values. `net::LobbyState` holds slots but no phase and no connected-player count, and `LobbyServer` has no
phase accessor. The announcer therefore takes a small `BeaconSnapshot {state, players, maxPlayers, locked, name,
gamePort}` struct from `net`, which its owner (`runServe`, the Shell) fills every tick; the announcer reads nothing else.
The accessor `LobbyServer` must gain for the phase and the player count is a slice 8.6c task.

Rules, all pinned by the codec test. The codec rejects: a wrong magic; an unknown beacon version; a truncated body; a
datagram longer than the largest valid one (the receive buffer is larger than 81 B so that oversize is seen); a name
length byte past the remaining bytes or above the cap; trailing bytes; `players` above `maxPlayers`; `maxPlayers` of 0 or
above `kMaxLobbySlots`; an unknown `state`; game port 0; a name that is not valid UTF-8 or holds control characters (the
row renders it). A rejected datagram is dropped without an effect. The address of a row always comes from the datagram's
source, never from the payload, and no later field may carry one.

Versioning. The beacon version covers only the datagram layout. Compatibility with the game is the protocol version: the
listener hides a server whose protocol version differs from the game's, as Remake skips rooms of another revision,
because such a row cannot join (the handshake would refuse it).

## 7. Listener behaviour

The game listens on UDP 56790 only while the server list page is open. The socket opens once per page visit and closes on
leaving the page.

- Key. An entry is identified by (sender address, instance id). A datagram from a known key updates its fields and its
  last-heard time. Several servers on one machine differ by instance id. A restart with a new instance id creates
  a separate row even on the same port. The old row expires after 6 s of silence.
- Expiry. An entry not heard for 6 s of the listener clock is removed. A server that returns after expiry appears again.
  The clock is the loop's monotonic millisecond time passed in by the caller; the listener reads no wall clock.
- Selection. The set is handed to `ServerListPage::setRooms`, which keeps the selection by identity, so a repaint as
  entries come and go does not lose it. A selected entry that expires leaves a cleared selection, as any removed row.
- Refresh. The Refresh button clears the set only and keeps the socket open; the list then refills within about 2 s.
- Type and order. Rows are type Local, so the page's existing sort keeps them on top. The listener drops a foreign
  protocol itself, so the page never sees it; `ServerRoom.revision` stays empty.
- Failure. A bind failure (port in use, no permission) is logged only, and the page shows an empty list with no text,
  like Remake. The next visit to the page tries the bind again.
- Join. A click joins through the existing `JoinRequested` path with the sender address and the announced game port.
- Own beacon. The Shell passes the instance id of its own announcer to the listener, which skips datagrams carrying it.
  This works with several network adapters and with the v4-mapped address form.
- Limits. The table holds at most 256 entries and at most 8 per sender address (the legitimate case is a few servers per
  machine). On a full table the datagram is dropped and nothing is evicted, so a flood cannot hide servers already
  listed. A poll drains at most 64 datagrams, so a flood cannot stall the frame. `enet_socket_receive` returning 0 means
  nothing now (it also covers `WSAECONNRESET`); `-2` is a truncated datagram, skipped while the drain continues; `-1` is a
  failure that closes the listener.
- Spoofing. A forged source address on a LAN is not defended and does not need to be: a fake row can only point at a host
  that then refuses or fails the handshake.

## 8. Where it hooks in

| Module | Change |
|---|---|
| `net` | Beacon codec, a UDP datagram socket over ENet's socket calls, `BeaconSnapshot`, `BeaconAnnouncer` (sends on an interval from the snapshot it is given) and `BeaconListener` (collects entries with last-heard time). Clock and datagram source are injected. No `sim` dependency beyond the existing `DEPS core sim`; no new dependency |
| `server` | `runServe` builds the announcer and fills the snapshot each tick from the server name, port and the new `LobbyServer` accessor; the `beacon` key in `serve_options` and `server.properties`; log lines for start and for a failed bind |
| `game` | The Shell owns the listener while the list page is open and feeds `setRooms`; `Shell::startHosting` also creates an announcer, which needs the name from `HostRequest` (today only the port is passed) |
| `menu` | No change to the page model; it already holds `ServerRoom` and joins a row |

Constraints. No socket code in `platform`: the server cannot link it (it would pull in the renderer), and ENet's own
calls make that unnecessary. No Windows-only API outside `platform`. The server builds without renderer, UI and audio.
Determinism is unaffected: the beacon reads simulation state only through the snapshot its caller builds and writes none,
and nothing from it enters a hash, a command or a save. Datagrams are untrusted input (sections 6 and 7).

## 9. What to pin with a test

- Codec: round trip of every field; each rejection in section 6; the written protocol byte equals `kProtocolVersion`.
- Listener, with a fake clock and fake datagram source: dedupe by key; expiry at exactly 6000 ms and reappearance;
  Refresh clears the set but keeps listening; global and per-address caps with the drop-new rule; foreign protocol
  hidden; own instance id skipped; drain limit per poll; `-2` skipped and `-1` closes.
- Announcer: sends at 2 s intervals of the injected clock, carries the snapshot given at send time, silent after
  destruction (the listener sees expiry).
- Socket (loopback, real): an announcer's broadcast datagram reaches a listener on the same machine through the IPv6
  socket with `V6ONLY=0`; the sender address arrives as plain IPv4 text.
- Server: `beacon=false` sends nothing; two server processes on one host appear as two rows.
- Determinism: a match with the announcer on and off gives the same state hash.

## 10. Order of work

Nothing touches `sim` or the save, so no slice changes a save version.

- **8.6a.** Codec, socket wrapper and the real loopback test including the dual-stack case. New code in `net` only.
- **8.6b.** `BeaconAnnouncer`, `BeaconListener` and `BeaconSnapshot` with the injected clock and datagram source (no real
  socket in their tests); expiry, dedupe, caps and the clock belong here, so the flood and expiry tests are fast. New
  code in `net` only.
- **8.6c.** Server: announce in `runServe`, the `beacon` key, log lines, the `LobbyServer` accessor for phase and player
  count. The two-machine run of section 5 happens before this slice.
- **8.6d.** Game: the listener in the Shell feeding `setRooms`, a click joins. The first end-to-end path: the server
  announces, the list shows it, a click joins.
- **8.6e.** A hosted game announces (name passed from `HostRequest` into `startHosting`).
- **8.6f.** Details panel and ping for the selected row; owner-gated.

## 11. Remaining notes

- **Firewall.** The first server or hosted game opens a UDP socket and Windows may ask permission; the broadcast may also
  be blocked on a public network profile. A line in the manual, nothing in code.
- **Ping.** A short ENet connect per row costs a connection each, so it runs for the selected row only, in the last slice.
