# Review: multiplayer save and the vote to return to the lobby (stage 8.9)

Target: `docs/design/mp-save-lobby.md` (uncommitted draft), against the Remake note
`research/kam-remake/match-save-lobby.md`, the engines note `research/tech-stack/mp-save-resume.md`, the gap map
`8.9-save-lobby-gap.md` with its excerpts (both removed at the close of phase 8), ADR-0041, ADR-0044, multiplayer.md, network-session.md,
saves.md and the code at `0554b79d` (same code as `0baf4bb9`). The seam is checked against
`docs/design/match-reconnect.md` as it stands in the working tree (under revision) and its review.

Verdict: **adopt with fixes.** W3, C2, R1, M1, E1 and K1 are the right choices. C2 holds: `sealForSave` on a gated
host is safe. The host has already sealed turn T (`seal()` runs before the gate, `game_session.cpp:107-110`), taking
it into the world leaves `TurnInbox::ready(T)` true (`turn_inbox.cpp:28-30`), and the gate still holds the tick. The
crash path works end to end once F1 is fixed. Three defects would make files unloadable or hang a guest (F1-F3),
and the save-mode lobby slice is too large (F4). Settle these before the ADR.

## Findings (most severe first)

**[major] F1. mp-save-lobby.md:166-170 and :227 (`MatchSnapshot.turns[]`): a guest stalls on the first empty saved
turn.** `saveTurns` keeps only turns with commands (`turn_save.cpp:17-21`). The host rebuilds the empty ones from
`sealedAhead` (`restoreTurns`, `turn_save.cpp:42-51`). If the host packs `save.turns.sealed` into the snapshot, the
guest's inbox has no bundle for an empty key K. `ready(K)` is then false for good, and `Host::seal` never sends
K, because it sends only newly sealed turns (`host.cpp:219-242`). So the match hangs on the first tick after T
without commands, whenever D is 3 or more. Fix: in Start from a save and in the Protocol table, the host sends one
entry for every key T+1 to T+sealedAhead, empty ones included, taken from its restored inbox (`keptBundles()`). The
codec bounds the list to `kMaxSavedTurnDelay - 1` entries with keys `T+1, T+2, ...` and no gap. The guest refuses
anything else with `Decode`. Add to section 8 Determinism: "D = 3, one intent sealed at T+2 only, the guest runs
past T+1".

