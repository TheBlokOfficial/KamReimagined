# Review: return to the match design note (stage 8.8)

Target: `docs/design/match-reconnect.md`, against the Remake note `research/kam-remake/match-reconnect.md`, the engines
note `research/tech-stack/reconnect.md`, the gap map `8.8-reconnect-gap.md` (removed at the close of phase 8; identity, slot hold,
overlay and catch-up parts only), multiplayer.md, network-session.md, ADR-0041, ADR-0044 and the code at `0baf4bb9`.
The owner's variant A (live process, resend from the last processed tick, no state transfer; a crash goes to 8.9) is
taken as given.

Verdict: **adopt with fixes.** T1, I1 and G1 are the right choices for a star topology with a stalled match, and the
Remake numbers are kept. Two defects in the catch-up would hang a returner or lose his orders (F1, F6). The key has
no safe source in the code as written (F3). The dedicated-server Drop has no way to tell a guest it owns the room
(F4). The determinism test as specified cannot pass (F2). Settle these in the note before the ADR.

## Findings (most severe first)

**[major] F1. match-reconnect.md:136-138 and :213 — rebind keeps a stale `ticksDone`, which can deadlock the
match.** The gate runs tick T only when every paced peer reported `T - D` (`host.cpp:146-154`). The guest sends
`TickDone` only after a tick it runs (`match_pacer.cpp:108-111`). Reports sent after the outage starts are lost with
the old link. Scenario: the host is already gated on this guest and has sealed through `T + D - 1`
(`turn_scheduler.hpp:44-47`). Every one of those turns reached the guest before the cut, so the guest runs them all
and stops at `tickCount = T + D`, but its reports never arrive. It returns with `nextKey = T + D`, the ring holds
nothing at or above that key, so nothing is resent, the guest runs no tick and sends no `TickDone`, and the host
waits for a report that never comes. A slow link that then dies (lag first, death after) produces exactly this case.
Fix, in section 5 Host side step (3): "on an accepted `Rejoin` the slot's `ticksDone` becomes
`max(ticksDone, nextKey)`." This is exact, because a guest's `TurnInbox::nextKey()` equals its world `tickCount()`
between ticks (`take` in `preTick`, `TickDone{tickCount}` after, `match_pacer.cpp:53,110`). Add a check: refuse the
`Rejoin` (reason `Unknown`, logged) when `nextKey` is above `scheduler().firstOpenKey()` or below the ring's lowest
key. Neither can happen legitimately, and a silent gap would hang the returner on `TurnInbox::ready`. In section 8
replace "rebind keeps `ticksDone`" with "rebind raises `ticksDone` to `nextKey`". Add a router test: cut while the
host is gated and every sealed turn has been delivered, then return; the match must run on.

**[major] F2. match-reconnect.md:217-219 — the critical determinism test asserts something false.** "Equals an uncut
run with the same intents" cannot hold when intents are in flight at the cut. The host never received some of them,
so they are resent and sealed at later keys (section 5 Determinism says so: "Resent intents get new keys"), and the
world differs from the uncut run. Fix: replace the clause with "the guest's hash equals the host's at every 10th tick
after the return, and the guest's command log equals the host's command log tick by tick (`GameSession` logs every
tick, `game_session.cpp:184`); every intent issued on the guest appears in the host's log exactly once". Keep the
variants "D raised mid-run" and "two cuts", and add "cut while gated" (F1) and "host received no intent before the
cut" (F6).

**[major] F3. match-reconnect.md:76-80 and :123 — the key has no safe source where it is issued.** `JoinAccepted` is
sent by `LobbyRoom` (`lobby_room.cpp:155`), not by the router. The room's only entropy is the u64 seed that also
seeds the match seed and the Random locations (`lobby_room.cpp:447`, `lobby_room.hpp:91-93`), and the match seed
reaches every guest. A key derived from it can be computed by every other player. The router's entropy is optional
and falls back to the clock (`peer_router.cpp:223`, `peer_router.hpp:60-63`). The dedicated server builds its
router without one (`lobby_server.cpp:113`). Fix: in section 4 I1 and the Protocol table, say that `LobbyRoom` takes
a required `std::function<std::uint64_t()> keySource` (OS entropy, two 32-bit `std::random_device` draws as in
`shell.cpp:156-160`, redrawn on 0). The key is never derived from the room seed or the clock. Both `Shell`
(`shell.cpp:905`) and `LobbyServer` (`lobby_server.cpp:109-113`) pass one, and tests pass a fixed source. Name
`host/lobby_room.*`, `game/shell.cpp` and `server/lobby_server.cpp` among the 8.8a files. Test: two joiners get
different nonzero keys from the fixed source, and the key appears in no other message (no `LobbyStateMsg`, no
`MatchStart`).

