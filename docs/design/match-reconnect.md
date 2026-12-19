# Return to the match (phase 8, stage 8.8)

Design note for automatic reconnect of a live game process to a running match, the owner's variant A (19.12). Inputs:
[match-reconnect.md](../research/kam-remake/match-reconnect.md) (Remake, "R" below),
[reconnect.md](../research/tech-stack/reconnect.md) (engines), the gap map
[8.8-reconnect-gap.md](../recon/phase8-recon/8.8-reconnect-gap.md) (written for a snapshot rejoin; only its identity,
slot-hold, overlay and catch-up parts apply), [multiplayer.md](multiplayer.md), [network-session.md](network-session.md),
[ADR-0041](../decisions/0041-match-loop-and-multiplayer.md) and [ADR-0044](../decisions/0044-match-outcome-only-from-sim.md).
Code cited at main `0baf4bb9`.

## 1. Goal and scope

A player whose connection breaks for a while keeps his game window, sees that the game tries to reconnect, and returns
to his own hand when the network comes back, while the others wait on the existing waiting overlay. The client keeps
its world and never transfers state: it only receives the turns it missed and resends the intents the host never got.
Out of scope: a crashed or restarted process (recovered by the 8.9 return to lobby and MP save,
[mp-save-lobby.md](mp-save-lobby.md), in progress), late join, spectators, host migration (ADR-0041 decision 9).

## 2. What Remake does (r16397) and what we keep

Observable facts, all from R:

| Fact | Value | R section |
|---|---|---|
| Trigger | automatic, on loss of the link during the game; no menu entry, no rejoin of a new process (742 "Cannot join while the game is in progress") | 1 |
| Attempts | pause 3 s, then a join with 8 s timeout (751 "Query timed out"), repeated without limit until accepted, refused or Quit | 2, 5 |
| Reconnecting player sees | the waiting overlay with 611 "The connection to the server was lost. Attempting to reconnect...", no countdown, no Drop, Quit with 612; chat line 754 per attempt; chat input blocked | 4 |
| Others see | 739 "%s lost connection"; the match stalls for everyone; overlay "Waiting for players:" 577 + names after `max(10, speed)` missed ticks; host-only Drop 607 after 15 s (608 countdown, 609, confirm 613) | 3 |
| Return | 741 "%s has reconnected"; the overlay closes on the first tick that has all commands; no "synchronising" screen, no fast-forward | 2 |
| Who may return | the same process, by nickname, into its own slot, while the host has not dropped it; no password | 2 |
| Slot | held without limit until the host drops it; drop is final | 3 |
| Dropped player tries | 756 + 757 "Reconnection failed: The host decided to continue playing without you :(" | 5 |
| Hosted server dies with its host | clients retry forever and cannot succeed (760) | 5 |

