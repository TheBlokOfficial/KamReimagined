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

**Decisions this changes.** W3 and C2 (section 4) contradict accepted text. After the ADR, doc-writer updates:

- ADR-0041 decisions 8 and 9 get a "Changed by" line: a save is taken at the writer's own tick with the turns sealed
  ahead (C2), not at a drained point, and every peer writes its own saves (W3). Its "Alternatives considered" line
  rejecting "a sealed bundles block in the save" is outdated: container v8 already has that block.
- multiplayer.md "MP save" (:217-226: "the host writes", the drained point, "Client autosave is off in network
  matches") and :282 (the host-lost save "at a drained point").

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

All variants, for slices 8.9a to 8.9i: no `sim` change, no world version change, no new dependency, no new graphics.
Slice 8.9j is a `sim` slice (section 9).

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
| **R1. In the start message** | `MatchSnapshot` gains the tick and the turns T+1 to T+sealedAhead; a guest loads world and turns together | Atomic; independent of 8.8 | The message grows by at most 63 turns |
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

A host save calls `sealForSave()` (`Host::sealNow`, then turn T into the world's queue) and `savedTurns()`. A guest
save first takes turn T into its world when its inbox holds it (as `sealForSave` does with `enqueueDueTurn`), so key T
never reaches the `sealed` list (`loadSave` refuses it as `Corrupt`, `src/content/src/save_file.cpp:482`) and its
commands are not lost. It then fills `SavedTurns` from its inbox: the turns it holds after T, `sealedAhead` from its
next key, D as `MatchStart` gave it (a guest does not learn D changes; the loaded match re-evaluates D every 40 ticks),
no waiting intents. A guest without turn T (the host was lost mid-turn, or the guest is ahead of a paused host) saves
the world as is, and the loaded match runs tick T with no commands, the same on every peer. A guest up to D ticks
behind holds up to 2D - 1 turns, hence the v9 bound below.

The tick-0 autosave (`src/game/src/match_screen.cpp:169-172`) is skipped in a network match (Remake: none for a just
started game).

**Container v9.** The session block gains an MP block, empty for a solo save: the map key and hash as in `MatchStart`,
the game speed, the stored state hash, and one row per hand a human played: hand, location, team, colour, name, a
kind byte (Human now; phase 10 adds AI) and an in-match flag. The flag is set when, at T, the hand's outcome is Playing
(`World::handOutcome`) and its human has not departed. A departed human is one whose hand got a `HandDropped` event in
the writer's match. A hand of a loaded save that nobody took keeps its row with the flag clear. The rows are those of
the match's `MatchStart` human slots plus such carried-over rows. The stored hash is `hashState` of the world as
written, with turn T queued; not the 10-tick ring value, which excludes T's commands. The header layout is unchanged;
its `localHand` is the writer's hand, `kNoHand` on the server: the v9 header and session readers accept `kNoHand`
(today bounded to `kMaxPlayers - 1`, `save_file.cpp:126`, `:208`) only with a non-empty MP block. The turns block's
`sealedAhead` bound rises from 32 to 64 (`2 * kMaxInputDelay`; `save_file.cpp:337-338`,
`src/content/include/kr/content/save_file.hpp:120-131`), because a guest holds up to 2D - 1 turns; the delay D itself
stays bounded by `kMaxSavedTurnDelay` (32), so v9 adds a separate constant for the `sealedAhead` bound (for example
`kMaxSavedTurnsAhead = 2 * kMaxSavedTurnDelay`). `kSaveContainerVersion` 8 to 9 with a `kContainerVersions` row; the
world version stays. No 8.8 key is saved.

**Setup fields on load** (where AoE II DE restores fail, engines note): the save decides the map, mode, fog (held by
the world, `src/sim/src/world_save.cpp:467`), every hand's location, team and colour, the seed (in the world blob,
`world_save.cpp:160`; `MatchStart.seed` copies it for display), the speed and D (re-evaluated in the match). The lobby
decides only who plays which saved hand and readiness. The lobby displays the saved speed, teams and colours with
their controls disabled. During the resumed match, the usual [multiplayer speed controls](deviations.md#d100) apply.

**Lobby save mode.** The host offers a list of save names, carried in `LobbyState` so that any owner can choose,
also a guest made owner by `Promote` or the owner of a server room, who cannot browse the host's disk. An in-game host
offers the `SavesMP` files whose header and session read without error and have a non-empty MP block, newest first, at
most 64. It builds the list when the room opens and again after each save it writes. A dedicated server offers only its
`paused`, when it exists (P7). Until 8.9i the server offers nothing, so it refuses every `SetSave`: its match start
would start the map (`server_match.cpp:60-70`). The owner picks "Saved" and a name from that list and sends the owner
request `SetSave` (text = save name). The room accepts it only from the owner and only for an offered name, and refuses
it while more humans are seated than the save has rows. It does not read the file: the shell (on a server, the server)
reads the save's header and session and passes a parsed description to the room. A file that now fails to read, or has
no MP block, leaves the room as it was and is dropped from the offered list. A local owner gets the localized error
line `data::kTextSaveUnreadable` (10004). In save mode `mapKey`/`mapHash` identify the save's map for the guests' map
check, and new fields name the save and its tick and list the saved hands (hand, location,
name, team, colour, in-match flag). The rows equal the saved hands, the rest close; AI slots close too (no AI in a
loaded save before phase 10). A row's location drop-down lists the saved hands by owner name. A joiner and every seated
player at `SetSave` default to the hand saved under their name, else to none ("Select"). Anyone may take any free saved
hand; requests to change team or colour are refused; random locations are off. Start needs every seated player on a
hand and ready, and at least one human; no saved hand is required (Remake's rule). At start the host issues
`HandAbsent` for every saved hand nobody took, and the resumed match's saves keep such a hand as a row that is not in
the match, so a later resume can seat a player on it. `SetMap` leaves save mode.

**Start from a save.** The host loads the save, recomputes the state hash of the loaded world and refuses the start on
a mismatch, builds `MatchStart` from the save (map, seed, D, speed) and the room's slots (hand = the chosen saved
hand), and packs the save's world blob as the snapshot with its tick T and the saved turns (R1). D in save mode is the
save's, not one drawn from RTT (`lobby_room.cpp:512-515`), because `loadGuestStart` refuses a snapshot whose D differs
from the start's (`guest_start.cpp:32-35`); the host restores its scheduler with that same D. The turns list holds one
entry for every key T+1 to T+sealedAhead, empty turns included, taken from the host's restored inbox (`keptBundles()`):
the save keeps only turns with commands (`turn_save.cpp:17-21`), and `Host::seal` never sends a turn sealed before the
start (`host.cpp:219-242`), so a guest missing an empty key K would wait on `ready(K)` for good. The host loads that
byte string with the same function as every guest (ADR-0043), then `restoreHistory` puts back its start snapshot,
command log and scheduler, so the host's later saves keep the history from tick 0. A guest loads the world, checks the
snapshot's hash at T (today's tick-0 check, generalised), starts its inbox at T+1 (turn T is already queued in the blob,
`turn_save.hpp:11-17`) and pushes the turns; its own log and start snapshot begin at T. Every peer's `StartSnapshot`
needs `mode`, `playerColors` and `startTiles` (`start_snapshot.hpp:29-38`): mode and colours come from the save, the
start tiles from the map's centre screens read by the host (a save holds a camera, not `CENTER_SCREEN` tiles).
Hand-over to `Host` is as today (`lobby_room.cpp:649-662`), except that `handOver` registers each peer with
`ticksDone = T` (`addPeer`, `host.cpp:19-26`); with today's 0, `mayRun(T)` at T > D waits one round trip for reports.
The snapshot of a late match is larger than at tick 0 and still bounded by the 16 MB packet and 64 MB inflate caps
(network-session.md section 9 item 8); TODO measure on an hour-long match.

**The vote.** A plain class `ReturnVote` in `host`, owned by `Host`, with no clock of its own (the caller passes the
host's wall time; the host is not sim). Electorate: the slots with a hand, as `Host::humanCount(nullptr)` counts them
(the in-game host's own player included, the server's observer excluded), whose `Host::slotState(hand)` is Connected
(8.8; until 8.8a1: not lost); `ReturnVote` maps peer to hand through `Host`. `cast(peer, nowMs)` from outside the
electorate or a second time is ignored; otherwise the vote is added, the deadline set to now + 60000 ms, and
`needed = total / 2 + 1` computed over the electorate now, counting only yes votes of its current members. Every cast
is broadcast as `VoteState` (voter's hand, votes still needed, Open or Passed); Passed starts the return. On every slot
state change (Drop, Away, Left) the host calls `recount(nowMs)`, which recomputes `needed` over the new electorate and
may pass the vote without restarting the deadline; our rule, as Remake's behaviour here is not established. `update(nowMs)` past the deadline broadcasts Failed and clears the votes. The host's own
player votes by an in-process call, as with pause requests; on the server there is no local player. Every peer shows
796, with 799 appended on the deciding vote, and 800 on failure, as rows of the notice list (P1). The menu button (798,
hint 797) replaces "Load" in a network match and is disabled after the own vote until the vote fails. The spectator
rule (spectators vote only when only spectators remain) comes with spectators.

**Notices.** Every player notice that comes from the network, 8.8's 739 and 741 and this stage's 796, 799 and 800,
enters the match through one entry point, `MatchScreen::postPlayerNotice(std::uint8_t hand, std::uint32_t text)`,
whose body is `NoticeLog::addOutcome` (a text naming no player passes `sim::kNoHand`); whichever of 8.8c and 8.9e2
lands first adds it (match-reconnect.md section 9, "Rules for every slice"). Stage 8.10 turns it into a chat line.
796 also needs the number of votes still needed: 8.9e2 adds an overload with that number, stored in the row's unused
`tile.y` as `addOutcome` stores the hand in `tile.x`; a 796 row with 0 still needed is the deciding vote and shows 799
appended. 800 names no player.

**The return.** On Passed the host, between two frames and without running a tick:

1. holds the match (no tick runs, no turn is sealed);
2. calls `sealForSave()`, builds the container with `savedTurns()` and writes `SavesMP/paused.krsave`; if writing
   fails, the hold ends, the vote counts as failed (800) and the error goes to the log;
3. sends `ReturnToLobby{saveName, tick}` to every handed-over Connected peer;
4. calls `PeerRouter::endMatch(KeepPeers)`: no disconnect and no `removePeer` of a kept member, only the handed-over
   list, the `Host` pointer and the match key table (8.8) cleared (gap F5); kept members keep their keys; rows of Away
   players are emptied through `removePeer`;
5. reopens the room in save mode with every kept peer seated on the hand it played (peer to hand from the match's
   `MatchStart` slots), guests not ready, the current owner kept (an emptied Away row does not take it back), and
   broadcasts;
6. closes the match (no results page, no outcome, no statistics) and shows the lobby page.

A guest's `RemoteLobby` takes `ReturnToLobby` as the signal (not a `LobbyStateMsg`, which it applies at any time, E8):
it clears its buffered turns, waiting set and desync state; the shell writes the guest's own `paused`, closes the match
and shows the lobby page from the room state. Turn bundles arriving later are dropped; the host's router already drops
`Intent`, `TickDone` and `StateHash` outside the Match phase (`peer_router.cpp:308-339`). The results page's "Back to
lobby" (phase 7) uses the same `KeepPeers` path with a plain reopen, so guests are no longer disconnected (question 5).

**Crash path end to end.** A guest's process dies: the host sees the peer behind and then Away (8.8); the overlay shows
him; after 15 s the host drops him (`HandLeft`, his hand idles), usually while his slot is still Connected, before the
host's 30 s timeout makes it Away (`dropPeer` works on either; on a server the drop is 8.8d's owner Drop); a player
opens the menu and votes; with the others'
votes the host saves `paused` and everyone is in the lobby with the save selected and seated; the restarted player
joins by address, is given his hand by name, everyone readies, the host starts; the match continues at T on every
machine. A lost host: every guest has written its host-lost autosave; one of them hosts a room, picks that autosave, the
others (the old host's player included) join and take their hands by name.

**Dedicated server.** The same `Host`, router, room and `ReturnVote` serve it. The server keeps the inflated
`loaded.worldBytes` (`src/server/src/server_match.cpp:62`) as the start snapshot, not the deflated `m_snapshot`
(saves.md defines the block as raw `saveWorld` bytes), and a command log in `runTick` (`:168-195`), builds header and
session from `MatchStart`, and on a passed vote writes `SavesMP/paused.krsave` and returns with `KeepPeers`; a deserted
match keeps today's `endMatch` (`lobby_server.cpp:249`). It has no `sealForSave`: before `saveTurns` it runs
`sealNow(T)`, `m_inbox.receive(observer)` and `take(T)` into the world, in the order of `server_match.cpp:98-121`, so
turn T is queued in the world and not left in `sealed` (which `loadSave` refuses as `Corrupt`). Its room's "Saved"
list holds only that `paused`, since the owner is a guest and cannot browse the server's disk (question 6). A server
crash is covered by the guests' host-lost saves.

**Protocol** (`kProtocolVersion` up by one in each slice that changes the wire, from the version on `main` when the
slice is built; new alternatives appended at the end at build time, so wire slices of the two stages are built one
after another):

| Message | Direction | Fields | Meaning |
|---|---|---|---|
| `VoteReturn` | guest to host | none | a yes vote; there is no "no" |
| `VoteState` | host to all Connected | `hand` u8, `needMore` u8, `outcome` u8: `Open`, `Passed`, `Failed` | drives 796, 799, 800 |
| `ReturnToLobby` | host to all Connected | `saveName` string, `tick` u64 | the match ends into the lobby; the room state follows |
| `LobbyRequestKind::SetSave` | owner to host | text = save name | enter save mode |
| `LobbyState` (changed) | host to all | + `saveName`, `saveTick` u64, `savedHands[]{hand, location, name, team, color, inMatch}` (at most `sim::kMaxPlayers`), `offeredSaves[]` (names, at most 64) | empty save name: a map |
| `MatchSnapshot` (changed) | host to each guest | + `tick` u64, `turns[]{key u64, commands}`; `stateHash` is the hash at `tick` | `tick` 0 and no turns: a map start. `turns` holds at most `2 * kMaxInputDelay - 1` (63) entries with keys `tick+1, tick+2, ...` and no gap, empty turns included; anything else fails with `Decode` |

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
  Under E1 it matters only for a vote opened before a peer went Away, since a stall shows the modal overlay. Resolved:
  8.8's rule, as deviation P3 (question 3); Remake's rule would only add a Drop before the vote passes.
- **(b) The drained-point save waits only for Connected peers.** With C2 there is no drained point: the host saves at
  its own tick whatever its peers do, so neither of 8.8's two options (drop Away peers first, or save without them and
  seat them as returners) is needed; Away rows are emptied at the return and their players join like a restarted one.
  **Conflict C2**: ADR-0041 decisions 8 and 9 still say "drained point"; resolved by this stage's ADR ("Changed by").
- **(c) A returner whose match went back to the lobby gets `RejoinRefused{NotInMatch}`.** Kept: his 8.8 overlay ends on
  the error page, and he joins the room by address like anyone (question 7). An Away player who retries late gets
  `NotInMatch` while the room is in the Lobby phase, or `Unknown` once the loaded match runs (the return cleared the
  match key table, and the next `MatchBegin` builds it from the room without him); both end on 756 + 742.
- **(d) Overlay buttons only in the others' mode.** E1 adds none; if the owner picks E2, the button goes beside Quit and
  Drop in the others' mode only.
- **What 8.9 needs from the 8.2/8.8 state.** The slot state on the host, `Host::slotState(hand)` (Connected, Away,
  Left), for the electorate and its recount and for emptying rows at the return; the per-match key table, cleared by
  `endMatch(KeepPeers)` as by today's `endMatch`; Drop as built (final for the match, not for the save: a dropped
  player may take his saved hand in the next lobby). The 8.2 wait overlay, its countdown and Drop are unchanged.
- **Host lost.** 8.8 sends a guest whose host link timed out into Reconnecting; the guest's host-lost autosave is
  written on entering Reconnecting and on the 610 path (host left on purpose), by the guest save rule of section 5
  (without turn T when the guest lacks it); the refusal path (Kicked, `Dropped`) writes none. **Conflict C3** only in
  timing: a save is written even when the reconnect then succeeds; harmless, it is one autosave in the rotation.

**Order.** Slices of both stages that touch the same files run one after another, never side by side:
`net/message.*` (8.8a2, 8.9c1, 8.9d, 8.9e1, 8.9f), `host/host.*` (8.8a1, 8.9e1), `host/peer_router.*` (8.8a2, 8.8d,
8.9e1, 8.9f), `host/lobby_room.*` (8.8a2, 8.9c1, 8.9d, 8.9f, 8.9g), `game/game_session.*`, `game/match_screen.*` and
`game/shell.cpp` (8.8b, 8.9b, 8.9d, 8.9g, 8.9h), `game/remote_lobby.*` and the guest part of `game/shell.cpp`
(8.8b, 8.8c, 8.8d, 8.9e2, 8.9f, 8.9h), `game/panel_ui.*` (8.8b, 8.9e2), `server/*` (8.8d, 8.9i). So:

- 8.9a may run before or beside 8.8; 8.9b, 8.9d and 8.9g run before or after 8.8b, never beside it.
- The wire slices (8.9c1, 8.9d, 8.9e1, 8.9f) come after 8.8a2, which makes every 8.8 wire change.
- Slices reading slot states come after 8.8a1 (8.9e1) or 8.8a2 (8.9g, Away rows).
- Slices touching the overlay, `remote_lobby` or the guest shell (8.9e2, 8.9f, 8.9h) come after 8.8b.
- 8.9i comes after 8.8d.

## 7. Player-visible deviations to propose (the owner decides)

- **P1.** Retired by stage 8.10 ([match-chat.md](match-chat.md)): the vote's lines 796, 799 and 800 are chat lines, as
  Remake.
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

Network, lobby and save tests, not scenario files: nothing in 8.9a to 8.9i is sim behaviour (ADR-0017); 8.9j gets a
scenario test. Numbers from the original: 600 ticks between autosaves and 5 kept, no autosave at tick 0 of a network
match, majority `total / 2 + 1`, 60000 ms vote timeout restarted by each vote, texts 796-800, the file name `paused`.

- **Save round trip (critical).** A v9 container with an MP block of 2 and of 12 hands writes and reads back equal;
  the container fingerprint test gets the v9 row; a v8 file loads as `Incompatible`; a solo save has an empty block;
  `localHand = kNoHand` loads only with a non-empty MP block. Guest saves that load: a guest 20 ticks behind at D = 20
  writes a file that `loadSave` accepts, and a guest holding turn T loses none of its commands. A server-written
  container round-trips through `loadSave`.
- **Determinism (critical).** Host and guest over loopback, D = 3, intents in flight both ways: the host saves at tick T
  with sealed turns ahead, (1) once while gated by the guest and (2) once ungated; the match then runs 600 ticks. Then
  the save is loaded through the lobby start with the guest. Asserted: host and guest hashes agree every 10th tick; the
  loaded world's hash equals the stored one; turn T's commands run once (from the blob) and turns T+1 to
  T+sealedAhead once each; a reference run fed exactly the host's logged turns from T gives the same hashes. Not
  compared with an uninterrupted run, which also applies the guest intents in flight at T that a save loses. The same
  for a guest-written save (its turns block from the inbox) loaded by that guest as host. Every sealed-ahead key reaches
  the guest, empty ones included: D = 3, one intent sealed at T+2 only, the guest runs past T+1. A stored hash that does
  not match the loaded world refuses the start.
- **Vote rules.** Needed votes for electorates of 1 to 8 (1, 2, 2, 3, 3, 4, 4, 5); a vote from outside the electorate
  or a second one is ignored; an Away voter's yes no longer counts; the deadline restarts on each vote and expires at
  60000 ms with `Failed` and cleared votes (injected clock). Recount on a drop: four voters, two yes, one dropped, the
  vote passes without a new cast and without restarting the deadline.
- **Autosave.** A network match writes no autosave at tick 0.
- **Return.** With `KeepPeers` no peer is disconnected or removed; each guest gets `ReturnToLobby` and then a room state
  in save mode with itself seated on its hand and not ready; stale `TickDone` and `Intent` after the return are dropped;
  a failed write keeps the match and fails the vote.
- **Lobby save mode.** `SetSave` builds rows from the saved humans; a joiner named as a saved owner gets that hand; a
  free saved hand can be taken; team and colour requests are refused; `SetMap` leaves save mode; Start is refused while
  a seated player has no hand; Start in save mode puts the save's D into `MatchStart`.
- **Codec.** Round trip and bounds of the new and changed messages, including `MatchSnapshot.turns` (more than
  63 entries, a gap or a key not after `tick` fails with `Decode`); the protocol version of each
  wire slice.

## 9. Slices

Thin path first: the host saves a network match and the same players continue it from the lobby (8.9a-d); the vote and
the return keeping the peers deepen it (8.9e-g); guest saves, the server and absent hands follow (8.9h-j). Decisions:
[ADR-0048](../decisions/0048-mp-save-and-lobby-return.md). Sizes are `read/write` lines estimated from this spec and
the gap map; the opus figure is doubled (contract, Sizing for opus). Code locations cited in sections 3-6 are at
`0baf4bb9` and may have moved; search by name.

**Every slice.** Start with `git checkout -b <branch> main`. Change only what the entry names plus what the build needs
(a new file is registered in its module's `CMakeLists.txt`, a new test in `tests/CMakeLists.txt`). No `sim` change, no
world version change, no new dependency and no new graphics, except 8.9j's `sim` change. Tests are only the critical
ones listed (CLAUDE.md Tests); they are network, lobby and save tests in `tests/<module>/`, not scenario files, except
8.9j. A wire slice raises `kProtocolVersion` (`src/net/include/kr/net/message.hpp`) by one from its value on `main` and
appends new message alternatives and enum values at the end; its codec test pins the new value (8.8a2 makes it 12, so
expect 13 in 8.9c1, 14 in 8.9d, 15 in 8.9e1 and 16 in 8.9f if nothing else changes the wire). Done means:
`tools/kr.ps1 format` run; `tools/check.ps1` builds warning-free and runs the full quick suite green (use `-Filter` for
the area while working); the listed tests pass; CLAUDE.md code and comment rules met; commits on the branch
(Conventional Commits, module as scope). "Check by hand" lines are for the owner, not part of done.

### 8.9a Container v9

- **Goal.** The save file can hold a network match; nothing writes one yet.
- **Spec.** ADR-0048 decision 4; section 5 Files and Container v9.
- **Files.** `src/content/include/kr/content/save_file.hpp`, `src/content/src/save_file.cpp`: `kSaveContainerVersion`
  9 with a line in its version comment; the MP block in `SaveSession` (for example `SaveNetMatch {mapKey, mapHash,
  speedTenths, stateHash, hands}` with rows `{hand, location, team, color, name, kind, inMatch}`; no rows = solo);
  decoding refuses as `Corrupt` more than `sim::kMaxPlayers` rows, a repeated hand or one `>= kMaxPlayers`, an unknown
  kind, and `localHand = kNoHand` in header or session without rows; the `sealedAhead` bound 64 as a new constant while
  `delay` keeps 1 to 32; a reader of header and session only (the lobby list and `SetSave` use it). `writeSave` writes
  the block. `src/game/include/kr/game/application.hpp` and `src/app/src/main.cpp`: a `savesMpDir` option,
  `<install>/SavesMP`. `docs/architecture/saves.md`: the session's MP block, the `kNoHand` rule, the turns block (v8,
  not described there today), `SavesMP`.
- **Tests.** `tests/content/save_file_test.cpp` (bounds may go to `save_file_bounds_test.cpp`): v9 round trip with an MP
  block of 2 and of 12 hands; a solo save with an empty block; the fixed fingerprint `SaveFile` gets one MP row with
  every value set and `kContainerVersions` row 9; a version 8 file is `Incompatible`; `kNoHand` loads only with rows;
  `sealedAhead` 63 at D = 32 loads, 64 is `Corrupt`, D = 33 is `Corrupt`.
- **Done.** Common criteria; saves.md updated; solo saves and loads work as before.
- **Branch** `feat/content-save-v9`. **Versions** container 9. **Size** 650/200 (opus 1,300/400).

### 8.9b Host saves a network match

- **Goal.** The in-game host of a network match saves manually and autosaves into `SavesMP` with the MP block; no
  autosave at tick 0 of a network match. Guests still cannot save (8.9h).
- **Spec.** ADR-0048 decisions 1-4; section 4 C2; section 5 Files, Who saves when (host column), Container v9 (rows,
  in-match flag, stored hash).
- **Files.** `src/game/src/shell.cpp`: allow the save template with remote humans on the host (`:1380-1382`);
  `currentSave` fills the MP block from the match's `MatchStart` (map key and hash, speed, human slots) and the stored
  hash after `sealForSave()`; a network match writes and lists saves in `savesMpDir` (Save page source `:1602`, manual
  save, autosave). `src/game/src/game_session.*`: `sealForSave` while the host is gated (safe, review "Checked and
  sound"); the set of hands with a `HandDropped` event, for the in-match flag. `src/game/src/match_screen.cpp`
  (`:169-172`): no tick-0 autosave in a network match. `docs/design/multiplayer.md` "MP save" (`:217-226`) and the
  host-lost save (`:282`): rewritten to ADR-0048 decisions 1-2.
- **Tests.** Determinism (critical), in `tests/game` or beside `tests/content/host_pacing_run_test.cpp`: host and guest
  over loopback, D = 3, intents in flight both ways; the host saves at T (1) while gated by the guest and (2) ungated,
  and the match runs 600 more ticks with host and guest hashes equal every 10th tick; the file loads with `loadSave`,
  its stored hash equals `hashState` of the loaded world, and the loaded world fed exactly the host's logged turns from
  T gives the host's hashes. Autosave: a network match writes none at tick 0 (Remake).
- **Done.** Common criteria. Check by hand: in a two-process match the host's Save writes `SavesMP/<name>.krsave` and
  the match goes on without a desync.
- **Branch** `feat/game-mp-host-save`. **Versions** none. **Size** 500/200 (opus 1,000/400).

### 8.9c1 Lobby save mode: wire and room

- **Goal.** The room can enter save mode from a parsed save description, and the wire carries it.
- **Spec.** ADR-0048 decision 5; section 5 Lobby save mode, Setup fields on load, Protocol rows `SetSave` and
  `LobbyState`.
- **Files.** `src/net/include/kr/net/message.hpp`, `src/net/src/message.cpp`: `LobbyRequestKind::SetSave`, the
  `LobbyState` fields. `src/host/include/kr/host/lobby_room.hpp`, `src/host/src/lobby_room.cpp`: a parsed description
  type (save name, tick, map key and hash, mode, speed, D, seed, saved hands); the offered names set by the caller
  (`setOfferedSaves`); a valid `SetSave` recorded for the caller to answer (for example `takeSaveRequest()`, answered
  with `enterSaveMode(description)` or `refuseSave(name)`, which drops the name and rebroadcasts); the save-mode rules
  of section 5. Start in save mode is refused until 8.9d.
- **Tests.** Codec in `tests/net/message_test.cpp`: round trip of `SetSave` and of `LobbyState` with save fields at
  their bounds, over-long lists fail, the protocol version. Room in `tests/host/lobby_room_test.cpp`: a description
  gives the rows; a seated player and a joiner named as a saved owner get that hand; a free saved hand can be taken;
  team and colour requests are refused; `SetMap` leaves save mode; Start is refused while a seated player has no hand
  or an in-match hand is untaken; `SetSave` from a non-owner, for a name not offered, or with more humans seated than
  rows is refused.
- **Done.** Common criteria; the game behaves as before (nobody offers saves yet).
- **Branch** `feat/host-lobby-save-mode`. **Versions** protocol +1. **Size** 450/250 (opus 900/500).

### 8.9c2 Lobby save mode: menu and shell

- **Goal.** The host offers its saves, the owner picks one under "Saved", and everyone sees the saved hands.
- **Spec.** ADR-0048 decision 5; section 5 Lobby save mode.
- **Files.** `src/game/src/shell.cpp`: build the offered list from `savesMpDir` with 8.9a's header-and-session reader
  (on room open and after each save written) and answer the room's `SetSave` requests.
  `src/menu/include/kr/menu/lobby_setup.hpp`, `src/menu/src/lobby_setup.cpp`: the existing "Saved" map type lists
  `LobbyState.offeredSaves` in the map list widget for the owner (local or remote) and sends `SetSave`; others see the
  chosen save's name. `src/menu/src/lobby_page.cpp`: in save mode a row's location drop-down lists saved hands by owner
  name; team and colour controls disabled. `src/game/src/remote_lobby.*` if a guest owner's request needs a path.
  Existing widgets only.
- **Tests.** None (UI; the rules are 8.9c1's).
- **Done.** Common criteria. Check by hand: the host picks a save, a guest sees the saved names and is seated on his
  hand by name.
- **Branch** `feat/menu-lobby-saved`. **Versions** none. **Size** 450/200.

### 8.9d Start from a save

- **Goal.** A match starts from the selected save and continues on every peer; the thin path is complete.
- **Spec.** ADR-0048 decision 6; section 4 R1; section 5 Start from a save, Determinism, Protocol row `MatchSnapshot`.
- **Files.** `src/net/include/kr/net/message.hpp`, `src/net/src/message.cpp` (`MatchSnapshot.tick`, `.turns`);
  `src/host/include/kr/host/start_snapshot_wire.hpp` and `.cpp`, `src/host/src/match_starter.cpp` and its header;
  `src/host/src/lobby_room.cpp` (Start in save mode: `MatchStart` from the description and the chosen hands, the save's
  D; `handOver` registers peers at `ticksDone = T`); `src/game/src/shell.cpp` (`startMatch`: load, hash check, restore
  the scheduler with D and the inbox at T+1, pack every key T+1 to T+sealedAhead from `keptBundles()`, start tiles from
  the map's centre screens, `restoreHistory`); `src/game/src/guest_start.cpp` and `.hpp`; `src/game/src/game_session.*`.
- **Tests.** Codec: `MatchSnapshot` round trip; more than 63 turns, a gap, or a key not after `tick` fails with
  `Decode`; the protocol version. Determinism (critical), reusing 8.9b's harness: saves (1) and (2) start through the
  room with the guest over loopback; hashes agree every 10th tick for 600 ticks; the loaded hash equals the stored one;
  turn T's commands run once and turns T+1 to T+sealedAhead once each; D = 3 with one intent sealed at T+2 only, the
  guest runs past T+1 (review F1); a stored hash that does not match refuses the start; Start in save mode puts the
  save's D into `MatchStart`.
- **Done.** Common criteria. Check by hand: host saves, both leave, the host hosts the save, the guest takes his hand,
  both play 5 minutes without a desync.
- **Branch** `feat/host-save-start`. **Versions** protocol +1. **Size** 550/250 (opus 1,100/500).

### 8.9e1 Vote logic and wire

- **Goal.** The host counts return votes and broadcasts their state; a passed vote is only logged (8.9g returns).
- **Spec.** ADR-0048 decision 7; section 5 The vote, Protocol rows `VoteReturn` and `VoteState`; section 6 (a).
- **Files.** New `src/host/include/kr/host/return_vote.hpp`, `src/host/src/return_vote.cpp` (`cast`, `recount`,
  `update`, all taking `nowMs`; 60000 ms; `total / 2 + 1`); `src/host/include/kr/host/host.hpp`, `src/host/src/host.cpp`
  (owns it; electorate through `Host::slotState(hand)` Connected; recount on every slot state change; a local vote
  call); `src/host/src/peer_router.cpp` and its header (route `VoteReturn` in the Match phase, broadcast `VoteState` to
  Connected peers, queue it for the local game, call `update` each service with the caller's wall time);
  `src/net/include/kr/net/message.hpp`, `src/net/src/message.cpp`.
- **Tests.** New `tests/host/return_vote_test.cpp` (injected clock): needed votes for electorates 1 to 8 are 1, 2, 2,
  3, 3, 4, 4, 5; a vote from outside the electorate or a second one is ignored; an Away voter's yes no longer counts;
  the deadline restarts on each vote and expires at 60000 ms with `Failed` and cleared votes; four voters, two yes, one
  dropped: Passed without a new cast and without a deadline restart (review F8). Codec: both messages, an out-of-range
  `outcome` fails, the protocol version.
- **Done.** Common criteria; a passed vote writes a log line on the host.
- **Branch** `feat/host-return-vote`. **Versions** protocol +1. **Size** 500/300 (opus 1,000/600).

### 8.9e2 Vote UI and notices

- **Goal.** Players vote from the in-game menu and every player sees the vote's lines.
- **Spec.** ADR-0048 decisions 7 and 9; section 5 The vote (button 798, hint 797, texts 796, 799, 800), Notices.
- **Files.** `src/game/include/kr/game/panel_ui.hpp`, `src/game/src/panel_ui.cpp` (the button replaces "Load" in a
  network match, disabled after the own vote until the vote fails); `src/game/src/match_screen.*` and
  `src/game/src/notice_log.*` (`postPlayerNotice`, if 8.8c has not added it, and the overload with the number of votes
  still needed; 796 with 0 shows 799 appended); `src/game/src/remote_lobby.*` (`VoteState` in, `VoteReturn` out);
  `src/game/src/shell.cpp` (the host's queued `VoteState` and the local vote).
- **Tests.** None (UI; the rules are 8.9e1's).
- **Done.** Common criteria. Check by hand: every player sees 796 per vote, 799 on the deciding one, 800 on expiry; the
  button greys after voting.
- **Branch** `feat/game-vote-ui`. **Versions** none. **Size** 500/250.

### 8.9f Return keeping the peers

- **Goal.** A match can end into the lobby without disconnecting anyone; the results page's "Back to lobby" uses it.
- **Spec.** ADR-0048 decision 8; section 4 K1; section 5 The return steps 3-6 (here without a save: a plain reopen in
  map mode with seats kept); section 6 (c); P5.
- **Files.** `src/net/include/kr/net/message.hpp`, `src/net/src/message.cpp` (`ReturnToLobby`, empty `saveName` = no
  save); `src/host/include/kr/host/peer_router.hpp`, `src/host/src/peer_router.cpp` (`endMatch(KeepPeers)`);
  `src/host/src/lobby_room.cpp` (reopen keeping seats, guests not ready, owner kept); `src/game/src/remote_lobby.*`
  (`ReturnToLobby` clears buffered turns, waiting set and desync state; an accessor that `serviceGuestMatch` reads,
  `shell.cpp:1006-1019`); `src/game/src/shell.cpp` (results "Back to lobby", the guest's switch to the lobby page, a dev
  trigger that returns a running match to the lobby); `src/server/src/lobby_server.cpp` (a deserted match keeps today's
  `endMatch`, `:249`).
- **Tests.** Codec: `ReturnToLobby` round trip and name bound, the protocol version. Router in
  `tests/host/peer_router_test.cpp`: with `KeepPeers` no peer is disconnected or removed; each guest gets
  `ReturnToLobby` and then a room state with itself seated and not ready; the owner is unchanged; an Away row is
  emptied; `TickDone` and `Intent` after the return are dropped.
- **Done.** Common criteria. Check by hand: the dev trigger returns a two-process match to the lobby with the guest
  seated.
- **Branch** `feat/host-keep-peers-return`. **Versions** protocol +1. **Size** 450/200.

### 8.9g Vote return with `paused`

- **Goal.** A passed vote saves `paused` and brings everyone to the lobby with that save selected and seated.
- **Spec.** ADR-0048 decision 8; section 5 The return (all steps), Crash path.
- **Files.** `src/game/src/shell.cpp` (on Passed: hold, `sealForSave`, write `savesMpDir/paused.krsave` with 8.9b's
  writer; on failure fail the vote (800) and log; else `ReturnToLobby{paused, T}`, `endMatch(KeepPeers)`, refresh the
  offered list, enter save mode from the file with each kept peer seated on the hand it played, close the match without
  results); `src/game/src/game_session.*`; `src/host/include/kr/host/lobby_room.hpp`, `src/host/src/lobby_room.cpp`
  (save mode with given seats); `src/host/src/return_vote.cpp` if failing a passed vote needs a call.
- **Tests.** `tests/game` or `tests/host`: after Passed the room is in save mode `paused` with every kept guest seated
  on its hand and not ready; a failed write keeps the match and fails the vote; the `paused` file started through the
  room continues with equal hashes (8.9d's harness).
- **Done.** Common criteria. Check by hand: the crash path of section 5 on two processes with the guest killed.
- **Branch** `feat/game-vote-return`. **Versions** none. **Size** 450/200 (opus 900/400).

### 8.9h Guest saves

- **Goal.** Guests write manual saves, autosaves, their own `paused` on `ReturnToLobby`, and a host-lost autosave.
- **Spec.** ADR-0048 decisions 1-2; section 5 Who saves when (guest column and the guest paragraph); section 6 Host lost.
- **Files.** `src/host/include/kr/host/turn_save.hpp`, `src/host/src/turn_save.cpp` (a writer from a guest's
  `TurnInbox`: turn T into the world first when held, the turns after T, `sealedAhead` from the next key, D from
  `MatchStart`, no waiting intents); `src/game/src/game_session.*`; `src/game/src/shell.cpp` (the guest template, guard
  `:1132`; host-lost save on entering Reconnecting and on 610, none on refusal); `src/game/src/match_screen.cpp` (guest
  autosave, none at tick 0).
- **Tests.** A guest 20 ticks behind at D = 20 writes a file `loadSave` accepts; a guest holding turn T loses none of
  its commands; a guest without turn T writes a file that loads; determinism: a guest-written save started through the
  room by that guest as host continues with equal hashes (8.9d's harness).
- **Done.** Common criteria. Check by hand: kill the host; a guest's autosave hosts and continues the match.
- **Branch** `feat/game-guest-saves`. **Versions** none. **Size** 500/200 (opus 1,000/400).

### 8.9i Dedicated server

- **Goal.** A server match votes back to its lobby, writes `paused` and continues from it.
- **Spec.** ADR-0048 decisions 1, 5, 7, 8; section 5 Dedicated server; P7; section 10 question 6.
- **Files.** `src/server/include/kr/server/server_match.hpp`, `src/server/src/server_match.cpp` (inflated
  `loaded.worldBytes` as start snapshot, command log in `runTick`, the save writer with `localHand = kNoHand` and turn
  T taken into the world first, `ReturnVote::update` with the server's wall time); `src/server/src/lobby_server.cpp`
  (on Passed write `paused`, `ReturnToLobby`, `endMatch(KeepPeers)`, reopen in save mode; offer `paused` only; answer
  `SetSave`; a deserted match keeps `endMatch`); `src/server/src/main.cpp` (`SavesMP` folder).
- **Tests.** `tests/server/lobby_server_test.cpp`: a server-written container round-trips through `loadSave` (review
  F3); a passed vote writes `paused`, keeps the guests and opens save mode; a start from it continues.
- **Done.** Common criteria.
- **Branch** `feat/server-mp-save`. **Versions** none. **Size** 400/200 (opus 800/400).

### 8.9j Absent saved humans

- **Goal.** A save starts with saved human hands untaken; such a hand has no controller and its goals are off for the
  others (Remake, research section 2 "Start rules").
- **Spec.** Section 2 Start row; section 5 Lobby save mode (Start). Not ready: what "goals off for the others" means
  exactly (Remake `KM_Game.pas:942-952`) must be researched and written into section 5 first, and the slice mapped
  (contract, Mapping).
- **Files.** `sim` goal evaluation (`src/sim/src/goal.cpp`) and the state that marks a hand absent, entering the world
  through a command; `src/host/src/lobby_room.cpp` (Start rule).
- **Tests.** A scenario file (ADR-0017) for the goal rule; the world layout fingerprint row.
- **Done.** Common criteria; a save of 3 starts with 2 players.
- **Branch** `feat/sim-absent-hands`. **Versions** world +1. **Size** ? (after research and mapping).

**Order.** 8.9a, 8.9b, 8.9c1, 8.9c2, 8.9d; then 8.9e1, 8.9e2, 8.9f, 8.9g; then 8.9h, 8.9i, 8.9j. Cross-stage order in
section 6: in the queue every 8.8 slice comes first.

## 10. Owner decisions (19.12)

The owner accepted every recommendation below.

1. **Who writes saves (W3).** Every player writes his own manual saves and autosaves, and guests write one when the host
   is lost; the host's file is the one a vote return loads. Decided: yes.
2. **Save without a drained point (C2).** The host saves at its own tick with the turns already sealed, so a vote passes
   also during a stall; ADR-0041 decisions 8 and 9 change. Decided: yes.
3. **Away players outside the vote (P3, 8.8 seam a).** Decided: yes, to agree with 8.8; Remake counts them.
4. **Vote button on the waiting overlay (E2, P4).** Decided: no, as Remake; reconsider once the crash path has been
   played.
5. **Results "Back to lobby" keeps the guests (P5).** Decided: yes; it is the same return without a save.
6. **Dedicated server saves (P7).** Only the vote's `paused`, no server autosave, nothing else loadable from its disk.
   Decided: yes; the guests' host-lost saves cover a server crash.
7. **A live-process returner after a vote return.** Refused as 8.8 specifies, then he joins the room by address.
   Decided: yes; seating him in the lobby directly can come later.
8. **A departed human's hand (review F5).** A save starts now without hands whose human departed or lost; they are
   listed but not required (section 5 Lobby save mode). Decided: yes.
9. **A remote owner's save list (review F10).** `LobbyState` carries the names the host offers. Decided: yes.
10. **Player notices.** All 8.8 and 8.9 notices go through one entry point that 8.10 turns into chat lines. Decided:
    yes.
