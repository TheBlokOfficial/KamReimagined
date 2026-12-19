# ADR-0045: LAN server discovery by a push beacon

- **Status:** Accepted
- **Changed by:** [ADR-0046](0046-lan-details.md)
- **Date:** 2026-12-18
- **Decided by:** user (owner, 2026-12-18)
- **Design:** [lan-beacon.md](../design/lan-beacon.md), [deviations.md](../design/deviations.md#d102) #102,
  [ADR-0041](0041-match-loop-and-multiplayer.md)

## Context
The server list page (stage 7.1b) models Remake's list and joins a selected row, but nothing feeds it. Remake finds
servers by request/response: every announcer listens on UDP 56789, the game broadcasts a scan and each announcer answers
by unicast, then the game queries every server over TCP for state and players. Our design runs one match per process, so
several dedicated servers or hosted games on one machine are normal, and a shared listening port would fail for all but
the first.

## Decision
1. **Push beacon.** The dedicated server and a locally hosted game broadcast a small UDP datagram about every 2 s to the
   fixed port 56790. The game listens only while the list page is open. Announcers only send, so any number can run on
   one machine.
2. **Expiry by silence.** A row disappears after 6 s without a beacon. Refresh clears the set and keeps the socket open.
3. **Payload.** A versioned fixed-layout datagram of at most 81 B: magic, beacon version, protocol version
   (`kProtocolVersion`), a random `u32` instance id, game port, state, players, max players, flags, name. One codec in
   `net` builds and parses it and rejects every malformed form. A row's address is the datagram's source, never a field.
4. **Identity.** A row is keyed by (sender address, instance id). The same key also lets the game skip its own beacon.
5. **Foreign protocol hidden.** The listener drops a beacon of another protocol version, since such a row cannot join.
6. **Sockets.** ENet's own socket calls inside `net`, with `V6ONLY` cleared explicitly on the dual-stack socket; no
   platform code, no new dependency, `sim` untouched, nothing in a hash, a command or a save.
7. **Opt-out.** `beacon=true` in `server.properties`, on by default. A hosted game always announces.
8. **Limits.** At most 256 entries and 8 per sender address; a full table drops new datagrams and evicts nothing; at
   most 64 datagrams drained per poll.
9. **Failure.** A failed bind is logged only; the page shows an empty list, as Remake does.

Details (listener rules, socket calls, tests, order of work) are in the design note.

## Alternatives considered
- **Remake's scan and response (request/response broadcast).** Same behaviour and the list fills at once, but each
  announcer needs a listening socket on the shared port, so a second server or hosted game on a machine cannot bind; it
  has no expiry model and needs a per-server query for state. Rejected; it stays the runner-up, and a scan datagram that
  makes announcers send at once can be added later without changing the payload.
- **Multicast, or answering scans through ENet's intercept hook on the game port.** Multicast needs IGMP and some Wi-Fi
  and virtual adapters drop it; a scan sent to the game port must know a port that differs per host. Rejected.
- **Key on (address, game port).** Costs no payload bytes, but a server restarted on the same port races the expiry, and
  the listener has no reliable way to recognise its own beacon with several adapters and v4-mapped addresses. Rejected
  for the 4-byte instance id.
- **Status text on the page for a failed bind.** Helps a player behind a firewall, but is a UI addition beyond Remake;
  not needed for 8.6. Rejected for now.
- **Show a foreign protocol greyed out.** Needs a UI state that does not exist. Rejected.

## Consequences
- The list fills over about 2 s instead of at once, and each announcer costs about 100 B per 2 s.
- On Windows `255.255.255.255` leaves through one interface only, so a PC with a VPN, Hyper-V or WSL adapter may announce
  on the wrong network; accepted for the first version. Per-interface enumeration would need platform code.
- An empty list gives no reason when the port is blocked; the manual gets a firewall line.
- Forged source addresses on a LAN are not defended; a fake row only points at a host that fails the handshake.
- `LobbyServer` gains an accessor for the phase and the player count, and `HostRequest` carries the game name into
  `Shell::startHosting`.
