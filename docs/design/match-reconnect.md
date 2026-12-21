# Return to the match (phase 8, stage 8.8)

Design note for automatic reconnect of a live game process to a running match, the owner's variant A (19.12). Inputs:
[match-reconnect.md](../research/kam-remake/match-reconnect.md) (Remake, "R" below),
[reconnect.md](../research/tech-stack/reconnect.md) (engines), the gap map
`8.8-reconnect-gap.md` (removed at the close of phase 8, kept in git history; written for a snapshot rejoin; only its identity,
slot-hold, overlay and catch-up parts apply), [multiplayer.md](multiplayer.md), [network-session.md](network-session.md),
[ADR-0041](../decisions/0041-match-loop-and-multiplayer.md) and [ADR-0044](../decisions/0044-match-outcome-only-from-sim.md).
Code cited at main `0baf4bb9`.

## 1. Goal and scope

A player whose connection breaks for a while keeps his game window, sees that the game tries to reconnect, and returns
to his own hand when the network comes back, while the others wait on the existing waiting overlay. The client keeps
its world and never transfers state: it only receives the turns it missed and resends the intents the host never got.
Out of scope: a crashed or restarted process (recovered by the 8.9 return to lobby and MP save,
[mp-save-lobby.md](mp-save-lobby.md)), late join, spectators, host migration (ADR-0041 decision 9).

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

**Decisions this changes.** G1 (section 4) is Remake's behaviour and inside variant A, but it reverses part of what is
accepted and is visible against the game since 8.2: with an in-game host, a dead link no longer frees the match after
30 s (P5). After the ADR, doc-writer updates:

- ADR-0044 decision 2 gets a "Changed by" line: a peer lost by the transport timeout makes its slot Away (it stays in
  the turn gate and the match stalls until he returns or is dropped), not Left. A dropped peer still leaves the gate and
  is not defeated.
- multiplayer.md "Reconnect" (slot kept for the match, rejoin loads a snapshot), network-session.md:400 ("A
  disconnected peer cannot come back") and :430-432, ADR-0043 decision 2 and its rejoin-snapshot bounds: no snapshot,
  no catch-up, Remake's final drop.
- The comment on `kPeerTimeoutMinimumMs` (`src/net/include/kr/net/enet_transport.hpp:19-24`) rests on the old rule;
  slice 8.8b rewrites it.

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
| **T1. Bounded ring of sealed turns in `Host`** | `Host` keeps each sealed turn (with its client sequence numbers) while some held peer may still lack it; the returner sends its inbox's next key, the host resends every kept turn from that key | Bound by the gate: the host runs tick t only when every paced peer reported t - D (`host.cpp:146-154`), so a held peer lacks at most `D_old + D_new + 1 <= 65` turns (D at most 32, section 5); same code in the game host and the server; acks are rebuilt per peer | One more container in `Host`, pruned by the lowest report |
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

**Recommended: I1.** The key is issued where `JoinAccepted` is sent, in `LobbyRoom` (`lobby_room.cpp:155`), not in
the router. `LobbyRoom` takes a required `std::function<std::uint64_t()> keySource`: OS entropy, two 32-bit
`std::random_device` draws as in `drawMatchSeed` (`src/game/src/shell.cpp:156-160`), redrawn on 0. The key is never
derived from the room's `entropy`, which seeds the match seed and the Random locations (`lobby_room.cpp:447`,
`lobby_room.hpp:91-93`) while the match seed reaches every guest, so any player could compute it; nor from the clock,
the router's fallback (`peer_router.cpp:223`); nor from the sim RNG. `Shell` (`shell.cpp:905`) and `LobbyServer`
(`src/server/src/lobby_server.cpp:109-113`, whose router has no entropy today) both pass one; tests pass a fixed
source. The key travels only in `JoinAccepted`, never in `LobbyStateMsg` or `MatchStart`.

**Threat model.** The key stops another player, or anyone who knows a nickname, from taking a slot. It is not
authentication against an on-path attacker on the LAN: `JoinAccepted` travels unencrypted, and one who reads it can
take a live slot, because the old link is closed at once (P3). That is proportionate while encryption is out of scope
(network-session.md:400).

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
ENet's timeout, 30 s on every connected peer. ENet times a peer out once `timeoutMaximum` passes, or `timeoutMinimum`
plus the retry limit (`enet.h:2971-2974`), so a 10 s minimum with the maximum left at 30000 (`enet_transport.hpp:34`)
fires anywhere between 10 and 30 s. Recommended: the guest sets both bounds of its link to the host to 10000 ms
through a new `Transport::setPeerTimeout(peer, minimumMs, maximumMs)`, at `MatchBegin` and again on every accepted
`Rejoin`, for the match only. The host side keeps 30 s, which it needs for the Drop window. Not on the whole guest
link: in the lobby a host whose loop stalls over 10 s (on Windows, dragging the window blocks the loop) would drop its
guests and abort a start. A false alarm costs one reconnect, which the host accepts at once (above). Slice 8.8b; owner
question 3.

