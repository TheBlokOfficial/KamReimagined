# Multiplayer save and the vote to return to the lobby (phase 8, stage 8.9)

Design note for saving a network match, loading it from the lobby, and the players' vote that saves the match and
takes everyone back to the lobby. Inputs: [match-save-lobby.md](../research/kam-remake/match-save-lobby.md) (Remake, "R"
below), [mp-save-resume.md](../research/tech-stack/mp-save-resume.md) (engines), the gap map
[8.9-save-lobby-gap.md](../recon/phase8-recon/8.9-save-lobby-gap.md) with its excerpts
[8.9-save-lobby-excerpts.md](../recon/phase8-recon/8.9-save-lobby-excerpts.md) ("gap" and E1-E9 below),
[match-reconnect.md](match-reconnect.md) (8.8, written in parallel), [multiplayer.md](multiplayer.md),
[network-session.md](network-session.md), [saves.md](../architecture/saves.md),
[ADR-0041](../decisions/0041-match-loop-and-multiplayer.md) and [ADR-0044](../decisions/0044-match-outcome-only-from-sim.md).
Code cited at main `0baf4bb9`.

## 1. Goal and scope

Players can save a network match and continue it later from the lobby, together or with some hands taken by other
people; and the players of a running match can vote to save it and go back to the lobby without anyone leaving the
room. Because 8.8 recovers only a live process, this stage is also the recovery path for a crashed or restarted client
(and for a lost host): the match is saved, everyone returns to a lobby, the restarted player joins it and takes his hand
back, and the match continues from the save. Out of scope: AI slots in a loaded save (phase 10), spectators (a later
stage of phase 8), host migration (ADR-0041 decision 9), a replay viewer (phase 10).

## 2. What Remake does (r16397) and what we keep

Observable facts, all from R:

| Fact | Value | R section |
|---|---|---|
| Who saves | any player or spectator from the in-game menu "Save game"; the match does not stop; a local file written at the clicking peer's own tick | 1 |
| File | folder `SavesMP`; free name, default the map name or the last save name; overwriting asks | 1 |
| Autosave in MP | every 600 ticks by default, on every peer at the same tick (host-issued), newest 5 kept as `autosave`, `autosave01`..., none for a just started game | 1 |
| Load | the host picks map type "Saved" (list from `SavesMP`); an invalid header clears the choice with an error; speed from the save; random team locations off | 2 |
| Slot matching | each human goes by nickname to the hand with the same saved owner; anyone may take any free human hand; the unmatched stay on "Select"; unused slots close | 2 |
| Start | everyone chose a hand and is ready; a saved human need not be present: his hand stays without control and its goals are off for the others | 2 |
| Guests and the file | the host sends name and CRC of the save; a joiner without it downloads it; a different `paused` gives 828 ("might be attempting to cheat") | 2, 3 |
| Vote entry | any non-spectator, in-game menu button 798 with hint 797 in place of "Load"; disabled after the own vote; not on the waiting overlay | 3, 4 |
| Count | `total div 2 + 1` over human slots not dropped; a disconnected but undropped player counts in `total` | 3 |
| Texts | system chat only: 796 "%s voted to return to the lobby (need %s more votes)", 799 "(vote passed)", 800 "The vote to return to the lobby failed"; no panel, no counter | 3 |
| Timeout | 60 s, restarted by every new vote; on expiry the votes reset (800) | 3 |
| Result | every peer saves `paused` at one tick; all land in the lobby, not on the results page; "Saved" with `paused` selected, players re-matched by nickname, disconnected players gone; the host starts it or picks another map; no result, defeat or statistics | 3 |

Kept unchanged: who may save and when, the `SavesMP` folder and the file names (`autosave` rotation of 5 every 600
ticks, `paused`), the "Saved" map type, nickname matching as a default with free choice of any free saved human hand,
the start rules, the vote's entry, voters, threshold, timeout, texts, result and "not an end of match" (no `HandLeft`,
no `Surrender`, no results page). Changed only as proposals in section 7.

