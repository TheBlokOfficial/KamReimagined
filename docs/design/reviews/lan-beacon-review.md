# Review: LAN beacon design note (stage 8.6)

Target: `docs/design/lan-beacon.md`, against the map note, deviation #102, overview.md, ADR-0041 and multiplayer.md
"Dedicated server". Owner decisions (2 s push, UDP 56790, 6 s expiry, columns first, `beacon=true`, hide foreign
protocol, ping for the selected row only) are taken as given.

Verdict: **adopt with fixes.** The variant, port, module placement and ENet-socket approach hold up. Two items must be
settled in the note before the ADR (F1, F2); the rest are fixes to apply in the note.

## Findings (most severe first)

**[major] F1. lan-beacon.md:85-90 — the dual-stack claim is wrong in the direction that matters.** The note says ENet
sets `ENET_SOCKOPT_IPV6_V6ONLY` itself. It does that only inside `enet_host_create` (enet.h:4604, 4624), not in
`enet_socket_create` (enet.h:5803-5809), which makes a bare `PF_INET6` socket. On Windows a bare IPv6 socket is
IPv6-only by default, so a raw socket from `enet_socket_create` cannot send to `::ffff:255.255.255.255`, and a
listener bound to `::` receives no IPv4 broadcast. The beacon would silently work on nobody's LAN. Fix: state in the
note that the beacon socket calls `enet_socket_set_option(s, ENET_SOCKOPT_IPV6_V6ONLY, 0)` explicitly before bind and
send, and that the 8.6a loopback test must fail without it (use the real broadcast address `enet_v4_noaddr`, not
`::1`). Also record the second Windows limit: `255.255.255.255` leaves through one interface only (the best route),
so a PC with VPN, Hyper-V or WSL adapters may announce on the wrong network. Say that the first version accepts this
and that the two-machine run must be on a machine with such an adapter if the owner has one; per-interface
enumeration stays out (it needs platform code).

**[major] F2. lan-beacon.md:101,113 and :140 — payload contradicts the code.** `kProtocolVersion` is a `u8`
(`src/net/include/kr/net/message.hpp:16`) and travels as the ENet connect data (`enet_transport.cpp:73,170`), not a
`u16`. The note also builds state from `LobbyServer::state()`, but `net::LobbyState` (message.hpp:85-97) holds no
Lobby/Loading/Game phase and no connected-player count (only slots), and `LobbyServer` exposes no phase accessor
(lobby_server.hpp:72,103). Fix: change the field to `u8` and reuse `kProtocolVersion` (a test pins that the codec
writes that constant); replace "reads `LobbyState`" with a small `BeaconSnapshot {state, players, maxPlayers,
locked, name, gamePort}` struct in `net` that the caller (`runServe`, `Shell`) fills each tick, and name in section 8
the accessor `LobbyServer` must gain for the phase and player count (a 8.6b task).

**[major] F3. lan-beacon.md:133 — "hidden from its own list" has no mechanism.** A hosting game hears its own beacon
from its own LAN address, which it does not know when the socket is bound to `::`. Matching on "local address and own
port" fails with several NICs and with the v4-mapped form. Fix: add a `u32` random instance id to the payload (drawn
once per announcer from an OS source, not from the sim RNG) and have the Shell pass its own id to the listener to
skip. Do the same for the key in section 7: `(sender address, instance id)` is a better identity than
`(address, game port)` because a restarted server on the same port updates one row instead of racing the expiry, and
it costs 4 bytes. If the owner prefers no id, say how own-beacon is detected; do not leave it open.

**[major] F4. lan-beacon.md:147-148 and :122 — flood and spoofing limits are incomplete.** A global cap of 256 with no
stated overflow rule lets one hostile host (or a buggy loop starting servers) fill the table and hide real servers
for as long as it keeps sending; "drop new" and "evict oldest" both need a stated choice. Fix: add a per-sender-address
cap (for example 8 entries per address; the legitimate case is a few servers per machine) and, on a full table, drop the
datagram and do not evict. Add that the row address always comes from the datagram source (never from the payload),
which the note already implies; state it as a rule so a later field cannot carry an address. Spoofing a source on a
LAN is not defended and is not needed: a fake row can only point at a host that then refuses or fails the handshake.
Say so in one line.

**[major] F5. lan-beacon.md:108-111 — codec rejection rules are too thin.** Add, all pinned by the codec test:
datagram longer than the maximum (the receive buffer must be larger than the largest valid datagram by at least 1
byte, so oversize is detected; ENet returns `-2` for a truncated datagram, enet.h:6627, and that value must be
skipped and the drain continue, not treated as a socket failure); name length byte beyond the remaining bytes;
trailing bytes (reject, so the layout is unambiguous); `players > maxPlayers`; `maxPlayers` of 0 or above
`kMaxLobbySlots`; unknown `state` value; game port 0; name that is not valid UTF-8 or contains control characters
(reject the datagram, since the row renders it). Also state that the listener drains at most N datagrams per poll
(say 64) so a flood cannot stall the frame, and that reading `0` from `enet_socket_receive` means "nothing now"
(it also covers `WSAECONNRESET`, enet.h:6623), `-1` is a failure that closes the listener.