## 5. Chosen design (recommended)

**States of a slot in a running match** (per human slot handed to `Host` at `MatchBegin`; read through
`Host::slotState(hand) -> SlotState {Connected, Away, Left}`):

| State | Gate (`mayRun`) | Turns sent | Counts as human (pause, speed, D) | Overlay names | Entered by | Left by |
|---|---|---|---|---|---|---|
| Connected | waits for its `TickDone` | yes | yes | when behind | `MatchBegin`, accepted `Rejoin` | link lost with reason TimedOut (Away); Closed (Left); Drop (Left) |
| Away | waits (G1) | no; kept in the ring | yes | always | link lost with TimedOut | accepted `Rejoin` (Connected); Drop (Left) |
| Left | no | no | no | no | Drop, deliberate leave (Closed), match end | never |

Left is today's `lost`: `HandLeft` is sealed only on entering Left, so an Away hand never shows "has quit".
Deliberate Quit stays as built (ADR-0044: `Surrender`, then a Closed disconnect).

**Ring.** `Host` keeps every sealed turn with its client sequence numbers and key at or above the lowest `ticksDone`
of the paced peers that are not Left; with none, the ring is empty. Unpaced peers do not hold it: the in-game host's
own player, the stand-in, and the server's receive-only observer (`server_match.cpp:89`, `ticksDone` 0 forever). Its
size is at most `D_old + D_new + 1 <= 2 * kMaxInputDelay + 1 = 65` (`message.hpp:56`), not `2D + 1`: `requestSpeed`
re-evaluates D during a wait (`game_session.cpp:294-296`) without the Away peer's RTT, and turns sealed under the
larger D stay.

**Last intent number.** Intents travel on one reliable, ordered ENet channel (Lane Control, `enet_transport.hpp:37`),
so the numbers the host received from a slot form a prefix and their maximum is enough. `Host::receive()` records that
maximum for every decoded `Intent` from the slot, including one it drops as host-only (`host.cpp:94-97`); `kNoSeq`
while none arrived.

**Resync state.** `Host` keeps a copy of the last hands it announced (set in `announceWaiting`; today it keeps none,
`host.cpp:170-178`, and the in-game host's set includes its own pause hand, which only `GameSession::waitedHands`
computes, `game_session.cpp:78-81`, sent only on change, `:146-149`) and the first `DesyncNotice` (set in
`compareHash`, which today sends it only to peers not lost at that moment, `host.cpp:113-119`).

**Protocol** (`kProtocolVersion` 11 to 12, `src/net/include/kr/net/message.hpp:16`; new alternatives appended after
`GameSpeed`, `:295-298`):

| Message | Direction | Fields | Meaning |
|---|---|---|---|
| `JoinAccepted` (changed) | room to joiner | + `rejoinKey` u64 | the joiner's secret for this room, from the room's `keySource`; nonzero, distinct per joiner, in no other message |
| `Rejoin` | returner to host | `rejoinKey` u64, `nextKey` u64 | first message on the new link; `nextKey` = its `TurnInbox::nextKey()`, which equals its world `tickCount()` between ticks (`take` in `preTick`, `TickDone{tickCount}` after, `match_pacer.cpp:53,110`) |
| `RejoinAccepted` | host to returner | `peer` u32, `lastIntentSeq` u32 | the new peer id; the highest `clientSeq` the host received from this slot (`kNoSeq`: none) |
| `RejoinRefused` | host to returner | `reason` u8: `Dropped`, `Unknown`, `NotInMatch` | then the host closes the link |
| `PeerStatus` | host to all Connected | `hand` u8, `status` u8: `Lost`, `Returned`, `Left`; `owner` u8 | sent when a slot goes Away (`Lost`), is rebound (`Returned`) or goes Left (`Left`); `owner` is the room owner's hand after the change (`sim::kNoHand`: none). `Lost` and `Returned` drive the 739 and 741 notices; `Left` shows no row (the sim's `HandLeft` gives "has quit") |
| `DropRequest` | room owner to dedicated server | `hand` u8 | the owner asks to drop a waited-on hand; used by 8.8d |

The owner field exists because in a started room `removePeer` broadcasts nothing (`lobby_room.cpp:93-95`) and
`RemoteLobby` knows the owner only from the last lobby state (`remote_lobby.cpp:188-191`): without it, a guest who
becomes owner mid-match has no source for `canDrop`, and on a server the match would stall for good. Every ownership
change in a match comes with one of the three statuses (the owner passes only when he goes Away or Left), so no
separate owner message is needed; the owner at `MatchBegin` is the one of the last lobby state.

**Key table.** At each `MatchBegin` the router builds, from the keys of the handed-over peers in the room, a per-match
table `key -> {hand, peer id, state}`. Left entries stay in it until `endMatch` (either variant, section 6), because `LobbyRoom::removePeer`
forgets the peer (`lobby_room.cpp:83-97`) once Drop runs it (`peer_router.cpp:158`), and a dropped player's key must
still answer `Dropped` (757), not `Unknown`.

