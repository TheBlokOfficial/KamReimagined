# Selected LAN server details

## What stays fixed?

[ADR-0046](../decisions/0046-lan-details.md) selects variant B. Discovery follows
[ADR-0045](../decisions/0045-lan-beacon.md), and the details query uses the beacon's source endpoint.
Joining uses the advertised game port.

**Observable** (r16397). Selection shows the map and players, the list carries ping, and Join is a separate action.
**Internal** (r16397). The reference queries every discovered server through a temporary TCP client
(`KM_NetServerPoller.pas:380–393`, `KM_GUIMenuMultiplayer.pas:513–561,691–717`).

## Which approaches fit?

Existing research records a query with unicast replies in Quake 2/3 and Source and broadcast queries in Unreal's
LAN sessions ([lan-beacon.md](lan-beacon.md#3-variants)). The useful precedent here is
the separate query. The project already selected its own versioned discovery datagrams over the ENet socket API
([network research](../research/tech-stack/multiplayer-networking.md), [ADR-0045](../decisions/0045-lan-beacon.md)).

| Variant | Benefit | Cost |
|---|---|---|
| A. Short ENet connection to the game port | Uses a port already open for joins and a reliable channel. | Needs a separate handshake path ahead of the version check and peer registration. Browsing competes with joining for pending peers, including during loading and play. |
| B. Unicast to the broadcast's source endpoint | Uses the existing per-instance socket and a single round trip. No peer, shared reply port or game traffic. | Retain the source port on receive. Firewalls may drop inbound unicast to that port even when discovery works. |
| C. Put details in each beacon | No request for the roster. | Publishes names to every listener, exceeds the current payload budget and still needs another exchange for ping. |

**Variant B selected.** The deciding factor is isolation from the game connection pool
(`src/net/src/enet_transport.cpp:66–85,170`, `src/server/src/lobby_server.cpp:19–20,99`,
`src/game/src/shell.cpp:833–848`). The details responder reads the announcer socket after the first successful
broadcast. The discovery port is bound only by the browser.

## How should the query work?

### Endpoints and lifetime

* **Host.** Keep the announcer's non-blocking dual-stack socket. Its first broadcast establishes an ephemeral source
  port (`src/net/src/beacon_socket.cpp:17–43`). In `net`, poll that socket on each update, outside the two-second
  send gate (`src/net/src/beacon.cpp:33–43`). Enable broadcast only for the broadcast send. Fail closed for unicast
  if broadcast permission cannot be cleared. Accept only numeric unicast sources with nonzero ports. Reply directly
  to the observed source. Never take a destination from packet contents. Drain at most eight requests per update and
  answer at most 32 per second per announcer. Discard excess work without a queue or per-client state.
* **Owners.** Both `runServe` and the hosting Shell supply the same public projection of the current lobby while
  announcing in Lobby, Loading and Game. Exclude the hosted developer stand-in from the roster and beacon count.
  Read the current roster on demand, including in a full room. Both responders check the current
  `LobbyState::locked` before copying details, and both announcements derive the advertised flag from that state.
  The announcer's opt-out and lifetime govern replies. The exchange stays outside the router, lobby commands,
  simulation, saves and hashes. The game and server use their existing announcer callbacks.
* **Discovery.** Preserve the UDP source port now discarded by `receive` (`src/net/src/beacon_socket.cpp:46–63`).
  Retain it beside the key in `BeaconEntry`. It belongs to the query endpoint alone. A changed source port must be
  recorded even when the advertised snapshot is identical (`src/net/src/beacon.cpp:85–98`).
* **Browser.** While the page is open, expose the selected key by value through `menu`. Resolve it against live entries
  after expiry processing. Use a separate non-blocking ephemeral client socket without broadcast or address reuse.
  Send once on selection and every two seconds while selected, with one request outstanding, a one-second timeout
  and a global minimum gap of 250 ms across selection changes. Use the caller's monotonic clock. Ignore all replies
  except a valid one matching address, source port, instance, game port and fresh request nonce before its deadline.
  Limit the client drain to eight datagrams per update. Ping is elapsed request-to-reply time in milliseconds.
* **Presentation.** Poll selection and replies even when `BeaconListener::poll` reports no change
  (`src/game/src/shell.cpp:697–729`). Overlay the result only on that row every time the list is rebuilt. Clear the
  result on timeout or socket failure. Cancel and clear on a new selection, lock change, either port changing, expiry, Refresh,
  Join or page exit. Detect expiry even when the same key returns in the same listener poll, using the previous
  last-heard time or the listener's removal result. Only the beacon creates or renews rows.
  Leave the selected row's ping cell blank while its measurement is unknown and show a measured zero as zero.
  Use the existing panel for available details, including a known map with zero players. A blocked query or an
  older host leaves discovery and Join usable.

### Wire format

Use little-endian fields and a separate details version. Keep both game and beacon versions unchanged.

| Packet | Fields in order |
|---|---|
| Common header, 20 B | `KRDQ` for request or `KRDR` for reply, details version u8 (1), game protocol u8, instance u32, game port u16, nonce u64 |
| Request, exactly 1200 B | Header followed by 1180 zero bytes |
| Reply, at most 1142 B | Echo the header values with reply magic, map name (u8 byte count, up to 255 bytes), speed step u8, human count u8, one record per human in slot order |
| Human, at most 72 B | Display name (u8 byte count, up to 64 bytes), team u8, colour index u8, host boolean u8, language flag u32 |

One valid request for this instance and game port permits one smaller reply. Never answer a reply. This bounds
reflection by packet count and bytes. A fresh nonce from outside the simulation correlates a reply with its request.
LAN peers remain unauthenticated. Unlocked rooms expose their display fields to anyone who can reach the endpoint
and knows the instance id. For a password-protected room return only ping (empty map, speed step zero, no players).
Discard any details on a locked row. A reachable endpoint can answer beyond the local subnet.
Never serialize the lobby object, passwords, peer ids, addresses, hashes, filesystem paths, chat or download state.

Use `LobbyState.mapKey` as the display name like `lobbyPlayers`, the single speed for both speeds, and
`slot.peer == state.owner` for the host bit. Resolve colours locally and accept a flag only if known to the local
language table, otherwise use zero. Leave unsupported fields at their model defaults
(`src/game/src/lobby_session.cpp:128–163`, `src/menu/src/menu.cpp:50`). The normal name edit allows 16 characters
(`src/menu/src/server_list_page.cpp:305`, `src/menu/include/kr/menu/player_name.hpp:12`). For longer valid wire
names, cap the public projection at a UTF-8 boundary. Project an empty label for any source field with invalid UTF-8
or controls. When converting a valid reply to `GameInfo`, replace pipes with spaces and neutralize the opening
bracket of recognized colour and reset tags in names and map labels so the existing widgets draw single-line plain text.

Reject wrong magic, versions, padding, truncation, oversize, trailing bytes, invalid UTF-8, controls, bad booleans,
multiple hosts and out-of-range fields. Use a 1201-byte receive buffer to detect oversize. Reuse the beacon text
checks and lobby limits (12 humans, teams 0–6, colours 0–26, speed 0–15,
`src/net/src/beacon_codec.cpp:12–45`, `src/net/include/kr/net/message.hpp:39–52,64–97`).

## What should tests pin?

* Round-trip maximum, locked and empty public projections, exact request padding and length, rejection cases above,
  no larger or second reply and no replies while disabled. A password change between beacons affects the next reply
  immediately and the next beacon advertises the lock. A malformed source name beside a valid one produces an
  empty label while preserving the valid name and ping. Check literal rendering of pipes and tag syntax.
* Fake clock and datagrams for selection changes, delayed and duplicate packets, endpoint changes, request rate,
  measured round-trip time, timeout, unchanged beacons and cancellation. Expire an in-flight reply when an identical
  beacon returns exactly 6000 ms after the previous announcement. A reply alone cannot sustain a row.
* Real Windows loopback with two announcers on one address. Use the actual broadcast source. Query only the selected
  source port, verify roster and team order, the independent Join address and unchanged game peer count, then verify
  the next broadcast still works. Two-machine testing covers firewall reachability.
