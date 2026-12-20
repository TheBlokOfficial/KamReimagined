# ADR-0047: Return to the match after a lost link (stage 8.8)

- **Status:** Accepted
- **Date:** 2026-12-19
- **Decided by:** user (owner, 2026-12-19; every recommendation of the note's section 10 accepted)
- **Design:** [match-reconnect.md](../design/match-reconnect.md) (Remake facts, variants, chosen design, seam with 8.9,
  tests, slices), [deviations.md](../design/deviations.md) #88 and #98

## Context
A player whose connection breaks keeps his game window, but since 8.2 the match ends for him: the host takes a peer
lost by the 30 s ENet timeout out of the turn gate for good and seals `HandLeft`, and the guest leaves to the error
page. [ADR-0041](0041-match-loop-and-multiplayer.md) decision 8 promises that a reconnecting player gets his hand back
while the host has not dropped him, and [ADR-0043](0043-network-session-stage-8-1.md) decision 2 planned a rejoin that
loads a host snapshot. Remake (r16397) reconnects only the same live process, automatically, while the whole match
waits for it. ENet already heals an outage shorter than its peer timeout; reconnect is needed only when ENet declares
the link dead (an outage past the timeout or an address change). A crashed or restarted process is recovered by
[ADR-0048](0048-mp-save-and-lobby-return.md) (MP save and return to the lobby).

## Decision
1. **Scope.** Only the same live game process returns, by itself, into its own slot. It keeps its world and receives
   no state: the host resends the sealed turns it missed and it resends the intents the host never got. No snapshot,
   no catch-up, no late join, no spectators, no host migration. No `sim` change, no save version change, no new
   dependency, no new graphics.
2. **Kept from Remake.** Automatic trigger only, no menu element; 3000 ms pause before each attempt and 8000 ms per
   attempt; unlimited attempts, Quit as the exit; the returner's overlay shows 611 without countdown or Drop, Quit
   confirmed with 612; the whole match stalls; the host's Drop after 15 s; a drop is final for the match (756 + 757 on
   a later attempt); no password on return.
3. **Slot states (variant G1).** A human slot of a running match is Connected, Away or Left, read through
   `Host::slotState(hand)`. A link lost by `TimedOut` makes the slot Away: it stays in the turn gate and counts as a
   human (pause, speed, D), gets no turns, and the match waits for it as for a slow peer. A deliberate leave (`Closed`)
   or the host's Drop makes it Left; `HandLeft` is sealed only on entering Left, never on Away. The room owner passes
   to the next Connected human when the owner goes Away or Left and does not come back with him.
4. **Filling the gap (variant T1).** `Host` keeps a ring of sealed turns at or above the lowest `ticksDone` of the
   paced, not Left peers, at most `2 * kMaxInputDelay + 1 = 65` turns. A returner names its next turn key; the host
   resends the ring from it, raises the slot's `ticksDone` to that key, and answers with the highest intent number it
   received from the slot. The returner resends its in-flight intents above that number, or all of them when the host
   got none (`kNoSeq`), before any new intent.
5. **Identity (variant I1).** `JoinAccepted` carries a random nonzero 64-bit rejoin key, drawn from OS entropy by the
   room's injected key source, distinct per joiner, sent in no other message and kept only in memory. A `Rejoin` with
   a valid key is accepted at once and closes a still-living old link (deviation P3 of the note). The key stops other
   players and anyone who knows a nickname; it is not protection against an on-path attacker on the LAN while traffic
   is unencrypted.
6. **Protocol 12.** `JoinAccepted` gains `rejoinKey`; new messages `Rejoin`, `RejoinAccepted`, `RejoinRefused`
   (`Dropped`, `Unknown`, `NotInMatch`), `PeerStatus` (`Lost`, `Returned`, `Left`, with the owner's hand after the
   change) and `DropRequest` (room owner to dedicated server). Fields and meaning are in the note, section 5. The
   whole wire change ships in one slice.