**Host side sequence.** (1) ENet reports `Disconnected{TimedOut}` for a handed-over peer: the router marks the slot
Away in `Host` and the room (keeps the row, the owner passes to the next Connected human as `lose` does now), removes
the member and its RTT history, and broadcasts `PeerStatus{hand, Lost, owner}`. (2) A new `Connected` in the Match
phase becomes a pending member for `kRejoinAnswerMs = 8000` (a `host` constant, Remake's `JOIN_TIMEOUT`; the game's
`kJoinTimeoutMs`, `src/game/src/join_flow.hpp:15`, is out of `host`'s reach by overview.md) instead of the instant
`GameInProgress` (`peer_router.cpp:273-274`); a `LobbyJoin` from it, or the timeout, still ends in `GameInProgress`
(text 742), so a plain joiner sees no change. A silent connect holds one of the 4 pending ENet peers
(`shell.cpp:878`, `lobby_server.cpp:20`) for 8 s, which is acceptable on a LAN. (3) `Rejoin` with a key of a
Connected or Away slot:

- Check `nextKey`: above `scheduler().firstOpenKey()` or below the ring's lowest key is refused with `Unknown` and
  logged. Neither happens legitimately, and a silent gap would hang the returner on `TurnInbox::ready`.
- Rebind the slot to the new peer id in `Host`, the room, the key table and the router's tables (members, handed-over
  list). The slot's `ticksDone` becomes `max(ticksDone, nextKey)`. Reports sent after the outage began are lost with
  the old link; without the raise, a guest that ran every sealed turn before the cut returns with nothing to resend,
  runs no tick and sends no `TickDone`, and a host already gated on it waits for good. The owner is rebound only if
  the slot was still Connected, so ownership never passed; a returner who was Away does not get it back.
- Close an old link that still lives. Every later event of the old peer id (its `Disconnected` from our close or from
  the 30 s timeout, data) changes no state, makes no notice and seals nothing; the router today records a loss even
  for a non-member (`peer_router.cpp:284-294`), and `Host` already drops old-id data (`host.cpp:72-73`), so no intent
  is applied twice.
- Answer `RejoinAccepted{peer, lastIntentSeq}`, then send, in this order: every ring turn with key at or above
  `nextKey` (acks rebuilt for the returner), `Waiting` from `Host`'s copy, `GameSpeed{speed()}`, and the kept
  `DesyncNotice` if `desynced()`.
- Broadcast `PeerStatus{hand, Returned, owner}`; when the rebound slot was still Connected, broadcast
  `PeerStatus{hand, Lost, owner}` first. With the guest's 10 s timeout against the host's 30 s the usual return finds
  the slot Connected, and Remake always shows 739 before 741 (R section 2 step 4).

A key of a Left slot answers `Dropped`; an unknown key `Unknown`; a `Rejoin` in the Lobby or Start phase
`NotInMatch`.

**Guest side sequence.** (1) `RemoteLobby` sees the host link lost during the match. It must keep the raw
`net::DisconnectReason`: today it folds Closed and TimedOut into `ServerStopped` (`remote_lobby.cpp:65-78`). Reason
Kicked (the host's Drop): the refusal mode (below), no attempts; the Kicked branch of `serviceGuestMatch`
(`shell.cpp:1013-1018`) changes from an error page to that mode. Reason Closed (the host left on purpose): today's 610
error page (`shell.cpp:1006-1019`). TimedOut or any other: enter Reconnecting. (2) Reconnecting: the session keeps its
world, inbox and in-flight intents. It runs the turns already in its inbox and then stops; their `TickDone` reports
go to the dead link, which is harmless because the rebind raises `ticksDone` to `nextKey`. Every attempt waits 3 s,
opens a new ENet connect to the same address and port, sends `Rejoin` on `Connected`, and gives up the attempt after
8 s without an answer. Attempts repeat without limit. The old transport lives until step (3) replaces it. (3)
`RejoinAccepted`: in the same frame, the new transport replaces the old one in `RemoteLobby` and in
`GameSession::m_guest` (`GuestLink`, today a pointer to the remote lobby's transport, `shell.cpp:1137`, so the link
becomes re-pointable; `MatchPacer` is rebuilt from `m_guest` per call, `game_session.cpp:217-222`, so nothing else
holds it), and the guest sets the 10 s timeout on it (section 4). Then, before any new intent and in `clientSeq`
order, it resends every in-flight intent when `lastIntentSeq == kNoSeq`, else those with `clientSeq >
lastIntentSeq`. `kNoSeq` is `0xFFFFFFFF` (`message.hpp:19`) and client numbers start at 0 (`game_session.cpp:235`),
so a plain "above `lastIntentSeq`" rule would resend nothing when the host got no intent from the slot, the common case
early in a match, and those orders would never run. The others stay in flight and are acknowledged by their turns as
usual (`game_session.cpp:224-237`); resent turns the inbox already holds are refused by `TurnInbox::push`
(`src/host/include/kr/host/turn_inbox.hpp:26-28`). (4) `Dropped`: refusal mode; `Unknown` or `NotInMatch`: error page
with 756 and 742.

**Overlay** (8.2's, `src/game/include/kr/game/panel_ui.hpp:125-149`). `WaitInfo` gains a mode, `WaitMode {Others, Reconnecting, Refused}`. Reconnecting: headline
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
owner to the server and `canDrop` on the owner's overlay, set from the `owner` field of the last `PeerStatus` (or the
last lobby state before the first one). The server accepts a `DropRequest` only from the current owner and only for a
hand waited on for at least 15 s. (2) With every human Away (the server lost its own network),
the server keeps the match 60 s, then ends it as deserted; Away humans do not count as left until then. Owner
question 1 and 2.

**Determinism.** Reconnect enters the sim only through turns: the returner's world never ran a tick without its turn
(`TurnInbox::ready`), every turn is the one the host sealed, a duplicate is refused, and `HandLeft` is sealed only on
Drop or Quit, as today. Resent intents get new keys from the scheduler like any intent. The rejoin key, `PeerStatus`
and the notices are outside the state hash and the save. The host's hash ring (16 reports of every 10th tick,
`src/host/include/kr/host/host.hpp:144`) covers the returner, who is at most 65 ticks behind (the ring bound); reports
lost with the old link are only missing, as in Remake. The returner's world equals the host's, but not an uncut run's:
intents the host never received before the cut are resent and sealed at later keys.