Kept unchanged: automatic trigger only, the 3 s pause and the 8 s attempt timeout, unlimited attempts with Quit as the
exit, the reconnecting player's overlay text 611 without countdown or Drop, the stall of the whole match, the 15 s
Drop rule, the final drop, no password on return, no new menu element. Already different and decided: a dropped or
lost player is not defeated (ADR-0044, deviation #98), and he regains his hand while the host has not dropped him
(deviation #88).

## 3. Our transport changes the picture

ENet keeps a connection alive through silence up to the peer timeout, 30 s
(`src/net/include/kr/net/enet_transport.hpp:19-34`), and retransmits everything reliable. So an outage under 30 s
already heals without reconnect, observably as Remake's reconnect (stall, overlay, resume) but without the lines.
Reconnect is needed when ENet declares the link dead: an outage over the timeout, or an address change (Wi-Fi to
another network, VPN, NAT rebinding), after which ENet cannot resume the old session. Today both sides then end the
player's match: the host calls `Host::peerLost`, which seals `HandLeft` and takes the peer out of the gate for good
(`src/host/src/host.cpp:180-192`, router `src/host/src/peer_router.cpp:235-259`), and the guest leaves to the error
page (`src/game/src/shell.cpp:1006-1019`).

Our topology is a star: the host (game process or dedicated server) seals every turn and sends it to each peer
(`host.cpp:219-242`); peers never exchange commands. Remake's "every peer resends its own commands" therefore maps
to: the host resends the sealed turns, the returner resends its unconfirmed intents.

## 4. Variants for the open choices

All variants: no `sim` change, no state transfer, no new dependency, no new graphics.

**Filling the gap in turns.**

| Variant | How | For | Against |
|---|---|---|---|
| **T1. Bounded ring of sealed turns in `Host`** | `Host` keeps each sealed turn (with its client sequence numbers) while some held peer may still lack it; the returner sends its inbox's next key, the host resends every kept turn from that key | Bound by the gate: the host runs tick t only when every paced peer reported t - D (`host.cpp:146-154`), so a held peer lacks at most about 2D turns (D at most 32); same code in the game host and the server; acks are rebuilt per peer | One more container in `Host`, pruned by the lowest report |
| T2. Per-match turn log on the host | The host keeps every turn since tick 0 and resends from any key | Would also allow a return after the match went on (a catch-up rejoin) | The dedicated server keeps no log (`src/server/src/server_match.cpp:178`); grows with the match; catch-up needs an uncapped loop; the "return after the drop" it enables contradicts Remake's final drop |
| T3. Remake mesh: each peer resends its own commands | Peers keep their own command streams and resend to the returner | Remake's model | Our peers never send turns to each other; it would need a second command path beside the star |

Engines: 0 A.D. keeps every command per turn on the server (`m_SavedCommands`) and Factorio queues the inputs made
during a join, both because their joiner arrives with an old snapshot while the match runs on; Spring replays the whole
log. With a match that waits for the returner, none of them needs more than the last few turns. **Recommended: T1.**

**Proving identity.**

| Variant | How | For | Against |
|---|---|---|---|
| **I1. Secret key issued at join** | `JoinAccepted` (sent to the joiner alone) carries a random 64-bit key, kept in memory by both; `Rejoin` presents it | A stranger cannot take a slot; no name collisions; nothing on disk, since a restarted process is out of scope | One field and a protocol bump |
| I2. Name + slot | `Rejoin` names the nickname and the slot | Remake's rule (R section 2 step 4) | Anyone who knows the name takes the hand; 0 A.D.'s known weakness (engines note, takeaway 4) |

**Recommended: I1.** The key comes from an OS entropy source injected into the router (never the sim RNG), so tests
pass a fixed source.

**The returning link while the old one still looks alive.** Remake refuses silently while the slot is still marked
connected and the client retries (R section 2 step 4). We accept a valid key at once and close the old link: the key
proves the owner, and waiting for the host's 30 s timeout would only delay the return. Not visible beyond a faster
return.

**The gate and D while away (Remake's stall vs Factorio's run-on).**

| Variant | How | For | Against |
|---|---|---|---|
| **G1. Away peer stays paced** | The match waits for an away peer exactly as for a slow one, until he returns or is dropped | Remake's observable stall; keeps T1 bounded; nothing to catch up | Everyone waits, as in Remake |
| G2. Away peer unpaced, match runs on | Factorio, 0 A.D. | Others keep playing | The returner must catch up over a growing gap (T2 plus an uncapped loop); his hand idles in a running match; a visible change from Remake |

**Recommended: G1.** D needs nothing new: the host does not tick while it waits, so the 40-tick re-evaluation does
not run, and the returner's RTT samples start afresh with the first 2 s skipped, as after a connect
(network-session.md section 5).

**When the client starts reconnecting.** Remake reacts to a socket error. Our guest learns of a dead link only from
ENet's timeout, 30 s on every connected peer. Recommended: the guest's link to its host gets a 10 s timeout (the
host side keeps 30 s, which it needs for the Drop window); a false alarm costs one reconnect, which the host accepts
at once (above). Owner question 3.

## 5. Chosen design (recommended)

**States of a slot in a running match** (per human slot handed to `Host` at `MatchBegin`):

| State | Gate (`mayRun`) | Turns sent | Counts as human (pause, speed, D) | Overlay names | Entered by | Left by |
|---|---|---|---|---|---|---|
| Connected | waits for its `TickDone` | yes | yes | when behind | `MatchBegin`, accepted `Rejoin` | link lost with reason TimedOut (Away); Closed (Left); Drop (Left) |
| Away | waits (G1) | no; kept in the ring | yes | always | link lost with TimedOut | accepted `Rejoin` (Connected); Drop (Left) |
| Left | no | no | no | no | Drop, deliberate leave (Closed), match end | never |

Left is today's `lost`: `HandLeft` is sealed only on entering Left, so an Away hand never shows "has quit".
Deliberate Quit stays as built (ADR-0044: `Surrender`, then a Closed disconnect). The ring keeps every sealed turn with
key at or above the lowest `ticksDone` of the Connected and Away peers; the host-from-game's own player and the
stand-in are not paced and do not hold it.

**Protocol** (`kProtocolVersion` 11 to 12, `src/net/include/kr/net/message.hpp:16`; new alternatives appended after
`GameSpeed`, `:295-298`):

| Message | Direction | Fields | Meaning |
|---|---|---|---|
| `JoinAccepted` (changed) | host to joiner | + `rejoinKey` u64 | the joiner's secret for this room; nonzero |
| `Rejoin` | returner to host | `rejoinKey` u64, `nextKey` u64 | first message on the new link; `nextKey` = its `TurnInbox::nextKey()` |
| `RejoinAccepted` | host to returner | `peer` u32, `lastIntentSeq` u32 | the new peer id; the highest `clientSeq` the host received from this slot (`kNoSeq`: none) |
| `RejoinRefused` | host to returner | `reason` u8: `Dropped`, `Unknown`, `NotInMatch` | then the host closes the link |
| `PeerStatus` | host to all Connected | `hand` u8, `status` u8: `Lost`, `Returned` | drives the 739 and 741 notices |

**Host side sequence.** (1) ENet reports `Disconnected{TimedOut}` for a handed-over peer: the router marks the slot
Away in `Host` and the room (keeps the row, the owner passes to the next connected human as `lose` does now), removes
the member and its RTT history, and broadcasts `PeerStatus{hand, Lost}`. (2) A new `Connected` in the Match phase
becomes a pending member for 8 s (`kJoinTimeoutMs`, `src/game/src/join_flow.hpp:15`) instead of the instant
`GameInProgress` (`peer_router.cpp:273-274`); a `LobbyJoin` from it, or the timeout, still ends in `GameInProgress`
(text 742), so a plain joiner sees no change. (3) `Rejoin` with a key of a Connected or Away slot: the router
rebinds the slot to the new peer id in `Host`, the room and its own tables (members, handed-over list, owner if it
was the owner), closes an old link that still lives, answers `RejoinAccepted`, resends every ring turn with key at
or above `nextKey` (acks rebuilt for the returner), sends the current `Waiting` and `GameSpeed`, and broadcasts
`PeerStatus{hand, Returned}`. A key of a Left slot answers `Dropped`; an unknown key `Unknown`; a `Rejoin` in the
Lobby or Start phase `NotInMatch`.

**Guest side sequence.** (1) `RemoteLobby` sees the host link lost during the match. Reason Kicked (the host's
Drop): show the refusal state (below), no attempts. Reason Closed (the host left on purpose): today's 610 error page
(`shell.cpp:1006-1019`). TimedOut or any other: enter Reconnecting. (2) Reconnecting: the session keeps its world,
inbox and in-flight intents and runs no tick (it has no turns); every attempt waits 3 s, opens a new ENet connect to
the same address and port, sends `Rejoin` on `Connected`, and gives up the attempt after 8 s without an answer.
Attempts repeat without limit. (3) `RejoinAccepted`: the new transport replaces the old one in `RemoteLobby` and in the
session's `GuestLink` (today a pointer to the remote lobby's transport, `shell.cpp:1137`, so the link becomes
re-pointable); in-flight intents with `clientSeq` above `lastIntentSeq` are sent again over the new link, the others
stay in flight and are acknowledged by their turns as usual (`game_session.cpp:224-237`); resent turns the inbox
already holds are refused by `TurnInbox::push` (`src/host/include/kr/host/turn_inbox.hpp:26-28`). (4) `Dropped`:
refusal state; `Unknown` or `NotInMatch`: error page with 756 and 742.

**Overlay** (8.2's, `src/game/include/kr/game/panel_ui.hpp:125-149`). `WaitInfo` gains a mode. Reconnecting: headline
611, no names, no countdown line, only Quit (612 to confirm). Refused: headline 756 + 757, only Quit. Others: unchanged;
an Away player's name stays in the names, and the 15 s countdown and Drop keep their rule. Drop on an Away slot works
as on a slow one (`PeerRouter::dropPeer`, `peer_router.cpp:145-160`), so the host may drop a player whose link already
died.

**Notices.** We have no in-match chat; Remake's chat lines become rows of the existing notice list, as the outcome
lines already are (`src/game/src/match_screen.cpp:670-680`): 739 on `PeerStatus Lost`, 741 on `Returned`, both from the wire,
never from the sim. Line 754 per attempt is not shown (the overlay already says it). Proposal P1.

**Dedicated server.** The same router and `Host` code serves it. Two changes: (1) the automatic drop after 15 s of
stall (`src/server/src/server_match.cpp:137-166`, `src/server/src/lobby_server.cpp:239-243`) would end every hold before a dead link is even
noticed, so it goes; as in Remake, the room owner (a guest) gets Drop after 15 s, which needs a `DropRequest` from the
owner to the server and `canDrop` on the owner's overlay. (2) With every human Away (the server lost its own network),
the server keeps the match 60 s, then ends it as deserted; Away humans do not count as left until then. Owner
question 1 and 2.

**Determinism.** Reconnect enters the sim only through turns: the returner's world never ran a tick without its turn
(`TurnInbox::ready`), every turn is the one the host sealed, a duplicate is refused, and `HandLeft` is sealed only on
Drop or Quit, as today. Resent intents get new keys from the scheduler like any intent. The rejoin key, `PeerStatus`
and the notices are outside the state hash and the save. The host's hash ring (16 reports of every 10th tick,
`src/host/include/kr/host/host.hpp:144`) covers the returner, who is at most about 2D ticks behind; reports lost with the old link are only
missing, as in Remake.

## 6. Seam with 8.9 (return to lobby, MP save)

8.9 is designed in [mp-save-lobby.md](mp-save-lobby.md); the two notes must agree on this:

- **8.8 provides.** The slot states Connected, Away and Left above, readable on the host (`Host` per peer) and
  announced to every guest (`PeerStatus`); the waiting overlay with three modes (others wait, reconnecting, refused)
  and its unchanged Quit, Drop, countdown and confirm pages; the router's rebind of a slot to a new peer id.
- **8.8 changes in 8.2 state.** Link loss by timeout no longer ends a slot: Away replaces "lost" until Drop. `HandLeft`
  and the "has quit" line move from link loss to Drop. The dedicated server's automatic 15 s drop goes. The owner
  passes on when the owner goes Away, not only when he leaves.
- **8.8 requires from 8.9.** (a) A vote counts Connected humans only; Away humans neither vote nor block. (b) The
  drained-point save waits only for Connected peers; an Away peer cannot reach the drain point, so 8.9 either drops
  Away peers first or saves without them and seats them as returning players in the loaded lobby. (c) A returner whose
  match went back to the lobby gets `RejoinRefused{NotInMatch}`; if 8.9 wants him seated in that lobby instead, it
  extends this answer. (d) If 8.9 adds buttons to the waiting overlay, they go beside Quit and Drop in the others' mode
  only; the reconnecting and refused modes keep Quit alone.

## 7. Player-visible deviations to propose (the owner decides)

- **P1.** Remake's chat lines 739 and 741 appear as notice rows (we have no in-match chat); 754 per attempt and the
  blocked chat input do not exist. The refusal 756 + 757 shows once on the overlay instead of a chat line every 3 s.
- **P2.** An outage under the guest's link timeout heals without any reconnect line (ENet keeps the link); Remake
  shows the reconnect after a socket error.
- **P3.** A known returner whose old link still looks alive is let in at once; Remake makes him retry until the server
  notices the old socket is gone.
- **P4.** Dedicated server: a match where every human is Away ends after 60 s.

## 8. What to pin with a test

Network tests, not scenario files: nothing here is sim behaviour (ADR-0017 scenarios express sim behaviour). Numbers
from the original: 3000 ms between attempts, 8000 ms per attempt, the overlay after `max(10, speed)` missed ticks and
Drop after 15 s (both already pinned by 8.2).

- Codec: round trip and bounds of the five messages; protocol 12.
- `Host`: a peer marked Away keeps `mayRun` false and gets no turns; no `HandLeft` until Drop; Drop of an Away peer seals
  it once; the ring holds exactly the turns from the lowest report and never more than 2D + 1; rebind keeps
  `ticksDone`, the last intent sequence and the owner.
- Router (two in-process ENet or loopback endpoints): a `LobbyJoin` in the Match phase still gets `GameInProgress`; a
  valid key gets `RejoinAccepted` and the resent turns from `nextKey`; Left gives `Dropped`, a wrong key `Unknown`;
  a returner with a live old link closes the old one; the pending connect times out at 8000 ms.
- Determinism (critical): host and guest run a match, the guest's link is cut at tick t with intents in flight both
  ways, the guest returns; the guest's state hash equals the host's at every 10th tick and equals an uncut run with
  the same intents, and every in-flight intent is applied exactly once. Repeat with D raised mid-run and with two cuts.
- Guest: attempts start 3000 ms after the loss and give up at 8000 ms each (injected clock); Kicked shows the refusal
  mode without an attempt; Closed shows 610.
- Server: no automatic drop; the owner's `DropRequest` after 15 s drops, a non-owner's or an early one is refused; all
  Away for 60 s ends the match.

## 9. Slices

Thin path first (slice order rule): in-game host plus one guest over ENet, link cut, automatic return. Nothing touches
`sim` or a save version; the protocol goes to 12 in 8.8a. Sizes are `read/write` lines, estimates before mapping.

| Slice | Goal | Spec | Files likely touched | Tests | Done when | Size |
|---|---|---|---|---|---|---|
| **8.8a** host and wire | Away state, ring, rebind, rejoin messages and key; the router holds a timed-out slot and accepts a returner | sections 4-5 Host side, Protocol | `net/message.hpp`, `net/src/message.cpp`, `host/host.hpp`/`.cpp`, `host/peer_router.hpp`/`.cpp`, `host/lobby_room.*` (rebind a row, key per slot), `tests/net`, `tests/host` | codec, `Host`, router rows of section 8; the determinism test with a hand-written guest loop | the router test cuts a guest link and the returner's hashes match | 900/450 |
| **8.8b** guest return (first visible path) | The guest reconnects by itself and plays on | Guest side, Overlay (reconnecting and refused modes) | `game/remote_lobby.*`, `game/shell.cpp` (`serviceGuestMatch`, `GuestLink`), `game/game_session.*` (re-pointable link, resend in flight), `game/panel_ui.*`, `game/match_screen.*`, `tests/game` | guest rows of section 8; overlay modes | two game processes on one PC: block the guest's port for 40 s, it returns to its hand; Drop while away shows the refusal | 800/350 |
| **8.8c** notices | 739 and 741 rows for every player | Notices | `host/peer_router.cpp` (broadcast), `game/remote_lobby.*`, `game/match_screen.*`, notice list | `PeerStatus` reaches every Connected guest once per change | rows show on host and guests | 300/100 |
| **8.8d** dedicated server | Owner's Drop, no automatic drop, all-Away end | Dedicated server | `server/server_match.*`, `server/lobby_server.cpp`, `net/message.hpp` (`DropRequest`, same protocol 12 if built before release, else 13), `host/peer_router.*`, `game` overlay `canDrop` for a remote owner | server rows of section 8 | a guest returns to a server match after a 40 s cut; the owner drops a stalled guest | 700/300 |

8.8a before 8.8b; 8.8c and 8.8d after 8.8b, independent of each other. 8.8d waits for owner questions 1-2. The 8.9
slices that touch the overlay or the slot states come after 8.8b.

## 10. Open questions for the owner

1. **Dedicated server drop.** Room owner's Drop button after 15 s as in Remake, or keep the server's automatic drop
   after 15 s (then a return to a server match is possible only within those 15 s)? Recommended: the owner's button.
2. **All humans away on a server.** End the match after 60 s (P4)? Recommended: yes; Remake has no equivalent server
   rule documented.
3. **Guest link timeout.** 10 s on the guest side, so "Attempting to reconnect" shows after 10 s of silence instead of
   30 s? Recommended: yes (P2 stays: shorter outages heal silently).
4. **Notices instead of chat lines (P1).** Recommended: yes, until an in-match chat exists.
