# ADR-0048: Multiplayer save, loading it from the lobby, and the vote to return to the lobby

- **Status:** Accepted
- **Date:** 2026-12-19
- **Decided by:** user (owner, 2026-12-19; every recommendation of the design note accepted)
- **Design:** [mp-save-lobby.md](../design/mp-save-lobby.md) (variants, chosen design, slices; review in
  [mp-save-lobby-review.md](../design/reviews/mp-save-lobby-review.md))

## Context

Stage 8.9 lets players save a network match, continue it later from the lobby, and vote to save it and go back to the
lobby without leaving the room. Stage 8.8 ([match-reconnect.md](../design/match-reconnect.md)) recovers only a live
process, so this stage is also the recovery path for a crashed or restarted client and for a lost host: save, return
to a lobby, rejoin, continue from the save. [ADR-0041](0041-match-loop-and-multiplayer.md) decisions 8 and 9 assumed a
save at a drained point, which a stalled or away peer never reaches. The single-player save already holds everything
the host needs (container v8 has the turns sealed ahead); a network match is not saved only because of guards. Remake
r16397 is the reference for what players see: who saves, the `SavesMP` folder, the "Saved" lobby, the vote's numbers
and texts.

## Decision

1. **Every peer writes its own saves; the host's is authoritative.** Every player saves manually from the in-game menu
   and autosaves every 600 ticks (newest 5 kept, none at tick 0 of a network match), each at its own tick. A guest
   also writes an autosave when the host is lost (on entering Reconnecting and on 610, not on the refusal path). The
   vote's `paused` that the lobby loads is the host's. The dedicated server writes only that `paused`.
2. **A save holds state plus the sealed turns, not a drained point.** At its own tick T the writer saves the world with
   turn T queued, the turns T+1 to T+sealedAhead, D and the waiting intents (container v8 `SavedTurns`). A guest first
   takes turn T into its world when it holds it; without it, it saves the world as is. Intents still in flight are
   lost, as at any Remake save. This changes ADR-0041 decisions 8 and 9.
3. **Files.** `SavesMP/<name>.krsave` beside `Saves`, invisible to the single-player Load list; free name (default the
   map name or the last save name), the existing `autosave` rotation, `paused` for the vote, overwritten each time.
4. **Save container v9.** `kSaveContainerVersion` 8 to 9; the world version is unchanged. The session gains a network
   match block, empty in a solo save: map key and hash, game speed, the state hash of the world as written (turn T
   queued), and one row per hand a human played: hand, location, team, colour, name, kind (Human; AI in phase 10) and
   whether that human was still in the match at T (outcome Playing and not departed). `localHand` may be `kNoHand`
   (server) only with a non-empty block. The turns block's `sealedAhead` bound rises to 64 (a guest up to D behind
   holds up to 2D - 1 turns); D stays bounded by 32. No reconnect key is saved.