## 6. Seam with 8.9 (return to lobby, MP save)

8.9 is designed in [mp-save-lobby.md](mp-save-lobby.md); the two notes must agree on this:

- **8.8 provides.**
  - Slot state on the host: `Host::slotState(hand) -> SlotState {Connected, Away, Left}` (section 5 table).
  - Slot state on guests: `PeerStatus{hand, status, owner}`, sent to every Connected peer when a slot goes Away
    (`Lost`), is rebound (`Returned`, preceded by `Lost` when the slot was still Connected) or goes Left (`Left`);
    `owner` is the room owner's hand after the change, `sim::kNoHand` for none. A guest's view of the slots is the
    `MatchBegin` state plus these messages; a returner gets no replay of earlier ones.
  - The waiting overlay's `WaitMode {Others, Reconnecting, Refused}` with its unchanged Quit, Drop, countdown and
    confirm pages.
  - The router's rebind of a slot to a new peer id, and its per-match key table, rebuilt from the room at each
    `MatchBegin` and cleared by both `endMatch` variants (today's and 8.9's `KeepPeers`).
  - Rejoin key: issued by `LobbyRoom` in `JoinAccepted`, lives as long as the room member, in no save. A member kept
    through 8.9's return keeps it; a `Rejoin` is answered from the match key table only, so it gets `NotInMatch` in the
    reopened lobby.
  - Not saved: the ring, the Away state, the key table, the last intent number and the resync copies.
  - `endMatch` closes members only (`peer_router.cpp:130-139`). An Away slot has no member, so it gets no close and is
    removed from the room like a Left one; its key dies with it.
- **8.8 changes in 8.2 state.** Link loss by timeout no longer ends a slot: Away replaces "lost" until Drop. `HandLeft`
  and the "has quit" line move from link loss to Drop. The dedicated server's automatic 15 s drop goes. The owner
  passes on when the owner goes Away, not only when he leaves, and does not come back with him; guests learn the new
  owner from `PeerStatus`.
- **8.8 requires from 8.9.** (a) A vote counts Connected humans only; Away humans neither vote nor block. (b) 8.9
  saves at the host's own tick (no drained point); Away rows are emptied at the return; their players join the lobby by
  address. (c) A returner whose
  match went back to the lobby gets `RejoinRefused{NotInMatch}`; if 8.9 wants him seated in that lobby instead, it
  extends this answer. (d) If 8.9 adds buttons to the waiting overlay, they go beside Quit and Drop in the others' mode
  only; the reconnecting and refused modes keep Quit alone.

## 7. Player-visible deviations to propose (the owner decides)

- **P1.** Retired by stage 8.10 ([match-chat.md](match-chat.md)): lines 739, 741 and 754 are chat lines and posting is
  blocked while reconnecting, as Remake. The refusal 756 + 757 still shows once on the overlay instead of a chat line
  every 3 s.
- **P2.** An outage under the guest's link timeout heals without any reconnect line (ENet keeps the link); Remake
  shows the reconnect after a socket error.
- **P3.** A known returner whose old link still looks alive is let in at once; Remake makes him retry until the server
  notices the old socket is gone. The others still see 739 before 741, as in Remake.
- **P4.** Dedicated server: a match where every human is Away ends after 60 s.
- **P5.** Not a deviation from Remake but a change from the game since 8.2, the observable result of G1: a dead link
  stalls the match until the player returns or the host (on a server, the room owner) drops him 15 s after the overlay
  shows. Since 8.2 an in-game host freed the match after the 30 s transport timeout. The owner decides it before the
  ADR (question 5).

