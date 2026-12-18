# LAN beacon (phase 8, stage 8.6)

Design note for the source of the in-game server list: how a game finds dedicated servers and locally hosted games on the
local network. Input to the design review and the ADR. Based on the mapping note
[8.6-map.md](../recon/phase8-recon/8.6-map.md) (main `b94f033b`, Remake excerpts and our hooks; "map" below) and on
[multiplayer.md](multiplayer.md) (Dedicated server) and [ADR-0041](../decisions/0041-match-loop-and-multiplayer.md). The
owner decided the points marked "decided" on 2026-12-18; the player-visible differences from Remake are
[deviation #102](deviations.md#d102). Practice of other engines is from knowledge, not fetched.

## 1. Goal

The server list page (done, stage 7.1b) already models Remake's list and joins a selected row, but nothing feeds it. The
beacon is that source for the local network: a player opens the list and sees every dedicated server and every game
hosted on the network, with name, state and player count, and joins with a click. Out of scope: the internet list
(master server, multiplayer.md "Dedicated server"), and ban by address (the beacon never sees a joiner).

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
3. **Expiry.** An entry disappears after 6 s without an announce (3 intervals). Refresh clears the list and listens again.
4. **List first, details last.** The list shows columns (name, state, player count); the details panel (map, players,
   ping) comes in the last slice.
5. **Opt-out.** `beacon=true` in `server.properties`, on by default; `false` makes the server silent. A hosted game
   announces by default; an option for it is a later addition.
6. **Sockets.** ENet's socket calls inside `net` (section 5), no platform-specific code.

The announcer lives as long as the lobby or match it announces (Remake: as long as the in-process server) and sends in
lobby, loading and game, so the list shows a game in progress with its state.

## 5. Socket API check

Checked in the fetched sources, `build/debug/_deps/enet-src/include/enet.h` (zpl-c fork 2.7.3, the commit pinned in
`cmake/Dependencies.cmake`). Present, all `ENET_API`:

| Need | ENet call |
|---|---|
| Create a UDP socket | `enet_socket_create(ENET_SOCKET_TYPE_DATAGRAM)` |
| Broadcast option | `enet_socket_set_option(s, ENET_SOCKOPT_BROADCAST, 1)` (Windows: `SO_BROADCAST`) |
| Shared bind | `enet_socket_set_option(s, ENET_SOCKOPT_REUSEADDR, 1)` |
| Bind | `enet_socket_bind(s, &address)` |
| Non-blocking receive | `ENET_SOCKOPT_NONBLOCK`, then `enet_socket_receive` (fills the sender address) |
| Send | `enet_socket_send(s, &address, buffers, count)` |
| Close | `enet_socket_destroy(s)` |
| Address from text and back | `enet_address_set_host_ip`, `enet_address_get_host_ip` |

Result: every call exists, so `net` needs no platform-specific code and the server needs no new module. The existing
`EnetTransport` already links `ws2_32` and `winmm` for Windows, so linking is unchanged.

One point the header does not settle. The build is dual-stack (`ENET_IPV4_ONLY` is not defined, `ENET_IPV6` is on), so
`ENetAddress` holds an IPv6 address and the IPv4 broadcast is the v4-mapped form `::ffff:255.255.255.255`
(`enet_v4_noaddr`). Whether a dual-stack Windows socket delivers a datagram to that address, and whether a bound
listener receives it, is not shown by reading the source. Slice 8.6a checks it with a loopback test and the first real
LAN run; if it fails, an IPv4-only socket (`ENET_SOCKOPT_IPV6_V6ONLY` is set by ENet itself, so the fix is in how the
address is built) or the subnet's directed broadcast address is the fallback. Open question 1.

## 6. Beacon payload

One datagram, one packet, under 200 B, little-endian fixed fields, built and parsed by one codec in `net`:

| Field | Type | Meaning |
|---|---|---|
| magic | 4 bytes | `KRBC`; anything else is dropped |
| beacon version | u8 | layout of this datagram; unknown versions are dropped |
| protocol version | u16 | the net protocol the server speaks (the handshake's own number) |
| game port | u16 | ENet port to connect to; the address is the datagram's sender |
| state | u8 | Lobby, Loading, Game |
| players | u8 | connected players |
| max players | u8 | slots |
| flags | u8 | bit 0 locked (password) |
| name | length-prefixed UTF-8 | server or game name, capped at 64 bytes |

Rules. The codec rejects a wrong magic, an unknown beacon version, a truncated body and a name longer than the cap; a
malformed datagram is dropped without an effect. The size limit is one MTU-safe datagram (the packet stays far under
1400 B); the later details slice adds fields by raising the beacon version or appending fields behind a length, and
fits 12 player names inside one datagram.

Versioning. The beacon version covers only the datagram layout. Compatibility with the game is the protocol version:
recommended that the list **hides** a server whose protocol version differs from the game's, as Remake skips rooms of
another revision, because such a row cannot join (the handshake would refuse it). Showing it greyed out with the
reason is the alternative; it costs a UI state that does not exist today. Open question 2.

## 7. Listener behaviour

The game listens on UDP 56790 only while the server list page is open, and closes the socket on leaving it.

- Key. An entry is identified by sender address and game port. A datagram from a known key updates its fields and its
  last-heard time; it never adds a second row, and several servers on one machine are different ports.
- Expiry. An entry not heard for 6 s of the listener clock is removed. A server that returns after expiry appears again.
  The clock is the loop's monotonic millisecond time passed in by the caller; the listener reads no wall clock.
- Selection. The set is handed to `ServerListPage::setRooms`, which keeps the selection by identity, so a repaint as
  entries come and go does not lose it. A selected entry that expires leaves a cleared selection, as any removed row.
- Refresh. The Refresh button clears the set and restarts the listener; the list then refills within about 2 s.
- Type and order. Rows are type Local, so the page's existing sort keeps them on top.
- Failure. A bind failure (port in use, no permission) is logged and the page shows an empty list, like Remake. Two game
  instances on one PC share the port only if both bind with `REUSEADDR`; this is a developer case and is not promised.
- Join. A click joins through the existing `JoinRequested` path with the sender address and the announced game port.
- Own beacon. A game that hosts also receives its own announce on the same machine; it is hidden from its own list.

## 8. Where it hooks in

| Module | Change |
|---|---|
| `net` | Beacon codec, a UDP datagram socket over ENet's socket calls, `BeaconAnnouncer` (sends on an interval from a snapshot it is given) and `BeaconListener` (collects entries with last-heard time). No `sim` dependency beyond the existing `DEPS core sim`; no new dependency |
| `server` | `runServe` builds the announcer from the server name, port and `LobbyServer::state()`; the `beacon` key in `serve_options` and `server.properties`; log lines for start and for a failed bind |
| `game` | The Shell owns the listener while the list page is open and feeds `setRooms`; `Shell::startHosting` also starts an announcer, which needs the name from `HostRequest` (today only the port is passed) |
| `menu` | No change to the page model; it already holds `ServerRoom` and joins a row |

Constraints. No socket code in `platform`: the server cannot link it (it would pull in the renderer), and ENet's own
calls make that unnecessary. No Windows-only API outside `platform`. The server builds without renderer, UI and audio.
Determinism is unaffected: the beacon reads simulation state only through `LobbyServer::state()` and writes none, and
nothing from it enters a hash, a command or a save. Datagrams are untrusted input: the codec bounds every length and
the listener caps the number of entries it keeps (recommended 256) so a flood cannot grow memory.

## 9. What the review should pin with a test

- Codec round trip, and rejection of wrong magic, unknown beacon version, truncated body, oversized name and a name
  length that points past the datagram.
- Listener: dedupe by address and port, expiry at 6 s and reappearance, refresh clearing, the entry cap, a protocol
  version mismatch hidden.
- A loopback socket test: an announcer's datagram reaches a listener on the same machine (also settles the dual-stack
  point in section 5).
- Determinism guard: running a match with the announcer on and off gives the same state hash.

## 10. Open questions

1. **Does the v4-mapped broadcast work on a dual-stack Windows socket?** Not settled by the header. Recommend the 8.6a
   loopback test plus one real two-machine run before 8.6c; fall back to an IPv4 address build or the directed
   broadcast address if it fails. No owner decision needed unless the fallback needs per-interface enumeration, which
   would need platform code.
2. **Foreign protocol version: hide or show greyed?** Recommend hide, as Remake does.
3. **Firewall.** The first server or hosted game opens a UDP socket and Windows may ask permission; the broadcast may
   also be blocked on a public network profile. Recommend a line in the manual, nothing in code.
4. **Ping.** A short ENet connect per row costs a connection each; recommend leaving ping to the last slice and
   measuring it only for the selected row.
5. **Hosted-game opt-out.** Recommend a game option later; the first version announces always, as Remake's default.