## 3. What our code gives and lacks

The single-player save already carries everything a network host holds: world, start snapshot, command log,
controllers and, since container v8, the turns sealed ahead and the waiting intents (`SavedTurns`, E1); a load runs each
turn at its sealed tick (`turn_save.cpp:32-53`). A network match is not saved only because of guards: no save template
with a remote human (`src/game/src/shell.cpp:1380-1382`), none for a guest (`:1132`), and `sealForSave`/`savedTurns`
return early without a `Host` (E2). The lobby's map type radio already has "Saved" (`src/menu/include/kr/menu/lobby_setup.hpp:14`),
listing nothing. Missing: an MP block in the container, a lobby save mode, a start from a world at tick T, any vote, and
a return to the lobby that keeps the guests: `PeerRouter::endMatch` disconnects every handed-over peer (E6). `Host`
sends only newly sealed turns (`src/host/src/host.cpp:219-242`) and has no call to resend a kept one, which decides
variant R below. The dedicated server has scheduler and inbox but keeps no start snapshot or command log (E4).

## 4. Variants for the open choices

All variants: no `sim` change, no world version change, no new dependency, no new graphics.

**Who writes a save.**

| Variant | How | For | Against |
|---|---|---|---|
| W1. Host only | The host writes every save; guests have no Save button | One writer; the host alone holds scheduler and controllers | Guests lose Remake's own saves; ADR-0041 decision 9 (clients save when the host leaves) is not met |
| W2. Every peer at a host-marked tick (Remake) | The host marks a future tick in the turn stream, every peer writes there, hashes compared | Identical world blobs everywhere | The mark is a tick every peer must reach: a drained point that a stalled or away peer blocks, so a vote during a stall waits for a Drop; one more wire field |
| **W3. Host authoritative, every peer writes its own** | The host writes the vote's `paused` at its own tick; every peer writes its manual saves, its autosaves at multiples of 600 ticks (a tick every peer reaches, so no mark is needed and the world blobs equal while the hashes agree) and, on a guest, a save when the host is lost | Meets decision 9 and Remake's guest saves; no drain; any file is a complete save its writer can host | A guest's turns block holds only the turns it received, and it has no AI controller state (none before phase 10, so a guest file restarts controllers fresh) |

Engines: Spring writes per client on a local command; Remake combines host-commanded identical saves with local manual
ones; who writes in 0 A.D. is not established. Since a load sends the world to every guest (below), nobody needs the
same file, which removes W2's only gain. **Recommended: W3.**

**What a save holds at its tick.**

| Variant | How | For | Against |
|---|---|---|---|
| C1. Drained point (ADR-0041 decision 8 as written) | The host stops sealing, every peer reaches tick S, the host saves state only | Empty turns block | A stalled or away peer never reaches S; the vote must wait for a Drop; a stall of D ticks per save |
| **C2. State plus sealed turns** | The host saves at its own tick T: the world with turn T queued, turns T+1 to T+sealedAhead, D and the waiting intents (container v8) | Works during a stall; built and tested for solo; each turn still runs at its sealed tick (gap F1) | Guest intents still in flight are lost (never sealed, as at any Remake save); peers must receive the turns at load (variant R) |
| C3. Command log only, resimulate (OpenRA) | Start snapshot plus log; a load replays from tick 0 | Small file | Load time grows with the match; OpenRA's blocker: every source must map to a stable slot |

0 A.D. and Spring save state; OpenRA chose the log because a state dump was hard to get right, which our full save
visit and hash already solve. **Recommended: C2.** It replaces "drained point" in ADR-0041 decisions 8 and 9; the
stage's ADR records the change.

**How guests get the saved turns at load.**