7. **Guest link timeout.** The guest sets both ENet timeout bounds of its link to the host to 10000 ms from
   `MatchBegin` and again after every accepted `Rejoin`, for the match only; in the lobby and on the host side the
   link keeps 30 s, which the host's Drop window needs. An outage shorter than the timeout heals with no reconnect
   line (deviation P2).
8. **Notices (deviation P1).** Remake's chat lines 739 ("lost connection") and 741 ("has reconnected") become rows
   of the existing notice list, driven by `PeerStatus` from the wire, never by the sim; line 754 per attempt is not
   shown; the refusal 756 + 757 shows once on the overlay. Every player notice of stages 8.8 and 8.9 goes through one
   notice sink in `game`, so the in-match chat of stage 8.10 turns them into chat lines by changing that sink only.
9. **Dedicated server.** No automatic drop: the room owner (a guest) gets Drop after 15 s of wait through
   `DropRequest`, which the server accepts only from the current owner and only for a hand waited on for at least
   15 s. When every human is Away, the server keeps the match 60 s, then ends it as deserted (deviation P4).
10. **Stall until Drop (P5).** A dead link stalls the match until the player returns or is dropped, as in Remake;
    this replaces the 30 s release the game has had since 8.2.
11. **Changes to accepted ADRs.** [ADR-0044](0044-match-outcome-only-from-sim.md) decision 2: a peer lost by the
    transport timeout makes its slot Away (it stays in the turn gate) instead of leaving; a dropped peer still leaves
    the gate and is not defeated, and "has quit" moves from link loss to Drop. ADR-0043 decision 2: no snapshot
    rejoin. ADR-0041 decision 8 is kept; this ADR is how it is done.

## Alternatives considered
- **T2, a per-match turn log on the host.** Allows a return after the match went on, but the dedicated server keeps
  no log, it grows with the match, and the return after a drop it enables contradicts Remake's final drop.
- **T3, Remake's mesh (each peer resends its own commands).** Our peers never exchange turns; it needs a second
  command path beside the star.
- **I2, name and slot as identity (Remake).** Anyone who knows the nickname takes the hand.
- **G2, the match runs on without the away player (Factorio, 0 A.D.).** The returner must catch up over a growing
  gap, his hand idles in a running match, and the stall Remake shows is gone.
- **Refuse a returner while his old link still looks alive (Remake).** Only delays the return by the host's 30 s
  timeout; the key already proves the owner.
- **Keep the server's automatic drop after 15 s.** A return to a server match would be possible only within those
  15 s, before the dead link is even noticed.
- **10 s timeout on the whole guest link.** A host whose loop stalls over 10 s in the lobby (dragging its window on
  Windows) would drop its guests and abort a start.

## Consequences
- A player can return after any outage while he is not dropped; everyone waits on the existing overlay meanwhile.
  An outage under 10 s heals silently.
- The others see "lost connection" before "has reconnected" also when the host had not yet noticed the loss.
- Nothing reconnect-related is saved: not the ring, the Away state, the key table, the last intent number or the
  resync copies; the rejoin key dies with the room member.
- The returner's world equals the host's but not an uncut run's, since resent intents are sealed at later keys.
- Documents to align: [multiplayer.md](../design/multiplayer.md) "Reconnect" and
  [network-session.md](../design/network-session.md) (a disconnected peer cannot come back; the rejoin snapshot)
  state the old rule; [deviations.md](../design/deviations.md) needs entries for P1-P4 and #98's "limit 30 s, leaves
  the turn gate" rewritten; the comment on `kPeerTimeoutMinimumMs` is rewritten by the guest-return slice.
- The 8.9 seam (vote electorate, save at the host's tick, refusal after a return to the lobby, overlay buttons) is
  fixed in the note's section 6 and [ADR-0048](0048-mp-save-and-lobby-return.md).
- Work: slices 8.8a1, 8.8a2, 8.8b, 8.8c, 8.8d, specified in the note's section 9; queue in
  [status.md](../status.md).
