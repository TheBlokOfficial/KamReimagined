# Review of 845430a8..e1b3560d (8.8a1-8.8d + 8.9a): external tool

Verdict: approve with fixes. No blocker. One major (documents), two minor. Findings are cited against current `main`
(12681587); later slices (8.9b-8.9i) changed `host.cpp`, `peer_router.cpp`, `server_match.cpp` and `shell.cpp`, but the
reviewed logic is still there in the same form.

## check.ps1

Not run in this review (read-only pass, context budget). The range's own commits report green suites; the tests the
specs list exist (below).

## Scope check against ADR-0047 / match-reconnect.md (8.8)

- Wire (protocol 12, `src/net/src/message.cpp`): `JoinAccepted.rejoinKey` refuses 0; `Rejoin`, `RejoinAccepted`,
  `RejoinRefused`, `PeerStatus`, `DropRequest` appended at indices 21-25; enums bounded by `readEnum`; `PeerStatus` hand
  and owner and `DropRequest` hand bounded by `kMaxPlayers` (owner also `kNoHand`); trailing bytes refused by `finish`.
- Slot states (`Host`): Away stays in the gate (`mayRun` skips only Left), counts as human, gets no turns; `HandLeft`
  is sealed only from `peerLost` (Left). Turn ring keeps keys at or above the lowest `ticksDone` of paced, non-Left peers,
  capped at `2 * kMaxInputDelay + 1`; `rebind` refuses keys outside `[ringLowKey, firstOpenKey]`, a known new id, Left
  and observer slots. `lastIntentSeq` is the highest received; the guest (`PlayerIntents::resume`) resends only above
  it, or all on `kNoSeq`, before any new intent, then a `TickDone` at its inbox key. Resent turns that the inbox already
  holds are refused by `TurnInbox::push`, so a duplicate cannot reach the world. Desync notice, wait list and speed are
  resent after acceptance.
- Identity: keys drawn per joiner from `std::random_device` through the injected source, zero and duplicates redrawn
  (`lobby_room.cpp`), sent only in `JoinAccepted`, kept in memory. `EnetTransport` peer ids come from a counter, so a
  returner never reuses the old id (which `Host::rebind` would refuse). A `Rejoin` with a valid key on the same
  transport closes a still-live old link and announces Lost then Returned (P3).
- Guest: 10 s timeout set at `MatchBegin` and after each accepted rejoin, lobby keeps 30 s; 3000 ms pause, 8000 ms per
  attempt, unlimited, Quit during link loss sends no `Surrender`. The borrowed transport pointer in `GameSession` is
  replaced (`resumeGuest`) in the same call that destroys the old link (`shell.cpp:1124-1129`), before any send.
- Dedicated server: auto-drop removed; `DropRequest` accepted only from the current owner (checked again at take time)
  and only for a hand waited on for 15 s (`ServerMatch::waitedLongEnough`); all-Away matches end after 60 s; the
  deadline is checked before the router poll, so a late return cannot reset an expired deadline.
- Determinism: no `sim` change; ring, keys, slot states, `lastIntentSeq` are outside the world and the hash. No hashed
  container, float or address-dependent order added; all new structs are aggregate-initialised.
- Tests: the stalled-guest auto-drop server test was removed, which ADR-0047 decision 9 requires; replaced by
  "waits for the current owner's drop request" and "accepts returns before the all-away deadline". No other assertion
  was weakened; the other removed test lines are constructor signature changes and the protocol version pin 11 to 12.

## Scope check against ADR-0048 / mp-save-lobby.md 8.9a

- Container 9: MP block appended to the session; solo writes a zero count only. Reader refuses more than
  `kMaxPlayers` rows, a repeated hand, a hand `>= kMaxPlayers` (so also `kNoHand`), an unknown kind, trailing bytes,
  and `kNoHand` in header or session without rows. `kMaxSavedTurnsAhead = 64` for `sealedAhead`, `delay` stays 1..32.
  `readSaveSession` reads header and session only; `readSessionBlock` bounds the allocation by the file's remaining
  bytes. Strings are bounded by the block (BinaryReader never reads past its view).
- Row fields `location`, `team`, `color`, `speedTenths` are not bounded in the container reader; every consumer on
  `main` goes through `LobbyRoom` save validation (`lobby_room.cpp:96-112`) before `start_snapshot_wire.cpp:129`
  indexes `mapTiles[hand.location]`, so there is no out-of-range read today.
- Tests listed in the slice exist: v9 round trip with 2 and 12 rows, solo empty block, fingerprint row 9, v8
  `Incompatible`, `kNoHand` only with rows, `sealedAhead` 63 at D = 32 loads and 64 is `Corrupt`.
- `saves.md`, `multiplayer.md`, `network-session.md` updated in the range.

## Findings

### major

1. `docs/design/deviations.md:99` (#98) still states the pre-8.8 rule: a lost player "opuszcza blokadę kroków, a mecz
   toczy się dalej" after a 30 s limit. Since 8.8 a timed-out link makes the slot Away, the match stalls until return
   or Drop. ADR-0047 Consequences require #98 rewritten and entries for P2-P4 (heal under 10 s without a line; a
   returner with a live old link let in at once; a server match with all humans Away ends after 60 s); none exist, and
   status.md does not track them. Failure: the owner, who decides from this file, reads the opposite of what the game
   does. Fix: in `deviations.md`, rewrite #98's link-loss clause (Away, stall until return or Drop at 15 s, "has quit"
   only on Drop or deliberate leave) and add P2, P3, P4 as new numbered entries in Polish with "Decyzja właściciela
   19.12 (ADR-0047)"; P1 is retired by 8.10 (match-reconnect.md section 7), so no entry.

### minor

2. `src/content/src/save_file.cpp:300-304`: `decodeSession` checks `kNoHand` only against an empty MP block; it does
   not require the header's and the session's `localHand` to agree. Failure: a damaged or hand-made file with header
   `kNoHand` and session hand 2 (rows present) passes `readSaveHeader`, `readSaveSession` and `readSave`; list code that
   decides from the header and load code that uses the session then disagree about whose save it is. Fix: in
   `decodeSession`, return false when `header.localHand != session.localHand`; add a `SECTION` to
   `tests/content/save_file_bounds_test.cpp` ("The no-hand sentinel is valid only for a save with network hands" case)
   with mismatched hands expecting `Corrupt`.
3. `src/host/src/peer_router.cpp:434-438` and `:468-473`: a peer that connects while the phase is not Lobby is kept as
   `awaitingRejoin` for 8 s, and that flag survives the router's return to the Lobby phase (`endMatch`, `enterLobby`).
   Failure: a joiner whose connect lands in the last frames of a match and whose `LobbyJoin` arrives after the room
   reopened is disconnected with `GameInProgress` although the room is open; a retry works. Fix: in the `LobbyJoin`
   branch at `:468`, when `m_phase == RouterPhase::Lobby`, clear `awaitingRejoin`, call `m_room.addPeer` and
   `m_rtt.connected` as the `Connected` branch at `:439-441` does, then `routeData` the message; or clear the flag for
   all members in `enterLobby` and `endMatch` together with the room add.

### Comments

No added comment in the range carries history, slice or ADR numbers, document links or commented-out code; no cleanup
task needed for this range.

## Honesty of reports

Commit and status claims match the code: every 8.8 slice's message and state appears as described, and 8.9a's
container matches section 5 and the slice entry. The one gap is finding 1, which ADR-0047 assigned to the documents
and no slice took.