**[major] F4. match-reconnect.md:163-168 and :235 — a guest cannot know it is the room owner during the match.**
Ownership passes when the owner goes Away (section 6, second bullet). But in a started room `removePeer` broadcasts
nothing (`lobby_room.cpp:93-95`), and `RemoteLobby` knows the owner only from the last lobby state
(`remote_lobby.cpp:188-191`). The new owner's overlay therefore has no source for `canDrop`. A match whose owner
went Away has nobody with a Drop button, and on a server, where the automatic drop is gone, the match stalls for
good. Fix: in the Protocol table, give `PeerStatus` a third field `owner` u8 (the owner's hand, or `sim::kNoHand`)
and send a `PeerStatus` to every Connected peer on each owner change as well as on Lost and Returned. Or add a
`MatchOwner{hand}` message sent at `MatchBegin` and on each change. Also state that the owner does not return to a
returner: replace "owner if it was the owner" (:136) with "the owner only if the slot was still Connected, so
ownership never passed". Add to 8.8d: the server router test "the owner goes Away, the next human gets the owner
message and his `DropRequest` is accepted after 15 s".

**[major] F5. match-reconnect.md:35-39, :105-116 — the note conflicts with accepted decisions without saying so.**
ADR-0044 decision 2 says a peer lost by the transport timeout "leaves the turn gate and the match goes on". G1
reverses this: a timed-out peer is now Away and stalls the match until a Drop. multiplayer.md:277-282 says the slot
is kept "for the match" and rejoin loads a snapshot, but the note keeps Remake's final drop and uses no snapshot.
network-session.md:400 says "A disconnected peer cannot come back", and the comment at `enet_transport.hpp:19-24`
rests on the old rule. The change is Remake's behaviour and inside variant A, but it is visible against the game the
owner has played since 8.2: with an in-game host, a dead link no longer frees the match after 30 s. Fix: add a short
"Decisions this changes" paragraph to section 2. ADR-0044 decision 2 gets a "Changed by" line (a timeout makes the
slot Away, not Left). multiplayer.md "Reconnect", network-session.md:400 and :430-432, and the ADR-0043 rejoin-snapshot
bounds are rewritten by doc-writer after the ADR. Name the stall-until-Drop in section 7 as the observable result of
G1, so the owner sees it before the ADR.

**[major] F6. match-reconnect.md:125 and :148-149 — `lastIntentSeq = kNoSeq` loses every in-flight intent.**
`kNoSeq` is `0xFFFFFFFF` (`message.hpp:19`) and client numbers start at 0 (`game_session.cpp:235`). "Resend those
with `clientSeq` above `lastIntentSeq`" therefore resends nothing when the host has received no intent from the slot,
which is the common case early in a match. Those orders stay pending on the guest for good and never run. Fix, in
Guest side step (3): "resend every in-flight intent when `lastIntentSeq == kNoSeq`, else those with `clientSeq >
lastIntentSeq`, in `clientSeq` order, before any new intent". Also state the premise: intents travel on one reliable,
ordered ENet channel (`enet_transport.hpp:37`, Lane Control), so the received numbers form a prefix and the maximum
is enough. `Host` records the maximum in `receive()` for every decoded `Intent` from the slot, including one it drops
as host-only (`host.cpp:94-97`). Old-id data after the rebind is already dropped (`host.cpp:72-73`), so no intent is
applied twice. Pin both branches in the `Host` and determinism tests.

**[major] F7. match-reconnect.md:232 — slice 8.8a is too large and under-sized.** It spans four areas: the codec
(`message.hpp/.cpp` about 860 lines), `Host` (about 550), the room (key, Away row, rebind; `lobby_room.*` about 850),
and the router (about 500, with `peer_router_test.cpp` and `host_pacing_test.cpp` to extend). On top of that it
writes a determinism harness. Selective reading is nearer 2,000 lines than 900, and the contract doubles a host slice
for opus. This breaks "a slice is small and stays in one subsystem". Fix: split. **8.8a1** `Host` only: Away state,
ring, rebind with the F1 raise, last intent number, resync state from F9; tests on `Host`; no wire change.
**8.8a2** wire and router: protocol 12 with all new messages (F4, F14), room key from F3, pending connect, `Rejoin`
handling, router tests and the determinism test. Both leave `main` green. Note that after 8.8a2 an in-game host holds a
dead guest until Drop, while guests cannot yet return (8.8b), which is acceptable because Drop exists. Re-estimate
about 500/250 for a1 and 1,100/350 for a2 before doubling.

**[minor] F8. match-reconnect.md:114-116 and :211-212 — the ring bound and its pruning rule are imprecise.**
(1) "Never more than 2D + 1" breaks when D falls. `requestSpeed` re-evaluates D during a wait
(`game_session.cpp:294-296`), with the Away peer's RTT gone, and turns already sealed under the larger D stay. The
true bound is `D_old + D_new + 1 <= 2 * kMaxInputDelay + 1 = 65` (`message.hpp:56`). (2) "The lowest `ticksDone` of
the Connected and Away peers" includes the server's receive-only observer (`server_match.cpp:89`, `ticksDone` 0
forever), which would pin the ring for the whole match. Fix: "prune by the lowest `ticksDone` of paced, not Left
peers; with none, the ring is empty". Make the test assert at most `2 * kMaxInputDelay + 1`, and exactly
`2D + 1` only while D is constant.

**[minor] F9. match-reconnect.md:137-138 — the state resent on rebind is incomplete and partly out of the router's
reach.** `Host::announceWaiting` keeps no copy of the set (`host.cpp:170-178`). The in-game host's set includes its
own pause hand, which only `GameSession::waitedHands` computes (`game_session.cpp:78-81`), and `announceWaited` sends
only on change (`:146-149`). The router therefore cannot send "the current `Waiting`", and a returner during a host
pause would see no pause. A desync while the peer was Away is sent only to peers not lost at that moment
(`host.cpp:113-119`), so the returner waits forever on a frozen host. Fix: `Host` keeps the last announced hands
(set in `announceWaiting`) and the first `DesyncNotice` (set in `compareHash`). The rebind sends the turns, then
`Waiting` from that copy, `GameSpeed{speed()}`, and the `DesyncNotice` if `desynced()`. Put this in 8.8a1.

**[minor] F10. match-reconnect.md:134-139 — the old peer id and the Left record need stated rules.** (1) After the
rebind, the old link's `Disconnected` still arrives, caused by our own close or by the 30 s timeout. The router
records a loss even for a non-member (`peer_router.cpp:284-294`). State that an old-id event changes no state, makes
no notice and seals nothing, and test it. (2) `LobbyRoom::removePeer` forgets the peer (`lobby_room.cpp:83-97`).
Once Drop runs it (`peer_router.cpp:158`), a key of a dropped slot would answer `Unknown`, not `Dropped`, so the
player would miss 757. Fix: the router keeps a per-match table `key -> {hand, state}` that Left entries stay in until
`endMatch`.

**[minor] F11. match-reconnect.md:141-151 — the guest side needs the raw disconnect reason and a stated link
lifetime.** `RemoteLobby` folds Closed and TimedOut into `ServerStopped` (`remote_lobby.cpp:65-78`), so step (1)
cannot tell them apart today. 8.8b must keep `net::DisconnectReason`. The Kicked branch of `serviceGuestMatch`
(`shell.cpp:1013-1018`) changes from an error page to the refusal mode; say so. "Runs no tick (it has no turns)" is
inexact: it runs the turns already in its inbox, and their reports go to the dead link, which is harmless after F1.
The old transport must live until the accepted one replaces it in `RemoteLobby` and in `GameSession::m_guest` in
the same frame (`MatchPacer` is rebuilt from `m_guest` per call, `game_session.cpp:217-222`, so nothing else holds
it).

**[minor] F12. match-reconnect.md:98-101 — a 10 s guest timeout needs both ENet bounds, and a slice.** ENet times a
peer out once `timeoutMaximum` passes, or `timeoutMinimum` plus the retry limit (`enet.h:2971-2974`). With
`timeoutMaximumMs` left at 30000 (`enet_transport.hpp:34`), the guest times out anywhere between 10 and 30 s. Fix:
set min and max to 10000 on the guest's link. Say whether it applies from `MatchBegin` only (needs a
`Transport::setPeerTimeout`) or to the whole guest link. On the whole link, a host whose loop stalls over 10 s (on
Windows, dragging the window blocks the loop) drops guests out of the lobby and aborts a start. Assign it to 8.8b and
update the `enet_transport.hpp:19-24` comment.

**[minor] F13. match-reconnect.md:136-138 and P3 — "has reconnected" without "lost connection".** With the guest's
10 s against the host's 30 s, the usual return finds the slot still Connected, so the others get 741 with no 739 before
it. Remake always shows 739 first, because it refuses until the server notices the loss (R section 2 step 4). Fix:
when the rebound slot was Connected, broadcast `Lost` then `Returned`. Pin it in the router test.

**[minor] F14. match-reconnect.md:131-133 — the pending-connect timeout comes from the wrong module.**
`kJoinTimeoutMs` is in `game` (`join_flow.hpp:15`), which `host` may not include (overview.md). Fix: a host constant
`kRejoinAnswerMs = 8000` (Remake's `JOIN_TIMEOUT`). Note that a silent connect holds one of the 4 pending ENet peers
(`shell.cpp:878`, `lobby_server.cpp:20`) for 8 s; that is acceptable on LAN, so say so.

**[minor] F15. match-reconnect.md:233-237 — protocol and broadcast ownership across slices.** The `PeerStatus`
broadcast appears in both the 8.8a host sequence and 8.8c. "Protocol 12 if built before release, else 13" has no
meaning here, because every wire change bumps the version. Fix: 8.8a2 defines and sends every new message (including
`DropRequest` and the owner field from F4 if owner question 1 is answered first, else 8.8d bumps to 13). 8.8c only
turns `PeerStatus` into rows on host and guests. 8.8b's done criterion depends on owner question 3 (the timeout): say
which timeout the 40 s test assumes.

**[minor] F16. match-reconnect.md:177-192 — the 8.9 seam is not yet checkable.** Name the concrete surface: the
`Host` accessor for slot state (for example `Host::slotState(hand) -> {Connected, Away, Left}`), the
`PeerStatus{hand, status, owner}` semantics, and the overlay mode enum. State what `endMatch` does with an Away slot
(it closes members only, `peer_router.cpp:130-139`; an Away peer has none, so it is removed from the room as Left).
State that the key lives as long as the room member, is not in any save, and is invalid after the room reopens
unless 8.9 extends it. State that the ring and Away state are not saved. Mark the link to mp-save-lobby.md as not yet
written.

**[minor] F17. match-reconnect.md:72-85 — state the threat model.** `JoinAccepted` travels unencrypted. An on-path
attacker on the LAN who reads it can take a live slot, because the old link is closed at once (P3). That is
proportionate, since encryption is out of scope (network-session.md:400), but say it in one line, so nobody later
mistakes the key for authentication against a sniffer.

## Pin with tests (contract: observable behaviour)

Remake numbers: 3000 ms before each attempt, 8000 ms per attempt with no answer, unlimited attempts, overlay after
`max(10, speed)` missed ticks and Drop after 15 s (both already pinned by 8.2). Keep section 8, with these changes:

- `Host`: rebind raises `ticksDone` to `nextKey` (F1). `nextKey` outside `[ring low, firstOpenKey]` is refused. The
  last intent number covers host-only drops (F6). Ring at most `2 * kMaxInputDelay + 1` and pruned over paced peers
  only (F8). Waiting, speed and desync are resent on rebind (F9).
- Router: cut while gated with every sealed turn delivered, then the match runs on (F1). Old-id `Disconnected` is
  ignored (F10). A dropped key answers `Dropped` after `removePeer` (F10). Lost then Returned for a Connected rebind
  (F13). Pending connect at 8000 ms.
- Determinism: guest hash equals host hash and command logs are equal (F2). Variants: D raised, two cuts, gated cut,
  no intent received before the cut.
- Room: keys from the fixed source, nonzero, distinct, absent from every broadcast (F3).
- Server: owner message on owner change; the new owner's `DropRequest` after 15 s is accepted (F4).

## Checked and sound

T1 over T2 and T3: the gate bounds the gap, and the server keeps no log (`server_match.cpp:178`). G1 keeps Remake's
stall. `TurnInbox::push` refuses duplicates (`turn_inbox.hpp:26-28`). Acks are rebuilt per peer from
`SealedTurn` (`host.cpp:229-238`). The hash ring of 16 x 10 ticks covers a returner at most 65 ticks behind. No `sim`
change and no save change. `HandLeft` only on Drop or Quit keeps ADR-0044's outcome rule. The 4 pending ENet peers
leave room for the returner beside a still-open old link. The pacer holds no transport of its own beyond `m_guest`.

## Open points for the owner

1. G1 makes a dead link stall the match until the host drops it, as in Remake and unlike the 30 s release since
   8.2 (F5). Recommend accepting it as Remake's behaviour.
2. The guest's 10 s timeout for the match only, or for the whole guest link (F12)? Recommend the match only.