**[major] F2. mp-save-lobby.md:139-141 (guest save) and :319 (8.9h): a guest's turns block can make a file the loader
rejects.** (1) `decodeTurns` refuses `sealedAhead >= kMaxSavedTurnDelay = 32` (`save_file.cpp:337-338`). A guest can be
D ticks behind the host, which has sealed through its tick + D - 1. The guest then holds up to 2D - 1 turns, so above
31 once D > 16 (`kMaxInputDelay = 32`, `message.hpp:56`). (2) If the guest saves without first taking turn T into its
world, and its inbox holds T, `saveTurns` writes key T into `sealed`, and `loadSave` returns `Corrupt`
(`sealed.front().tick <= tickCount`, `save_file.cpp:482`). If the writer skips key T instead ("the turns it holds
after T"), turn T's commands are silently lost. (3) A guest may not hold turn T at all, for example after a host lost
mid-turn, or when the guest is ahead of the host during a host pause. Fix in the Who saves when paragraph: a guest save
first takes turn T into its world when its inbox holds it (as `sealForSave` does with `enqueueDueTurn`). Without turn
T it saves the world as is, and the loaded match runs tick T with no commands, the same on every peer. Container v9
raises the `sealedAhead` bound to `2 * kMaxInputDelay` (`save_file.cpp:337-338`, `save_file.hpp:120-131`) and the
codec bound of F1 with it. Test rows: a guest 20 ticks behind at D = 20 writes a file that loads, and a guest holding
turn T loses none of its commands.

**[major] F3. mp-save-lobby.md:146 and :210-213 (dedicated server save): `localHand = kNoHand` makes the file
`Corrupt`, and the server save skips the queued-turn rule.** `decodeHeader` and `decodeSession` read `localHand`
bounded to `kMaxPlayers - 1 = 26` (`save_file.cpp:126`, `:208`), while `kNoHand` is 255 (`command.hpp:290`). So every
server `paused` fails to load. The server also has no `sealForSave`: written straight from `m_host` and `m_inbox`,
turn T stays in `sealed` and the file is `Corrupt` (F2 point 2). Fix: v9 adds a `kNoHand` value to the header and
session readers (allowed only with a non-empty MP block), and section 5 says so. Before `saveTurns`, the server runs
`sealNow(T)`, `m_inbox.receive(observer)` and `take(T)` into the world (`server_match.cpp:98-121` order). Keep the
inflated `loaded.worldBytes` (`server_match.cpp:62`) as the start snapshot, not the deflated `m_snapshot`: saves.md
defines the block as raw `saveWorld` bytes. Test: a server-written container round-trips through `loadSave`.

**[major] F4. mp-save-lobby.md:313-314 (8.9c, 8.9d): the save-mode slices span four modules, are estimated, and are
not mapped.** 8.9c touches the codec (`LobbyState`, `SetSave`), the room (save mode, rows, name default, refusals),
the menu (Saved list, row drop-downs) and the shell (reading `SavesMP`), with tests in three folders. That breaks "a
slice is small and stays in one subsystem", as 8.8a did (8.8 review F7). 8.9d loads a save into a network start, which
makes it a save slice under the contract's Mapping rule. Its size is "est., half of gap S3", although the gap map
lists the start path and `guest_start.cpp` as unread. 8.9f also omits `net/message.*` from its files, though it adds
`ReturnToLobby` (section 6 lists it), and its done criterion depends on owner question 5. Fix: split 8.9c into
**8.9c1** wire and room (`SetSave`, `LobbyState` fields, save-mode rows; tests in `tests/net` and `tests/host`) and
**8.9c2** menu and shell (Saved list, picking, row UI). Mark 8.9a, 8.9b and 8.9d "map first" beside 8.9h and 8.9j.
Add `net/message.*` and `tests/net` to 8.9f. Give 8.9f a done criterion that does not hinge on question 5: a router
test where `endMatch(KeepPeers)` leaves a guest connected and seated, plus a dev path.

**[minor] F5. mp-save-lobby.md:161-162: until 8.9j, a save with a departed human can never start.** The MP block saves
"one row per hand a human played", and Start needs every saved human hand taken. Scenario: three players, one quits
(`Surrender`, Lost) or is dropped and never returns, then a crash and a vote. `paused` has three human rows and only two
players. Fix: either exclude hands whose outcome is not Playing from the required rows now, or state in section 9 that
this case waits for 8.9j. Also say what happens on `SetSave` to seated players beyond the saved rows. Remake closes
unused slots, but the note does not say whether extra players are moved or the request is refused.

**[minor] F6. mp-save-lobby.md:60 and :321 (8.9j): "no `sim` change" does not hold for absent hands.** Remake turns the
absent hand's goals off for the others (R section 2, Observable). Goals are evaluated in the sim, so 8.9j needs world
state, a world version bump and a scenario test (ADR-0017). Fix: scope the section 4 line to 8.9a-8.9i, and mark 8.9j
as a `sim` slice.

**[minor] F7. mp-save-lobby.md:143-145 and :229-233: the stored hash and the setup fields need exact sources.** (1) The
stored hash must be `hashState` of the world as written, with turn T queued (`sealForSave`). It is not the 10-tick ring
value, which excludes T's commands. (2) `StartSnapshot` needs `mode`, `playerColors` and `startTiles`
(`start_snapshot.hpp:29-38`). The note names no source for the start tiles: a save holds a camera, not
`CENTER_SCREEN` tiles. Name one, for example the map's centre screens read by the host. (3) `LobbyRoom::start` draws D
from RTT (`lobby_room.cpp:512-515`), and `loadGuestStart` refuses a snapshot whose D differs from the start's
(`guest_start.cpp:32-35`). State that in save mode the room puts the save's D into `MatchStart`, and that the host
restores the scheduler with that same D. (4) Keep file reading out of `LobbyRoom`: the shell or the server reads the
save and passes a parsed description to the room.

**[minor] F8. mp-save-lobby.md:174-178: the vote is not rechecked when the electorate shrinks.** `needed` is computed
only on `cast`. Scenario: four players, two yes votes (need 3), then one player is dropped. Two of three now pass, but
nobody casts again, so the vote fails after 60 s. Fix: `ReturnVote::recount(nowMs)` on every slot-state change
(Drop, Away, Left), which can pass the vote without restarting the deadline. Mark it as our rule, because Remake's
behaviour is not in R. Define the electorate as `Host::humanCount(nullptr)` semantics: hand set, not Left. This
includes the in-game host's own player and excludes the server observer.

**[minor] F9. mp-save-lobby.md:41 and :135 (autosave): the tick-0 autosave runs in network matches.** `MatchScreen`
autosaves at tick 0 (`match_screen.cpp:169-172`). Once 8.9b gives the MP host a template, a new network match writes
`autosave` at once. The note keeps Remake's "none for a just started game" (R section 1). Fix: 8.9b skips the tick-0
autosave in a network match, with a test.

**[minor] F10. mp-save-lobby.md:155-156: a remote room owner has no list to choose from.** `SetSave` carries a name
from the host's disk. A guest made owner by `Promote` on an in-game host, or the owner on a server, cannot browse that
disk. After a vote return the room opens with `paused` selected, but a later `SetMap` cannot be undone. Fix: `LobbyState`
carries the names the host offers (server: `paused` only, P7), or `SetSave` is accepted only from the local owner. Until
8.9i, `LobbyServer` refuses `SetSave`, because `server_match.cpp:60-70` would start the map.

**[minor] F11. mp-save-lobby.md:286-291: the determinism test compares against an impossible run.** An uninterrupted
run applies guest intents still in flight at T. The loaded run never sees them (the note says they are lost). This is
the same flaw as 8.8 review F2. Fix: assert that host and guest hashes agree every 10th tick, that the loaded world's
hash equals the stored one, that turn T's commands run once (from the blob) and turns T+1 to T+sealedAhead once each,
and that the reference run gets exactly the host's logged turns from T. Add a case with an empty sealed-ahead turn
(F1).

**[minor] F12. mp-save-lobby.md:166-170: the loaded host stalls one round trip at T.** `Host::addPeer` sets
`ticksDone = 0` (`host.cpp:19-26`), and at T > D, `mayRun(T)` waits for a report of at least T - D. It does not
deadlock, because guests run T from their queue and report, but it is a needless stall. Fix: register peers with the
start tick (`addPeer(..., ticksDone = T)`) in `handOver` for a save start.

**[minor] F13. Documents the note changes are not listed.** W3 contradicts multiplayer.md:217 ("the host writes") and
:224 ("Client autosave is off in network matches"), and C2 contradicts :219-222 and :282. ADR-0041's "Alternatives
considered" rejects "a sealed bundles block in the save", which container v8 already has. Fix: add a "Decisions this
changes" paragraph, as 8.8 did, covering ADR-0041 decisions 8-9 and that alternatives line, and multiplayer.md
:217-226 and :282, for doc-writer after the ADR.

## Seam with 8.8

Compared: mp-save-lobby.md section 6 with match-reconnect.md section 6 (working tree) and the 8.8 review.

| # | Topic | Disagreement | Fix in 8.8 | Fix in 8.9 |
|---|---|---|---|---|
| S1 | Drained point | 8.8 :264-266 (b) still requires a drained-point save that "drops Away peers first or saves without them and seats them as returners". 8.9 chose C2, with no drain and Away rows emptied at the return. | Rewrite (b): "8.9 saves at the host's own tick (no drained point); Away rows are emptied at the return; their players join the lobby by address." | none |
| S2 | Away / Left in the vote | They agree: Away neither votes nor blocks. 8.9 says "until 8.8a: not lost", but 8.8a is now split. 8.9 reads state "per peer", while 8.8 offers `Host::slotState(hand)`. | none | "until 8.8a1"; the electorate is read through `slotState(hand)`, and `ReturnVote` maps peer to hand through `Host`. Recount on each state change (F8). |
| S3 | Wait overlay and Drop | They agree: no new button (E1), and the countdown and Drop are unchanged. The 8.9 crash path assumes a Drop on a Connected-but-silent peer at 15 s, before the host's 30 s timeout makes him Away. That works (`dropPeer`). | none | State it in the crash path: the drop usually happens while the slot is still Connected. On a server it needs 8.8d's owner Drop. |
| S4 | Drop state across the return | 8.8 keeps Left keys in a per-match key table until `endMatch`. With K1 the room members and their keys survive the return, and 8.8 F16 asks 8.9 to say what happens to the key. | Say that the key table is rebuilt from the room at each `MatchBegin` and cleared by both `endMatch` variants. | State that `endMatch(KeepPeers)` keeps members' keys, clears the match key table, and empties Away rows through `removePeer`. A late Away retrier gets `NotInMatch` in Lobby, or `Unknown` once the loaded match runs; both end on 756 + 742. |
| S5 | Owner | 8.8 passes the owner to the next human when the owner goes Away (`PeerStatus.owner`). 8.9 does not say who owns the reopened room. | none | The reopened room keeps the current owner, and an emptied Away row does not take it back. |
| S6 | Slice order | 8.9 orders against "8.8a", which is now 8.8a1 (Host) and 8.8a2 (wire, router). 8.8 :313-314 puts "8.9 slices that touch the overlay or the slot states" after 8.8b. 8.9 puts 8.9c-8.9g after 8.8a, and lets 8.9b run "beside 8.8", although 8.9b and 8.8b share `game_session.*`, `match_screen.*` and `shell.cpp`. 8.9f shares `remote_lobby.*` and the guest part of `shell.cpp` with 8.8b, but has no order against it. | Replace the line with "8.9 slices reading slot states come after 8.8a1 (8.9e1) or 8.8a2 (8.9g, Away rows); those touching the overlay, `remote_lobby` or the guest shell come after 8.8b". | 8.9b runs before or after 8.8b, never beside it. 8.9f comes after 8.8b. The wire slices (8.9c1, 8.9e1, 8.9f) come after 8.8a2. |
| S7 | Protocol numbering | 8.9 counts "from 8.8a's 12" and appends "after 8.8's" alternatives. 8.8 :311 may add `DropRequest` in 8.8d (protocol 13) after 8.9's wire slices, which breaks "appended after 8.8's". | Put `DropRequest` in 8.8a2 (review F15). | "Up by one per wire slice, from the version on `main`; alternatives appended at the end at build time." |
| S8 | Host lost | 8.8 Kicked leads to refusal, Closed to 610, TimedOut to Reconnecting. 8.9 writes the host-lost autosave on Reconnecting and on 610. That agrees, but the save can lack turn T (F2 point 3). | none | Specify the guest save without turn T (F2), and that the refusal path writes no host-lost save. |
| S9 | Stale text | 8.8 :16 says mp-save-lobby.md is "not yet written". | Drop "not yet written". | none |

## Pin with tests (contract: observable behaviour)

Remake numbers stay as in section 8: 600 ticks and 5 kept, `total / 2 + 1` (1, 2, 2, 3, 3, 4, 4, 5), 60000 ms
restarted by each vote, texts 796-800, file `paused`, no autosave at tick 0 of a network match (F9). Add these rows:
all sealed-ahead keys arrive, empty ones included (F1); guest saves that load (F2); server saves that load (F3); a
recount on a drop (F8); the corrected determinism assertion (F11).

## Checked and sound

C2 on a gated host (above). `restoreTurns` with `TurnInbox(T+1)` plus turn T in the blob, so no turn is lost or doubled
on the host. `PeerRouter::endMatch` disconnects and removes every handed-over peer (`peer_router.cpp` per E6), and
`lose` removes a dropped peer from the room (`peer_router.cpp:235-259`), so K1's `KeepPeers` is the needed change.
`serviceGuestMatch` polls `RemoteLobby` during the match but discards its events (`shell.cpp:1006-1019`), so
`ReturnToLobby` needs an accessor read there, as 8.9f plans. `guest_start.cpp` checks D, mode and map against the
start and needs the map file for the look, so map mode and hash in save mode must come from the save, as the note says.
The waiting overlay is modal with two buttons (`panel_ui.cpp:461-482`). The "Saved" map type exists
(`lobby_setup.hpp:14`). `Host::humanCount` skips lost peers (`host.cpp:252-259`).

Not verified (budget): `peer_router.cpp:308-339` (taken from excerpt E6), `autosave.cpp:39-54`, `remote_lobby.cpp`
beyond E8, `lobby_room.cpp` reopen and handOver beyond E6.
