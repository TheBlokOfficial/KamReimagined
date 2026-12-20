# ADR-0043: Network session, stage 8.1 (changes ADR-0041)

- **Status:** Accepted
- **Changed by:** [ADR-0047](0047-match-reconnect.md)
- **Date:** 2026-12-14
- **Decided by:** owner, 2026-12-14
- **Design:** [network-session.md](../design/network-session.md) (sections 1-9; review in
  [network-session-review.md](../design/reviews/network-session-review.md))

## Context
[ADR-0041](0041-match-loop-and-multiplayer.md) fixed the host, the lockstep model and the module split. The stage 8.1
design (lobby over the network, join, start, pacing) found points where 0041 and its design note
[multiplayer.md](../design/multiplayer.md) are wrong or silent: every peer assembling the match itself, the reconnect
path, catch-up, the transport and the choice of library. This ADR records them; 0041 keeps its text and points here.

## Decision
1. **Start snapshot (replaces collision 8 of multiplayer.md).** The host assembles the match once and packs the tick-0
   snapshot. The host and every peer load it with one function from one byte string, which is also the replay's start.
   The snapshot carries the tick-0 state hash. The rules fingerprint is the only rules guard; the map hash is a ready
   condition, and peers still need the map files for the look and texts. Peers do not call `assembleMatch`.
2. **Reconnect.** A rejoining peer loads the host's snapshot of key k into `makeRulesWorld`, without `assembleMatch`. A
   stall drops time, so the 0.5 s catch-up cap of multiplayer.md collision 4 does not apply to it: the 8.8 rejoin gets
   its own catch-up.
3. **Transport.** Peer events and RTT are part of `Transport`. `send` lanes are two reliable ENet channels, one message
   per packet. In network wiring one router per process is the only reader of an endpoint; a networked `GameSession`
   reads only its own loopback (`Host::poll(endpoint)`). Servicing is single-threaded; there is no network thread in 8.1.
4. **Join.** The protocol version is checked at the ENet connect, and a refusal names both versions. `LobbyJoin` carries
   the build label, the fingerprint and the password; the password flow is Remake's (`PasswordRequired` keeps the peer
   pending); final refusals use Remake's texts. Equal labels join in development; player builds refuse dirty or unknown
   labels. Kick and ban disconnect with Remake's texts; a ban holds a `PeerId` and does not survive a reconnect until
   8.5/8.6.
5. **Start.** Messages `MatchStart` (owner, names, `startId`), `MatchSnapshot` (`startId`), `MatchLoaded`, `MatchBegin`.
   Peers still pending at Start are disconnected with `GameInProgress`. `StartFailed` or a lost slot peer aborts with
   `StartAborted` (remove, then reopen). At `MatchBegin` the remote peers are handed to `Host`; the owner is registered
   once, by its own session.
6. **Pacing.** `TickDone` is sent every tick. The host runs only while every remote human has reported
   `tickCount - D`. A lost peer leaves the pacing set and its hand idles until 8.2. A stall drops time.
7. **Input delay D.** Remake's formula, applied once at Start to the lobby's RTT samples, fixed for the match; 2 with one
   human; adaptive in 8.4. `MatchStart` carries D and the lobby's speed; the match's `Host` is built with that D and set
   to that speed (`Host::setSpeed`).
8. **Library and bounds.** ENet alone, `zpl-c` v2.7.3 at `0f2cd89ece8d2c626d5aaef3a748ea888de388d8`. Compression lives
   in `data`, the snapshot in `content`, start, routing and pacing in `host`. The snapshot is one deflated message;
   packets are capped at 16 MB, inflate at 64 MB, no own chunking. The 8.8 rejoin snapshot inherits these bounds.
9. **Remote command lag.** A remote player's commands lag about one RTT more than the host player's (Remake: equal for
   all; network-session.md section 11, question 1). Accepted for 8.1 as deviation
   [#96](../design/deviations.md#d96) and equalised in 8.4.
10. **Packaging.** `tools/package.ps1` refuses a dirty tree (tracked files, as the build label counts them) and an
    `unknown` label, so player packages never carry a dirty or unknown label.

## Alternatives considered
- Each peer assembles the match from `MatchStart` (0041 and multiplayer.md): a second code path for the start state and
  a world that may differ from the host's; the shared snapshot removes both and doubles as the replay start.
- A network thread, or own chunking of the snapshot: more state to keep deterministic for no gain at these sizes.

## Consequences
- multiplayer.md collision 8, the Start and Reconnect sections now follow this ADR; collision 4 is wrong for rejoin.
- The slices of network-session.md section 10 implement it; `overview.md` and Design's Lobby section follow after them.
- The new dependency (ENet via the pinned fork) was consented to by the owner for 8.1a; the brief of that slice restates it.