5. **Loading from the lobby.** The owner picks map type "Saved" and a save from the names the host offers, which
   `LobbyState` carries so a remote owner can choose too (in-game host: its loadable `SavesMP` files; server: `paused`
   only). `SetSave` names the file; the shell or server reads it and hands the room a parsed description (the room
   reads no file). The save fixes map, mode, fog, locations, teams, colours, seed, speed and D; the lobby decides only
   who plays which saved hand and readiness. A player is seated by default on the hand saved under his name and may
   take any free saved hand. Start needs every seated player on a hand and ready, and every hand whose human was still
   in the match at T taken; hands of departed or defeated humans are listed and takeable but not required, until the
   absent-hand slice lets any saved human be absent (Remake's rule). `SetSave` is refused while more humans are seated
   than the save has rows.
6. **Start from a save.** The host checks the loaded world against the stored hash and sends a snapshot with the tick T
   and one entry for every key T+1 to T+sealedAhead, empty turns included; `MatchStart` carries the save's D. Every peer
   loads the same bytes and checks the hash at T; peers are registered as done through T.
7. **The vote.** Started only from the in-game menu (button 798, hint 797 in place of "Load"), as in Remake. Voters are
   the human slots that are Connected (Away players neither vote nor block, as 8.8 requires). It passes at
   `total / 2 + 1` yes votes; the 60 s timeout restarts with every vote and on expiry clears the votes (800). When the
   electorate changes the host recounts, which may pass the vote without restarting the timeout. Texts 796, 799 and 800.
8. **Return keeping the peers.** On a passed vote the host holds the match between two frames, writes `paused` at its
   own tick (a failed write fails the vote), tells every Connected peer, and ends the match without disconnecting
   anyone. The room reopens in save mode with every kept peer seated on the hand it played, guests not ready, the owner
   kept; Away rows are emptied. No results page, outcome or statistics. The results page's "Back to lobby" uses the
   same path without a save, so guests stay in the room.
9. **One sink for player notices from the network.** Stage 8.8's 739 and 741 and this stage's 796, 799 and 800 reach
   the match through one entry point, `MatchScreen::postPlayerNotice(hand, text)`. Today it adds a row to the notice
   list (there is no in-match chat); stage 8.10 turns that entry point into chat lines. The vote adds an overload
   carrying the number of votes still needed.
10. **Protocol.** New `VoteReturn`, `VoteState`, `ReturnToLobby` and `LobbyRequestKind::SetSave`; changed `LobbyState`
    and `MatchSnapshot`. `kProtocolVersion` rises by one in each slice that changes the wire.
11. **Determinism.** Nothing new enters the world or its hash in slices 8.9a to 8.9i; the vote's deadline is the
    host's wall time. Each saved turn runs at the tick it was sealed for. The absent-hand slice is a `sim` change with
    its own world version.

Player-visible deviations from Remake: vote lines as notice rows (until 8.10), no copy of the save on guests (the host
sends the world, so no CRC check or message 828), Away players outside the vote's total, a vote that returns at once
during a stall, "Back to lobby" keeping guests, and a server offering only its `paused`.

## Alternatives considered

- Host-only saves → guests lose Remake's own saves and ADR-0041's client save when the host leaves.
- Every peer saving at a host-marked tick (Remake) → the mark is a tick every peer must reach, so a stalled peer blocks
  the vote; identical files buy nothing once the host sends the world at load.
- Drained-point save → never reached while a peer stalls or is away.
- Command log only, replayed from tick 0 → load time grows with the match.
- Resending the saved turns after `MatchBegin` → ties the stage to 8.8's resend and leaves a guest with a world but no
  turns until it arrives.
- Matching by the 8.8 key → the key lives only in memory, so a restarted process has none; host seating by hand → a
  chore at every load.
- A vote button on the waiting overlay → a layout change to the 8.2 overlay; reconsidered once the crash path is played.
- Close and rejoin on return → join check and password again, and a stranger can take a slot in between.
- Waiting for the absent-hand slice before a save with a departed human can start → such a save would be unusable
  until then.
- Accepting `SetSave` only from the local owner → a promoted guest or a server room's owner could not pick a save.

## Consequences

- Network matches become saveable and resumable, and a crash or lost host is recoverable through a save and the lobby.
- Container v9 makes v8 saves `Incompatible` (no migration before the first release).
- A guest file has only the turns that guest received and no AI controller state (none exists before phase 10).
- Saves change the timing of reconnect only harmlessly: a host-lost autosave is written even when 8.8's reconnect then
  succeeds.
- ADR-0041 decisions 8 and 9 and its "Alternatives considered" line rejecting a sealed-turns block in the save get a
  "Changed by" line. `docs/design/multiplayer.md` "MP save" and the host-lost save "at a drained point" are corrected
  by slice 8.9b; `docs/architecture/saves.md` gets container v9 with slice 8.9a.
- Slices 8.9a to 8.9j in the design note section 9, ordered against 8.8 as its section 6 says.
