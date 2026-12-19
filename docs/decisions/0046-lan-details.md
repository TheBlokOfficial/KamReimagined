# ADR-0046: Query details and measure ping for the selected LAN server

- **Status:** Accepted
- **Date:** 2026-12-19
- **Decided by:** orchestrator (delegated transport choice)
- **Design:** [lan-details.md](../design/lan-details.md), [deviation #102](../design/deviations.md#d102)

## Context

[ADR-0045](0045-lan-beacon.md) discovers LAN servers and supplies the list's name, state and player count.
The existing server browser also has a ping column and a details panel for the map and players. A real ping
requires timing an exchange. Browsing must preserve game connection capacity and the independent Join action.

## Decision

- The browser sends a versioned UDP query to the observed source endpoint of the selected row's beacon.
  The announcer may now receive these queries on its ephemeral socket. Discovery still uses passive
  broadcasts, with no shared bind for announcers. Join still uses the advertised game port.
- Only the selected row is probed. A valid matching reply supplies the measured round-trip time in
  milliseconds. The ping cell is blank until a measurement is available.
- The dedicated and locally hosted responders publish bounded, sanitized display data. Both use the current
  lobby lock state and return ping only while locked, including between beacon broadcasts.
- The existing panel displays available map and player details. A known map can appear with an empty roster.
  The exchange uses raw datagrams through the existing socket API and allocates no ENet peer.

## Alternatives considered

- A short ENet connection would share the game port, and would consume peer capacity and require a separate
  connection path.
- Broadcasting details would expose names to every listener, exceed the current beacon budget and still
  require an exchange for a real ping.

## Consequences

- The query uses a separate wire format. Discovery, game and save formats keep their versions.
- Timeouts, older announcers and firewalls can leave a row without details while it remains available to join.
- A reachable unlocked host exposes the public display projection to callers that know its query endpoint
  and instance ID. The response is limited in size and rate. Details replies cannot extend a row's lifetime.