| Variant | How | For | Against |
|---|---|---|---|
| **R1. In the start message** | `MatchSnapshot` gains the tick and the turns T+1 to T+sealedAhead; a guest loads world and turns together | Atomic; independent of 8.8 | The message grows by at most 32 turns |
| R2. Resend after `MatchBegin` | The host seeds 8.8's turn ring from the save and resends from T+1 | Reuses 8.8's resend | Ties 8.9 to 8.8a; a guest holds a world without turns until the resend |

**Recommended: R1.**

**Matching players to saved hands.**

| Variant | How | For | Against |
|---|---|---|---|
| **M1. Name as default, free choice (Remake)** | A joiner whose name equals a saved owner gets that hand; anyone may take any free saved human hand | Remake; works for a restarted process | A stranger with the name gets the default; the room password and the owner's kick guard it, as for any lobby |
| M2. The 8.8 key | The save stores each hand's key; a returner presents it | Proves the owner | The key lives only in memory (8.8 I1), so the restarted process this stage exists for has none; it would need a key file on disk |
| M3. Host assigns (0 A.D.) | The owner seats each player by hand | No trust in names | A chore at every load and no default; a deviation |

**Recommended: M1.** Peers kept through a vote return need no matching: they stay seated on the hand they played.

**Where the vote starts.**

| Variant | How | For | Against |
|---|---|---|---|
| **E1. In-game menu only (Remake)** | Button 798 in place of "Load" in a network match | Remake; no overlay change | The waiting overlay is modal (`src/game/src/panel_ui.cpp:481`; that the menu cannot open under it is inference), so after a crash the host first drops the away player (15 s), then the vote runs while his hand idles |
| E2. Menu and waiting overlay | A third button in the others' mode of the overlay | A vote during the stall, no Drop needed | Layout change of the 8.2 overlay; a deviation |

None of the engines has a vote flow. **Recommended: E1**; E2 is proposal P4.

**Back to the lobby with the peers.**

| Variant | How | For | Against |
|---|---|---|---|
| **K1. Keep the links** | `endMatch` variant that neither disconnects nor removes the handed-over peers; the room reopens and seats them (gap F5) | No reconnect; peers stay seated; small | Guests need a "back in lobby" message |
| K2. Close and rejoin | Today's `endMatch`, then every guest joins again by address | No new router path | Join check and password again; a stranger can take a slot in between |

**Recommended: K1.**

## 5. Chosen design (recommended)

**Files.** MP saves go to `SavesMP` beside `Saves`, as `.krsave`, so the single-player Load list never shows them and
the lobby's "Saved" list reads only them. Names as Remake: a free name (default the map name or the last save name),
`autosave` with the existing rotation (`src/game/src/autosave.cpp:39-54`), `paused` for the vote's return, overwritten
by the next return.

**Who saves when.**

| Save | Host in a game process | Guest | Dedicated server |
|---|---|---|---|
| Manual, from the in-game menu | at its tick | at its tick | none (no UI) |
| Autosave every 600 ticks | yes | yes | no (question 6) |
| Vote return, `paused` | at its tick T; this is the file the lobby loads | its own, at its own tick | at its tick T |
| Host lost (ADR-0041 decision 9) | n/a | an autosave at its tick | n/a |

A host save calls `sealForSave()` (`Host::sealNow`, then turn T into the world's queue) and `savedTurns()`; a guest
save fills `SavedTurns` from its inbox: the turns it holds after T, `sealedAhead` from its next key, D as `MatchStart`
gave it (a guest does not learn D changes; the loaded match re-evaluates D every 40 ticks), no waiting intents.

**Container v9.** The session block gains an MP block, empty for a solo save: the map key and hash as in `MatchStart`,
the game speed, the state hash of the world at the saved tick, and one row per hand a human played: hand, location,
team, colour, name, and a kind byte (Human now; phase 10 adds AI). The header is unchanged; its `localHand` is the
writer's hand (`kNoHand` on the server). `kSaveContainerVersion` 8 to 9 with a `kContainerVersions` row; the world
version stays. No 8.8 key is saved.

**Setup fields on load** (where AoE II DE restores fail, engines note): the save decides the map, mode, fog (held by
the world, `src/sim/src/world_save.cpp:467`), every hand's location, team and colour, the seed (in the world blob,
`world_save.cpp:160`; `MatchStart.seed` copies it for display), the speed and D (re-evaluated in the match). The lobby
decides only who plays which saved hand and readiness. TODO: check in Remake whether colours and speed stay editable in
a saved-game lobby; until then they are locked.