**[minor] F6. lan-beacon.md:162-168 — a Local `ServerRoom` and the protocol filter need one stated mapping.**
`ServerRoom.revision` (map note §2) is the field the filter uses, but the note filters on "protocol version". Fix:
say that the listener drops a mismatching protocol itself (so the page never sees it) and that `revision` is left
empty, or name the mapping. Pin the hide with a listener test (already in section 9) at the listener, not the page.

**[minor] F7. lan-beacon.md:63 — the announcer lifecycle is unpinned for the host case.** The hosted game's
announcer must stop when the lobby is left and when a join (not host) starts; a leaked announcer shows a ghost row for
6 s only, but a leaked socket does not recover. Fix: state RAII ownership (destructor closes the socket), one owner in
the Shell, and a test that destroying the announcer stops datagrams (listener sees expiry).

**[minor] F8. lan-beacon.md:128-131 — Refresh and restart on bind failure.** "Refresh clears and restarts the
listener" will rebind each press; with `REUSEADDR` set on Windows a second process can bind and steal unicast
datagrams, and a failed first bind is retried on each press. Broadcast reaches all binders, so this is harmless here.
Fix: say Refresh clears the set only and keeps the socket open; the socket opens once per page visit, and the retry
on bind failure is on the next visit. This also removes a rebind race from the tests.

**[minor] F9. Speculative generality.** Remove from the note: "fits 12 player names inside one datagram" and "appending
fields behind a length" (lan-beacon.md:109-111) — the details slice is owner-decided and may use a query instead;
the beacon version byte stays, its evolution rules do not. Drop the `flags` bitfield for a single `locked` byte only
if the details slice does not add flags (a decision for the owner; neutral). Remove "a game option later"
(lan-beacon.md:60,171) from the design: it is not part of 8.6. The ban-by-address and scan-nudge remarks are fine as
one-line out-of-scope notes.

**[minor] F10. Slices.** The note has none; the map's 8.6a-f cut needs two corrections. (1) Expiry, dedupe, caps and
the clock belong to the listener class and are tested with it, so 8.6e as a separate slice is not a seam: move them
into the thin path. (2) The config key `beacon` is no longer blocked (8.5 is merged), so it goes with 8.6b.
Recommended cut: **a** codec, socket wrapper, loopback test including the dual-stack case (F1); **b** announcer and
listener classes with an injected clock and datagram source (no real socket in their tests) plus `BeaconSnapshot`;
**c** server: announce in `runServe`, `beacon` key, log lines, the `LobbyServer` accessor from F2; **d** game: the
listener in the Shell feeding `setRooms`, click joins (the first end-to-end path: server announces, list shows,
click joins); **e** hosted game announces (name passed from `HostRequest` into `startHosting`); **f** details and
ping (owner-gated). This gets a thin path at d, not at c as in the map; the extra seam in b makes expiry and flood
tests fast.

**[minor] F11. Firewall and discoverability.** The note recommends a manual line for the firewall prompt. Add that the
list page shows a failed bind as an empty list with no text (as Remake); a one-line log entry is not visible to the
player. Recommend a status text on the page only if the owner asks; no change otherwise.

## Pin with tests (contract: observable behaviour)

Replace section 9 by this list.

- Codec: round trip of every field; each rejection in F5; the written protocol byte equals `kProtocolVersion`.
- Listener, with a fake clock and fake datagram source: dedupe by key; expiry at exactly 6000 ms and reappearance; Refresh
  clears the set but keeps listening; global cap and per-address cap with the stated overflow rule; foreign protocol
  hidden; own instance id skipped; drain limit per poll; `-2` skipped and `-1` closes.
- Announcer: sends at 2 s intervals of the injected clock, carries the snapshot given at send time, silent after
  destruction.
- Socket (loopback, real): an announcer's broadcast datagram reaches a listener on the same machine, through the
  IPv6 socket with `V6ONLY=0`; the sender address arrives as a plain IPv4 text.
- Server: `beacon=false` sends nothing; two server processes on one host appear as two rows.
- Determinism: a match with the announcer on and off gives the same state hash (the announcer reads sim state only
  through the snapshot the caller builds).

## Checked and sound

Module placement (`net` over ENet's socket calls, server links no `platform`, no new dependency, `net` DEPS
unchanged); push model fits several servers per machine; 56790 avoids the ENet UDP port; sim untouched; deviation
#102 matches the note.

## Open points for the owner

1. Instance id in the payload (F3). Recommend yes, `u32`, 4 bytes.
2. Whether the page should say why a list is empty when the bind fails (F11). Recommend no for 8.6.