## 8. What to pin with a test

Network tests, not scenario files: nothing here is sim behaviour (ADR-0017 scenarios express sim behaviour). Numbers
from the original: 3000 ms between attempts, 8000 ms per attempt, the overlay after `max(10, speed)` missed ticks and
Drop after 15 s (both already pinned by 8.2).

- Codec: round trip and bounds of the new and changed messages (`JoinAccepted`, `Rejoin`, `RejoinAccepted`,
  `RejoinRefused`, `PeerStatus`, `DropRequest`); protocol 12.
- `Host`: a peer marked Away keeps `mayRun` false and gets no turns; no `HandLeft` until Drop; Drop of an Away peer
  seals it once; the ring holds exactly `2D + 1` turns while D is constant, never more than `2 * kMaxInputDelay + 1`,
  and is pruned over paced, not Left peers only (an unpaced observer at `ticksDone` 0 does not pin it); rebind raises
  `ticksDone` to `nextKey` and keeps the last intent number; the last intent number covers an intent dropped as
  host-only and is `kNoSeq` before any; `Waiting` (including the in-game host's own pause hand), speed and the kept
  desync are resent on rebind.
- Room: keys come from the fixed source, two joiners get different nonzero keys, a 0 draw is redrawn, and the key
  appears in no `LobbyStateMsg` and no `MatchStart`.
- Router (two in-process ENet or loopback endpoints): a `LobbyJoin` in the Match phase still gets `GameInProgress`; a
  valid key gets `RejoinAccepted` and the resent turns from `nextKey`; `nextKey` above `firstOpenKey()` or below the
  ring is refused with `Unknown`; Left gives `Dropped` also after `removePeer`, a wrong key `Unknown`; a returner with a
  live old link closes the old one, and the old id's later `Disconnected` changes nothing; a rebind of a Connected
  slot broadcasts `Lost` then `Returned`; the pending connect times out at 8000 ms; cut while the host is gated and
  every sealed turn was delivered, then return: the match runs on; a returner who was owner while Away does not get
  ownership back.
- Determinism (critical): host and guest run a match, the guest's link is cut at tick t with intents in flight both
  ways, the guest returns. After the return the guest's state hash equals the host's at every 10th tick, the guest's
  command log equals the host's tick by tick (`GameSession` logs every tick, `game_session.cpp:184`), and every intent
  issued on the guest appears in the host's log exactly once. Not compared with an uncut run, which differs once an
  intent is resent at a later key. Variants: D raised mid-run, two cuts, cut while gated, host received no intent
  from the guest before the cut.
- Guest: attempts start 3000 ms after the loss and give up at 8000 ms each (injected clock); Kicked shows the refusal
  mode without an attempt; Closed shows 610; TimedOut, not folded into `ServerStopped`, enters Reconnecting; the link
  timeout is 10000 ms from `MatchBegin` and after a rejoin, not in the lobby.
- Server: no automatic drop; the owner goes Away, the next human gets `PeerStatus` with himself as owner, and his
  `DropRequest` after 15 s is accepted; a non-owner's or an early one is refused; all Away for 60 s ends the match.

## 9. Slices

Decided in [ADR-0047](../decisions/0047-match-reconnect.md); the queue and progress are in [status.md](../status.md).
Each slice below is a complete brief for an implementer who cannot ask: what to read, what to change, which tests to
write and when it is done. Sizes are `read/write` lines, estimated from the spec.

**Rules for every slice.**

- **Order.** 8.8a1, 8.8a2, 8.8b, then 8.8c and 8.8d, independent of each other. 8.8a1, 8.8a2 and 8.8b together are
  the thin path (in-game host and one guest over ENet, link cut, automatic return); 8.8b is the first visible step.
  An 8.9 slice that touches the same files never runs beside an 8.8 slice ([mp-save-lobby.md](mp-save-lobby.md)
  section 6, "Order").
- **Start and finish.** Branch from an up-to-date `main` (`git checkout -b <branch> main`); commit in Conventional
  Commits with the module as scope. While working run the area's tests with `tools/check.ps1 -Filter <regex>`; before
  the last commit run `tools/kr.ps1 format`, then `tools/check.ps1` once (build with warnings as errors, quick suite).
  Done means a formatted, warning-free build, a green quick suite, the slice's tests below written and passing, and
  the CLAUDE.md code and comment rules met (no slice, stage or ADR numbers in comments). Then the branch merges to
  `main` (CLAUDE.md, Commits and branches), the slice's row leaves `## Plasterki` in [status.md](../status.md), and
  the 8.8 counter in `## Faza 8: etapy` goes up by one.
- **Reading the spec.** "Section N" means this note. Code is cited at `0baf4bb9`; line numbers may have moved, so
  find a cited function by its name.
- **Boundaries.** No slice changes `sim`, a save format or a scenario; no new dependency; no new graphics, only the
  existing game texts named in this note. The wire changes only in 8.8a2 (`kProtocolVersion` 11 to 12).
- **Tests.** Only the critical ones listed per slice: determinism, protocol codec, invariants whose breakage shows
  only later, and Remake's numbers. They are Catch2 tests, not scenario files: nothing here is sim behaviour, which
  ADR-0017 scenarios express. Section 8's other rows are optional. For host-side tests,
  `tests/support/fake_transport.hpp` (fed by hand, any `Disconnected` reason) and `tests/support/delayed_wire.hpp`
  exist; `net::LoopbackEndpoint` reports no peer events, so it cannot model a cut.
- **Notice sink (decided, ADR-0047 decision 8).** Every player notice of 8.8 and 8.9 goes through one function,
  `MatchScreen::postPlayerNotice(std::uint8_t hand, std::uint32_t text)`, where `text` is a game text id whose one
  `%s` takes the hand's name. Its body appends a `NoticeLog` outcome row (`NoticeLog::addOutcome`); stage 8.10
  (in-match chat) makes it post a chat line instead, with no change at the callers. No 8.8 or 8.9 code writes a
  player notice to `NoticeLog` or elsewhere directly. 8.8c adds the function; if an 8.9 slice that posts notices
  (8.9e2) lands first, that slice adds it with this signature. A notice without a name passes `sim::kNoHand`, and
  the first slice that needs one makes such a row show the text without a name.

### Slice 8.8a1: Host

**Goal.** `Host` can hold a slot Away, keep the ring of sealed turns, rebind a slot to a new peer id and resend to
it. No wire, room or router change: the router still calls `Host::peerLost` on every loss, so the game behaves as
before.

**Spec.** ADR-0047 decisions 3 and 4. Section 5: the States table, Ring, Last intent number, Resync state, and the
`Host` parts of Host side sequence step (3): the `nextKey` range check, the `ticksDone` raise, the resend order.

**Touches.** `src/host/include/kr/host/host.hpp`, `src/host/src/host.cpp`; a new `tests/host/host_rejoin_test.cpp`
registered in `tests/CMakeLists.txt` (helpers of `tests/host/host_pacing_test.cpp` may be reused).

**Interface.** `enum class SlotState : std::uint8_t { Connected, Away, Left }` and
`Host::slotState(std::uint8_t hand) const` keep these names, which 8.9 uses; a hand not handed to `Host` at
`MatchBegin` reads as `Left`. Other names are free, for example `markAway(peer)`, `rebind(oldPeer, newPeer, nextKey)`
returning the last intent number or a refusal, `ringLowKey()`. An Away slot keeps its last peer id until a rebind, so
the Drop path (`peerLost(peer)`) works on it unchanged: `peerLost` on a Connected or Away slot makes it Left and seals
`HandLeft` once; a second call changes nothing.

**Tests.**

- An Away peer keeps `mayRun` false once the gate reaches it and gets no turn; no `HandLeft` is sealed until
  `peerLost`, which seals it exactly once.
- The ring holds exactly `2D + 1` turns while D is constant and a paced peer is Away; with D raised during the wait
  it never holds more than `2 * kMaxInputDelay + 1` (65); an unpaced peer at `ticksDone` 0 (the server's observer)
  does not pin it.
- Rebind raises `ticksDone` to `nextKey`: a guest cut while the host is gated, after every sealed turn reached it,
  returns and the match runs on (without the raise it waits for good).
- Rebind gives the highest `clientSeq` received from the slot, including an intent dropped as host-only, and
  `kNoSeq` before any.
- `nextKey` above `scheduler().firstOpenKey()` or below the ring's lowest key is refused.
- Resend order on rebind: every ring turn from `nextKey` with acks rebuilt for the new peer, then `Waiting` from the
  kept copy (with the in-game host's own pause hand), `GameSpeed`, and the kept `DesyncNotice` when desynced.

**Branch** `feat/host-rejoin-ring`. **Versions:** none. **Size:** 600/300.

### Slice 8.8a2: Wire, room and router

**Goal.** Protocol 12. The room issues rejoin keys. The router holds a slot whose link timed out as Away, waits for a
`Rejoin` on a new connect, rebinds and resends through 8.8a1, keeps the per-match key table and broadcasts
`PeerStatus`; it also queues each status for the local game (`PeerRouter::takeStatus()`), which 8.8c reads.
`DropRequest` is defined and encoded here, and the router ignores it until 8.8d. After this slice an in-game host
holds a timed-out guest until Drop while the guest cannot return yet (8.8b); the dedicated server's automatic drop
still frees its matches until 8.8d.

**Spec.** ADR-0047 decisions 3, 5 and 6. Section 4: Proving identity (I1, the `keySource`) and Threat model.
Section 5: Protocol, Key table, Host side sequence (all steps) and the paragraph after it (`Dropped`, `Unknown`,
`NotInMatch`), and the last sentence of Overlay (Drop works on an Away slot). Section 6, "8.8 provides": the key table
is rebuilt at each `MatchBegin` and cleared by `endMatch`.

**Touches.** `src/net/include/kr/net/message.hpp`, `src/net/src/message.cpp`;
`src/host/include/kr/host/lobby_room.hpp`, `src/host/src/lobby_room.cpp` (`keySource`, Away row, rebind);
`src/host/include/kr/host/peer_router.hpp`, `src/host/src/peer_router.cpp`; `kRejoinAnswerMs = 8000` as a `host`
constant; `src/game/src/shell.cpp` and `src/server/src/lobby_server.cpp`, which each pass a `keySource` (two 32-bit
`std::random_device` draws, redrawn on 0). Tests in `tests/net/message_test.cpp`, `tests/host/lobby_room_test.cpp`,
`tests/host/peer_router_test.cpp`, and the determinism test in a new `tests/content/host_rejoin_run_test.cpp`
registered in `tests/CMakeLists.txt`, modelled on `tests/content/host_pacing_run_test.cpp`, which already runs a host
and remote worlds of a scenario over a wire.

**Tests.**

- Codec: round trip of `JoinAccepted` (with `rejoinKey`), `Rejoin`, `RejoinAccepted` (also with `kNoSeq`),
  `RejoinRefused` (each reason), `PeerStatus` (each status, owner `sim::kNoHand`) and `DropRequest`; the decoder
  refuses an out-of-range enum value; `kProtocolVersion` is 12.
- Room: with a fixed key source two joiners get different nonzero keys, a 0 draw is redrawn, and the key appears in
  no `LobbyStateMsg` and no `MatchStart`.
- Router: a silent new connect in the Match phase ends in `GameInProgress` after 8000 ms; after a rebind, a later
  `Disconnected` or data of the old peer id changes no state, sends no `PeerStatus` and seals nothing.
- Determinism (critical): host and guest run a match; the guest's link is cut (`Disconnected{TimedOut}`) at tick t
  with intents in flight both ways; a new connect sends `Rejoin`; the test's guest loop (a `TurnInbox`, a world, a
  command log) resends its intents by the rule of section 5, Guest side sequence step (3). After the return the
  guest's state hash equals the host's at every 10th tick, its command log equals the host's tick by tick, and every
  intent issued on the guest appears in the host's log exactly once. Not compared with an uncut run. Variants: D
  raised mid-run, two cuts, cut while the host is gated, no intent from the guest before the cut.

**Branch** `feat/net-rejoin-protocol`. **Versions:** protocol 11 to 12; save and world versions unchanged.
**Size:** 1600/700.

### Slice 8.8b: Guest return

**Goal.** A guest whose link to the host timed out reconnects by itself and plays on: the first slice a player sees.
`Kicked` shows the refusal, a host that left on purpose the 610 error page as today.

**Spec.** ADR-0047 decisions 2, 4 and 7. Section 4, "When the client starts reconnecting". Section 5: Guest side
sequence, Overlay (Reconnecting and Refused modes; Others unchanged). Section 6: `WaitMode` with unchanged Quit,
Drop, countdown and confirm pages.

**Touches.** `src/net/include/kr/net/transport.hpp` (`setPeerTimeout(peer, minimumMs, maximumMs)`);
`src/net/include/kr/net/enet_transport.hpp`, `src/net/src/enet_transport.cpp` (its implementation, and the comment on
`kPeerTimeoutMinimumMs` rewritten for the new rule: the host keeps 30 s for the Drop window, the guest's match link
10 s); `src/net/include/kr/net/loopback.hpp`, `src/net/src/loopback.cpp` (no-op) and every other `net::Transport`
implementation, including the fakes in `tests/support/`; `src/game/src/remote_lobby.hpp`/`.cpp` (keep the raw
`net::DisconnectReason`, the attempt loop, the transport swap); `src/game/src/shell.cpp` (`serviceGuestMatch`, the
`GuestLink`); `src/game/src/game_session.hpp`/`.cpp` (re-pointable guest link, the intent resend rule);
`src/game/include/kr/game/panel_ui.hpp`, `src/game/src/panel_ui.cpp` (`WaitMode` on `WaitInfo`);
`src/game/src/match_screen.cpp`. Tests in `tests/game` (new files registered in `tests/CMakeLists.txt`) and
`tests/net/enet_transport_test.cpp`. Constants in `game`, names free: 3000 ms pause before each attempt, 8000 ms per
attempt, 10000 ms for both timeout bounds of the guest's match link.

**Tests.**

- Attempts start 3000 ms after the loss and each gives up at 8000 ms, with an injected clock; they repeat without
  limit.
- The link to the host gets 10000 ms for both bounds at `MatchBegin` and after each accepted `Rejoin`, and keeps the
  default in the lobby.
- `TimedOut` (not folded into `ServerStopped`) enters Reconnecting; `Kicked` shows the Refused mode without an
  attempt; `Closed` keeps the 610 error page; `RejoinRefused{Dropped}` shows Refused; `Unknown` and `NotInMatch` show
  the error page with 756 and 742.
- Resend rule (critical: a broken rule loses orders silently): after `RejoinAccepted{lastIntentSeq}` the in-flight
  intents with `clientSeq > lastIntentSeq`, or all of them when `lastIntentSeq` is `kNoSeq`, go out in `clientSeq`
  order before any new intent; the rest stay in flight and are acknowledged by their turns.
- `EnetTransport::setPeerTimeout` changes the timeout of that peer only.

**Visible after it.** With two game processes, a guest cut for longer than 10 s returns to his hand while the others
wait on the overlay; a guest dropped while away sees 756 + 757.

**Branch** `feat/game-guest-reconnect`. **Versions:** none (protocol 12 comes from 8.8a2). **Size:** 1800/650.

### Slice 8.8c: Notices

**Goal.** Every player, host and guests, gets a 739 row ("%s lost connection") on `PeerStatus{Lost}` and a 741 row
("%s has reconnected") on `PeerStatus{Returned}`; `Left` gives no row (the sim's `HandLeft` already gives "has
quit"). The rows go through the notice sink, which this slice adds (rules above).

**Spec.** ADR-0047 decision 8; section 5, Notices; the notice sink rule above. The rows are `NoticeLog` outcome rows,
so the save's session block keeps them as it keeps the outcome rows, with no format change; section 5's "the notices
are outside the save" holds for the world and the state hash only.

**Touches.** `src/game/src/remote_lobby.hpp`/`.cpp` (a decoded `PeerStatus` becomes an event the shell takes);
`src/game/src/shell.cpp` (the guest's events and, on the in-game host, the router's `takeStatus()`, passed into the
match); `src/game/src/match_screen.hpp`/`.cpp` (`postPlayerNotice`; the three outcome rows of `phaseEvents`, for
`HandWon`, `HandLost` and `HandDropped`, also go through it, so 8.10 has one place to change). No `host` or wire
change.

**Tests.** None required: the rows show at once and the texts are constants. **Branch**
`feat/game-reconnect-notices`. **Versions:** none. **Size:** 800/150.

### Slice 8.8d: Dedicated server

**Goal.** The dedicated server holds a dead link as the in-game host does: its automatic drop after 15 s goes, the
room owner (a guest) gets Drop after 15 s through `DropRequest`, and a match where every human is Away ends as
deserted after 60 s; Away humans do not count as left before that.

**Spec.** ADR-0047 decisions 3 and 9; section 5: Dedicated server, Protocol (`DropRequest`, the `owner` field of
`PeerStatus`) and the paragraph after the Protocol table (the owner at `MatchBegin` is the one of the last lobby
state).

**Touches.** `src/server/include/kr/server/server_match.hpp`, `src/server/src/server_match.cpp` (no automatic drop in
`watchWaited`; a `DropRequest` checked against the wait time, `host::kWaitDropSeconds`; the 60 s all-Away end as a
`server` constant); `src/server/src/lobby_server.cpp`; `src/host/include/kr/host/peer_router.hpp`,
`src/host/src/peer_router.cpp` (accept `DropRequest` only from the current room owner and pass it on, for example
`takeDropRequests()`); `src/game/src/remote_lobby.hpp`/`.cpp` (the owner from the last `PeerStatus`, else the last
lobby state; send `DropRequest`); `src/game/src/shell.cpp` and the overlay's `canDrop` for a remote owner. Tests in
`tests/server/lobby_server_test.cpp`.

**Tests.**

- No automatic drop: a waited-on peer is still held after 15 s.
- The owner goes Away; the next human receives `PeerStatus` naming himself owner; his `DropRequest` for a hand waited
  on for 15 s is accepted and the hand goes Left; a `DropRequest` from a non-owner or before 15 s is refused.
- Every human Away: the match ends as deserted at 60 s, not before.

**Visible after it.** A guest returns to a server match after a cut longer than 30 s; when the owner goes Away, the
next human drops a stalled guest after 15 s.

**Branch** `feat/server-owner-drop`. **Versions:** none (the messages come from 8.8a2). **Size:** 1600/450.

## 10. Owner decisions (19.12)

The owner accepted every recommendation below.

1. **Dedicated server drop.** Room owner's Drop button after 15 s as in Remake, or keep the server's automatic drop
   after 15 s (then a return to a server match is possible only within those 15 s)? Decided: the owner's button.
2. **All humans away on a server.** End the match after 60 s (P4)? Decided: yes; Remake has no equivalent server
   rule documented.
3. **Guest link timeout.** 10 s on the guest side, so "Attempting to reconnect" shows after 10 s of silence instead of
   30 s, and for the match only or for the whole guest link? Decided: both bounds at 10 s, for the match only
   (from `MatchBegin`): on the whole link a host loop stalled over 10 s in the lobby would drop guests and abort a
   start. P2 stays: shorter outages heal silently.
4. **Notices instead of chat lines (P1).** Decided: yes, until an in-match chat exists.
5. **Stall until Drop (P5).** A dead link stalls the match until the player returns or is dropped, as in Remake and
   unlike the 30 s release since 8.2 (section 2, "Decisions this changes"). Decided: accepted as Remake's behaviour;
   it is what lets a player return at all.