**Lobby save mode.** The owner picks "Saved" and a save from the list; a file without an MP block or with an
incompatible header clears the choice with an error (TODO: Remake's text id). A new owner request `SetSave` (text = save
name) makes the room load the save's header and session and switch its state: `mapKey`/`mapHash` become the save's map
(so the guests' map check works unchanged), new fields name the save and its tick and list the saved hands (location,
name, team, colour). The rows equal the saved humans, the rest close; a row's location drop-down lists the saved hands
by owner name; a joiner and every row at `SetSave` default to the hand with their name; requests to change team or
colour are refused; random locations are off. Start needs every seated player on a hand and ready; until slice 8.9j it
also needs every saved human hand taken, then Remake's rule allows absent ones. `SetMap` leaves save mode.

**Start from a save.** The host loads the save, recomputes the state hash of the loaded world and refuses the start on
a mismatch, builds `MatchStart` from the save (map, seed, D, speed) and the room's slots (hand = the chosen saved
hand), and packs the save's world blob as the snapshot with its tick T and the turns T+1 to T+sealedAhead (R1). The host
loads that byte string with the same function as every guest (ADR-0043), then `restoreHistory` puts back its start
snapshot, command log and scheduler, so the host's later saves keep the history from tick 0. A guest loads the world,
checks the snapshot's hash at T (today's tick-0 check, generalised), starts its inbox at T+1 (turn T is already queued in
the blob, `turn_save.hpp:11-17`) and pushes the turns; its own log and start snapshot begin at T. Hand-over to `Host`
is as today (`lobby_room.cpp:649-662`). The snapshot of a late match is larger than at tick 0 and still bounded by the
16 MB packet and 64 MB inflate caps (network-session.md section 9 item 8); TODO measure on an hour-long match.

