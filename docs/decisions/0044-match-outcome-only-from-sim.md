# ADR-0044: A match outcome comes only from the sim and from the player's own command

- **Status:** Accepted
- **Changed by:** [ADR-0047](0047-match-reconnect.md)
- **Date:** 2026-12-17
- **Decided by:** user (owner, 2026-12-17)
- **Design:** [multiplayer.md](../design/multiplayer.md) (end of match), [deviations.md](../design/deviations.md) #98

## Context
Stage 8.2a made the host defeat a hand whose peer was lost: `DefeatHand{target}` (command index 34, host-only, hand
`kNoHand`) set the outcome Lost. Remake does the same (`gicGamePlayerDefeat` on a disconnect). The transport timeout
(20 s) then decides a match outcome: a flaky connection, a host drop or a closed window costs the player his hand for
good, and the network layer, which knows nothing about the game, ends a player's match.

## Decision
1. **The network never decides an outcome.** An outcome (Won, Lost) comes only from the sim (mission goals) or from an
   explicit command of the player's own hand.
2. **A peer that leaves is not defeated.** A peer lost by the transport timeout (20 s, kept as automatic removal from the
   turn gate) or dropped by the host leaves the turn gate and the match goes on. Its hand stays in the world without
   orders, with its outcome unchanged (Playing). Every machine shows "<name> has quit" (Remake text 740); never "and is
   defeated".
3. **Departure goes through the turns.** The host submits `HandLeft{hand}` (the renamed `DefeatHand`, index 34 kept, same
   `u8` payload, host-only, hand `kNoHand`). The sim only emits the "has quit" event for it, so the line lands on the same
   tick on every machine, with no new wire message and no hash change.
4. **Surrender is a command of the player's own hand.** `Surrender{}` is appended at command index 35, carries no fields,
   and the host stamps the hand from the connection, so a peer cannot surrender another hand. It sets Playing to Lost and
   emits the "was defeated!" event; a hand already Won or Lost keeps its outcome.
5. **Quit in multiplayer sends `Surrender`, then leaves.** The intent reaches the host before the disconnect (the
   transport closes after everything queued is delivered; the host handles entries in arrival order), so both end up in
   one turn: the hand is defeated, then reported as quit. This also opens a future in-UI Surrender button without a
   protocol change.
6. **Lost peers do not count as humans.** `Host::humanCount` skips a lost peer, so the pause and speed gates open for the
   last remaining human (before, the defeat did it).
7. **Versions.** Save version 92 to 93 (a new command alternative); the wire protocol goes up by one in the implementing
   slice (a new index inside `Intent` and `TurnBundle`, and a changed meaning of index 34).

## Alternatives considered
- **Remake's rule: defeat on disconnect.** Simple and already built, but the network decides an outcome: a lost
  connection ends the player's match, and a hand the player may rejoin (reconnect, 8.8) would be gone. Rejected.
- **Raise the timeout to 30 s and keep the defeat.** Only moves the cliff: a longer stall still ends the match for a
  player who could have come back, and a longer wait stalls everyone else. Rejected.
- **Wire message announcing the departure.** It would land at a different tick on different machines or need a
  synchronisation point; `HandLeft` through the turns needs neither. Rejected.
- **This decision** removes the network from outcomes; it costs the consequences below.

## Consequences
- After a surrender the log shows "X was defeated!" then "X has quit": both are true and both use existing texts (606,
  740).
- A left hand never loses by itself. A goal that needs it defeated ends only by destroying it or by its player
  quitting (surrender). A later rule, such as an idle hand surrendering on a timer inside the sim, is a separate
  decision.
- Text 989 ("has quit and is defeated") is no longer used; `HandDropped` loses its `defeated` flag.
- Scenario vocabulary gains the hand order `surrender`; the order `defeatHand` becomes `handLeft`
  ([ADR-0017](0017-scenario-expectations.md)).
- Replaces the disconnect rule of stage 8.2a; the recon notes `8.2-slices.md` and `8.2-defeat-hand-map.md` (removed
  at the close of phase 8, kept in git history) described the old rule and are historical. [ADR-0041](0041-match-loop-and-multiplayer.md)
  gets a "Changed by" line.
- Work: slice R1 (sim, host, codec, scenarios), slice R2 (Quit sends `Surrender`), then 8.2d2 (host Drop button).