**The vote.** A plain class `ReturnVote` in `host`, owned by `Host`, with no clock of its own (the caller passes the
host's wall time; the host is not sim). Electorate: the humans in the match that are Connected (8.8; until 8.8a: not
lost). `cast(peer, nowMs)` from outside the electorate or a second time is ignored; otherwise the vote is added, the
deadline set to now + 60000 ms, and `needed = total / 2 + 1` computed over the electorate now, counting only yes votes
of its current members. Every cast is broadcast as `VoteState` (voter's hand, votes still needed, Open or Passed);
Passed starts the return. `update(nowMs)` past the deadline broadcasts Failed and clears the votes. The host's own
player votes by an in-process call, as with pause requests; on the server there is no local player. Every peer shows
796, with 799 appended on the deciding vote, and 800 on failure, as rows of the notice list (P1). The menu button (798,
hint 797) replaces "Load" in a network match and is disabled after the own vote until the vote fails. The spectator
rule (spectators vote only when only spectators remain) comes with spectators.

**The return.** On Passed the host, between two frames and without running a tick:

1. holds the match (no tick runs, no turn is sealed);
2. calls `sealForSave()`, builds the container with `savedTurns()` and writes `SavesMP/paused.krsave`; if writing
   fails, the hold ends, the vote counts as failed (800) and the error goes to the log;
3. sends `ReturnToLobby{saveName, tick}` to every handed-over Connected peer;
4. calls `PeerRouter::endMatch(KeepPeers)`: no disconnect and no `removePeer`, only the handed-over list and the `Host`
   pointer cleared (gap F5); rows of Away players are emptied;
5. reopens the room in save mode with every kept peer seated on the hand it played (peer to hand from the match's
   `MatchStart` slots), guests not ready, and broadcasts;
6. closes the match (no results page, no outcome, no statistics) and shows the lobby page.

A guest's `RemoteLobby` takes `ReturnToLobby` as the signal (not a `LobbyStateMsg`, which it applies at any time, E8):
it clears its buffered turns, waiting set and desync state; the shell writes the guest's own `paused`, closes the match
and shows the lobby page from the room state. Turn bundles arriving later are dropped; the host's router already drops
`Intent`, `TickDone` and `StateHash` outside the Match phase (`peer_router.cpp:308-339`). The results page's "Back to
lobby" (phase 7) can use the same `KeepPeers` path with a plain reopen, so guests are no longer disconnected (question 5).

**Crash path end to end.** A guest's process dies: the host sees the peer behind and then Away (8.8); the overlay shows
him; after 15 s the host drops him (`HandLeft`, his hand idles); a player opens the menu and votes; with the others'
votes the host saves `paused` and everyone is in the lobby with the save selected and seated; the restarted player
joins by address, is given his hand by name, everyone readies, the host starts; the match continues at T on every
machine. A lost host: every guest has written its host-lost autosave; one of them hosts a room, picks that autosave, the
others (the old host's player included) join and take their hands by name.

**Dedicated server.** The same `Host`, router, room and `ReturnVote` serve it. The server keeps a copy of the packed
start snapshot before `takeSnapshot()` moves it out (`src/server/src/server_match.cpp:94-96`) and a command log in
`runTick` (`:168-195`), builds header and session from `MatchStart`, and on a passed vote writes `SavesMP/paused.krsave`
and returns with `KeepPeers`; a deserted match keeps today's `endMatch` (`lobby_server.cpp:249`). Its room's "Saved"
list holds only that `paused`, since the owner is a guest and cannot browse the server's disk (question 6). A server
crash is covered by the guests' host-lost saves.

**Protocol** (`kProtocolVersion` up by one in each slice that changes the wire, counting on from 8.8a's 12; new
alternatives appended after 8.8's, so wire slices of the two stages are built one after another):

| Message | Direction | Fields | Meaning |
|---|---|---|---|
| `VoteReturn` | guest to host | none | a yes vote; there is no "no" |
| `VoteState` | host to all Connected | `hand` u8, `needMore` u8, `outcome` u8: `Open`, `Passed`, `Failed` | drives 796, 799, 800 |
| `ReturnToLobby` | host to all Connected | `saveName` string, `tick` u64 | the match ends into the lobby; the room state follows |
| `LobbyRequestKind::SetSave` | owner to host | text = save name | enter save mode |
| `LobbyState` (changed) | host to all | + `saveName`, `saveTick`, `savedHands[]{location, name, team, color}` | empty save name: a map |
| `MatchSnapshot` (changed) | host to each guest | + `tick` u64, `turns[]{key u64, commands}`; `stateHash` is the hash at `tick` | `tick` 0 and no turns: a map start |

**Determinism.** Nothing new enters the world: the MP block, the lobby fields, the vote and its wall-clock deadline
are outside the world blob and the state hash. A save at T holds the world with turn T queued and the sealed turns after
it, so each turn runs at the tick it was sealed for (gap F1). The state hash of the world at T is stored in the save,
recomputed by the host at load (a mismatch refuses the start) and checked by every guest after loading the snapshot.
Every peer loads the same bytes, so a divergence a guest had before the save cannot carry over. Waiting intents come
back with `kNoSeq` (E1). The 10-tick hash compare resumes after load with an empty ring.

## 6. Seam with 8.8 (return to the match)

Section 6 of [match-reconnect.md](match-reconnect.md) states what 8.8 provides and requires. Point by point:

- **(a) A vote counts Connected humans only; Away humans neither vote nor block.** Taken as the electorate above. It
  differs from Remake, where a disconnected but undropped player counts in `total` (R section 3): **conflict C1**.
  Under E1 it matters only for a vote opened before a peer went Away, since a stall shows the modal overlay. Proposed
  resolution: keep 8.8's rule as deviation P3 (question 3); Remake's rule would only add a Drop before the vote passes.
- **(b) The drained-point save waits only for Connected peers.** With C2 there is no drained point: the host saves at
  its own tick whatever its peers do, so neither of 8.8's two options (drop Away peers first, or save without them and
  seat them as returners) is needed; Away rows are emptied at the return and their players join like a restarted one.
  **Conflict C2**: ADR-0041 decisions 8 and 9 still say "drained point"; resolved by this stage's ADR ("Changed by").
- **(c) A returner whose match went back to the lobby gets `RejoinRefused{NotInMatch}`.** Kept: his 8.8 overlay ends on
  the error page, and he joins the room by address like anyone (question 7).
- **(d) Overlay buttons only in the others' mode.** E1 adds none; if the owner picks E2, the button goes beside Quit and
  Drop in the others' mode only.
- **What 8.9 needs from the 8.2/8.8 state.** The slot state per peer on the host (Connected, Away, Left) for the
  electorate and for emptying rows at the return; Drop as built (final for the match, not for the save: a dropped
  player may take his saved hand in the next lobby). The 8.2 wait overlay, its countdown and Drop are unchanged.
- **Host lost.** 8.8 sends a guest whose host link timed out into Reconnecting; the guest's host-lost autosave is
  written on entering Reconnecting and on the 610 path (host left on purpose). **Conflict C3** only in timing: a save
  is written even when the reconnect then succeeds; harmless, it is one autosave in the rotation.

**Order.** Slices of both stages that touch the same files run one after another: `net/message.hpp` (8.8a, 8.8d, 8.9c,
8.9d, 8.9e1, 8.9f), `host/peer_router.*` (8.8a, 8.8c, 8.8d, 8.9e1, 8.9f), `host/lobby_room.*` (8.8a, 8.9c, 8.9g),
`game/remote_lobby.*` and the guest part of `game/shell.cpp` (8.8b, 8.9f, 8.9h), `game/panel_ui.*` (8.8b, 8.9e2),
`server/*` (8.8d, 8.9i). So 8.9a and 8.9b may run before or beside 8.8; 8.9c to 8.9g come after 8.8a; 8.9e2 and 8.9h
after 8.8b; 8.9i after 8.8d.

## 7. Player-visible deviations to propose (the owner decides)

- **P1.** The vote's lines 796, 799 and 800 appear as notice rows, as 8.8's P1 (no in-match chat).
- **P2.** Guests need no copy of the save: the host sends the world at load. No CRC compare, no download of the save,
  no message 828.
- **P3.** Away players (link lost, not dropped) are outside the vote's `total`; Remake counts them (conflict C1).
- **P4.** Only if E2 is chosen: a vote button on the waiting overlay.
- **P5.** The results page's "Back to lobby" keeps the guests in the room (today they are disconnected; Remake has no
  such button).
- **P6.** A passed vote returns at once, also while a peer stalls the match; Remake waits until every peer reaches the
  save tick, so a peer that never comes blocks the return until dropped (R section 4, inference there).
- **P7.** On a dedicated server the "Saved" list offers only the server's own `paused` (R has no finding for servers).

## 8. What to pin with a test

Network, lobby and save tests, not scenario files: nothing here is sim behaviour (ADR-0017). Numbers from the original:
600 ticks between autosaves and 5 kept, majority `total / 2 + 1`, 60000 ms vote timeout restarted by each vote, texts
796-800, the file name `paused`.

- **Save round trip (critical).** A v9 container with an MP block of 2 and of 12 hands writes and reads back equal;
  the container fingerprint test gets the v9 row; a v8 file loads as `Incompatible`; a solo save has an empty block.
- **Determinism (critical).** Host and guest over loopback, D = 3, intents in flight both ways: the host saves at tick T
  with sealed turns ahead, (1) once while gated by the guest and (2) once ungated; the match then runs 600 ticks. Then
  the save is loaded through the lobby start with the guest: the guest's and host's hashes agree every 10th tick and
  equal those of an uninterrupted run with the same intents at the same keys; every sealed turn after T is applied
  exactly once. The same for a guest-written save (its turns block from the inbox) loaded by that guest as host. A
  stored hash that does not match the loaded world refuses the start.
- **Vote rules.** Needed votes for electorates of 1 to 8 (1, 2, 2, 3, 3, 4, 4, 5); a vote from outside the electorate
  or a second one is ignored; an Away voter's yes no longer counts; the deadline restarts on each vote and expires at
  60000 ms with `Failed` and cleared votes (injected clock).
- **Return.** With `KeepPeers` no peer is disconnected or removed; each guest gets `ReturnToLobby` and then a room state
  in save mode with itself seated on its hand and not ready; stale `TickDone` and `Intent` after the return are dropped;
  a failed write keeps the match and fails the vote.
- **Lobby save mode.** `SetSave` builds rows from the saved humans; a joiner named as a saved owner gets that hand; a
  free saved hand can be taken; team and colour requests are refused; `SetMap` leaves save mode; Start is refused while
  a seated player has no hand.
- **Codec.** Round trip and bounds of the new and changed messages; the protocol version.

## 9. Slices

Thin path first: the host saves a network match and the same players continue it from the lobby (8.9a-d); the vote and
the return keeping the peers deepen it (8.9e-g). Sizes are `read/write` lines from the gap map (section 4 and 6) or the
orchestrator's estimate marked "est."; opus slices are doubled (contract, Sizing for opus).

| Slice | Goal | Spec | Files likely touched | Tests | Done when | Model, size |
|---|---|---|---|---|---|---|
| **8.9a** container v9 | MP block in the session; `SavesMP` folder in the options | Container v9, Files | `content/save_file.hpp`/`.cpp`, `tests/content/save_file_test.cpp`, `game/application.hpp`, `app/src/main.cpp`, `docs/architecture/saves.md` | save round trip rows | v9 round trip and fingerprint row pass; saves.md describes v9 | opus, 1200/300 |
| **8.9b** host saves an MP match | Save template with remote humans on the host; manual save and autosave into `SavesMP`; MP block and stored hash filled | Who saves when (host column) | `game/shell.cpp` (`:1380-1382`, `currentSave`, `matchSave`), `game/game_session.*` (`sealForSave` while gated), `game/match_screen.cpp` | determinism rows (1) and (2) up to the save, and continuing after it | in a two-process match the host's Save button writes a file to `SavesMP`, the match goes on without a desync | opus, 900/300 |
| **8.9c** lobby save mode | "Saved" lists `SavesMP`; `SetSave`; rows, name default, locked team and colour; Start refused in save mode | Lobby save mode, Protocol | `net/message.hpp`, `net/src/message.cpp`, `host/lobby_room.*`, `menu/lobby_setup*`, `menu/lobby_page.cpp`, `game/shell.cpp` (save list), tests in `tests/host`, `tests/net`, `tests/menu` | lobby save mode rows, codec | the host picks a save, a guest sees the saved names and is seated on his hand by name | opus, 1000/400 (est., half of gap S3) |
| **8.9d** start from a save (thin path complete) | Snapshot at T with turns; host and guest load; hash check; guest inbox at T+1 | Start from a save, Determinism | `net/message.hpp` (`MatchSnapshot`), `host` snapshot conversion, `host/lobby_room.cpp` (start in save mode), `game/shell.cpp` (`startMatch`), `game/guest_start.cpp`, `game/game_session.*` | determinism load rows, codec | two processes: host saves, both leave, the host hosts the save, the guest joins and takes his hand, both play 5 minutes without a desync | opus, 1000/400 (est., half of gap S3) |
| **8.9e1** vote logic and wire | `ReturnVote` in `Host`, `VoteReturn`, `VoteState`, router branch | The vote, Protocol | `host/return_vote.*` (new), `host/host.*`, `host/peer_router.cpp`, `net/message.*`, `tests/host`, `tests/net` | vote rules, codec | votes counted on the host and broadcast; a passed vote is logged | opus, 1000/600 |
| **8.9e2** vote UI | Menu button in place of "Load" in network matches, disabled after the own vote; notices 796, 799, 800 | The vote (texts, button) | `game/panel_ui.*`, `game/match_screen.*`, `game/remote_lobby.*` (take `VoteState`) | none beyond e1 (UI) | every player sees the vote lines; the button greys after voting | sonnet, 450/200 |
| **8.9f** return keeping peers | `endMatch(KeepPeers)`, `ReturnToLobby`, guest return in `RemoteLobby` and the shell; results page "Back to lobby" uses it if question 5 is yes | The return (steps 3-6), K1 | `host/peer_router.*`, `host/lobby_room.cpp` (reopen keeps seats), `game/remote_lobby.*`, `game/shell.cpp`, `server/src/lobby_server.cpp` (keep `Close` for deserted), `tests/host`, `tests/game` | return rows | the host's "Back to lobby" from results brings the guest to the lobby, still seated | sonnet, 450/200 |
| **8.9g** vote return with `paused` | On Passed: hold, save `paused`, return in save mode with kept peers seated, Away rows emptied | The return (steps 1-2, 5), Crash path | `game/shell.cpp`, `game/game_session.*`, `host/lobby_room.*`, `tests/game` | return rows with a save; determinism load after a vote return | the crash path of section 5 works on two processes with the guest killed | opus, 900/400 |
| **8.9h** guest saves | Guest manual save, autosave, own `paused`, host-lost autosave | Who saves when (guest column), seam host lost | `host/turn_save.*` (inbox writer), `game/game_session.*`, `game/shell.cpp`, `game/match_screen.cpp` | determinism row for a guest-written save | a guest's file hosts and continues the match after the host was killed | opus, 1000/400 (est.; map first) |
| **8.9i** dedicated server | Kept start snapshot and log, server save writer, vote and `KeepPeers` return on the server, `paused` in its room | Dedicated server | `server/server_match.*`, `server/lobby_server.cpp`, `tests/server` | vote and return rows on a server match | a server match votes back to the lobby and continues from `paused` | opus, 800/400 |
| **8.9j** absent saved humans | Start with saved human hands untaken, Remake's rule | Lobby save mode (start) | ? (map first: the goal change at load is world state) | ? | a save of 3 starts with 2 players | opus, ?/? |

Order: 8.9a, 8.9b, 8.9c, 8.9d; then 8.9e1, 8.9e2, 8.9f, 8.9g; then 8.9h, 8.9i, 8.9j. Cross-stage order in section 6.
8.9h and 8.9j need a mapping before they head the queue (contract, Mapping).

## 10. Open questions for the owner

1. **Who writes saves (W3).** Every player writes his own manual saves and autosaves, and guests write one when the host
   is lost; the host's file is the one a vote return loads. Recommended: yes.
2. **Save without a drained point (C2).** The host saves at its own tick with the turns already sealed, so a vote passes
   also during a stall; ADR-0041 decisions 8 and 9 change. Recommended: yes.
3. **Away players outside the vote (P3, 8.8 seam a).** Recommended: yes, to agree with 8.8; Remake counts them.
4. **Vote button on the waiting overlay (E2, P4).** Recommended: no, as Remake; reconsider once the crash path has been
   played.
5. **Results "Back to lobby" keeps the guests (P5).** Recommended: yes; it is the same return without a save.
6. **Dedicated server saves (P7).** Only the vote's `paused`, no server autosave, nothing else loadable from its disk.
   Recommended: yes; the guests' host-lost saves cover a server crash.
7. **A live-process returner after a vote return.** Refused as 8.8 specifies, then he joins the room by address.
   Recommended: yes; seating him in the lobby directly can come later.
