# AU risk 1b: sim state saved and hashed (627dc3c..main, without fog/player_view)

Verdict: approve with fixes. 0 blocker, 0 major, 3 minor. Status partial (budget): see "Not covered".

Method: `git diff 627dc3c main -- src/sim` read file by file (fog.*, player_view.* skipped), plus the
save_file.cpp diff (changed lines only), the save tests in tests/sim/world_save_test.cpp. Save, load, hash and
schema all run through one `visit` per type (World::visit, EventState::visit, Group::visit, Terrain::visit), so a
field that is saved is also hashed and fingerprinted; kWorldSaveVersion 80 -> 91 with a history row per bump.

## State members checked

| Member | Saved | Hashed | Load check | Note |
|---|---|---|---|---|
| World::m_missionEvents (EventState: events, fired, logs) | yes, world_save.cpp:276 | yes (same visit) | isValid(types, tick) | covered by tests (world_save_test.cpp:718, 774, 806) |
| Group::hungerTimer | yes, group.hpp:128 | yes | none | finding 2 |
| OrderGroupFeed::hungryOnly (queued command, event walk action) | yes, command_visit.hpp:111 | yes | n/a | version 91 |
| World::m_fog | yes, world_save.cpp:458 | yes | houseTypesBelow | internals: other reviewer |
| World::m_fieldWrites, Terrain::m_tileWrites/m_vertexWrites | no | no | n/a | transient: cleared at tick start (world.cpp:971-973), drained at end (rememberChangedTiles); proven empty-equivalent across a save |
| World::m_advancing | no | no | n/a | set/cleared inside one unit update (unit_walk.cpp:310, 369), no early return between |
| World::m_equipCosts | no | no | n/a | built from definitions in the constructor (world.cpp:145), config not state |
| plan index (m_planKeys/m_planOnTile) | derived | no | rebuilt | housePlanHolds unindex/reindex keeps a sorted unique-key index, equal to rebuildPlanIndex (plan.cpp:51-89) |
| m_events (MissionMessage, UnitAttacked, TroopHungry) | no | no | n/a | output; updateEvents reads only the current tick's events |

Determinism scan of the added lines (unordered containers, float/double, std::hash, pointer casts): none.
New loops are in fixed order (reachableWalkTarget dy/dx ascending, recheckPlans slot order, journals
stable-sorted by tile). Group split copies hungerTimer; new groups start at 0 (world.cpp, barracks.cpp,
group_split.cpp).

## Findings

[minor] src/sim/src/field_growth.cpp:50 — growFields changes `field->age` in place without an
`m_fieldWrites` row, unlike setField and both erasures (build_dig.cpp:91, build_field.cpp:251). In Dynamic fog,
rememberChangedTiles (world_fields.cpp:176-190) builds the "before" look from liveTile, so a stage change that
also swaps the object is remembered with the old object but the new fieldAge, and an age-only stage change
(keepObject) is not remembered at all: a hand's grey field shows the live crop stage. Deterministic and saved,
so no desync or save/load defect; a fog-fidelity leak only (sim decisions read only fieldKind, build_query.cpp
Ground::fieldAt). Fix: in field_growth.cpp, inside `if (after && after != before)` (line 56) add
`m_fieldWrites.emplace_back(tile, FieldEntry{*field with age set to the age before ++})` — capture
`const FieldEntry old = *field;` before line 50 and push `old` there. No other call site. Hand to the fog reviewer
if it owns seenTiles fidelity.

[minor] src/sim/include/kr/sim/group.hpp:128 — `hungerTimer` is loaded without a range check; a corrupt save with
hungerTimer above GroupRules::hungerRepeat loads and delays the next TroopHungry, breaking the project's rule that
a load takes only state the sim can produce. Fix: in world_save.cpp:359-361 add
`ar.check(group.hungerTimer <= self.m_unitDefinitions.group.hungerRepeat);` in the same forEach; add a
reject case beside "A load rejects group order state the orders cannot produce" (tests/sim/group_order_test.cpp:700).

[minor, uncertain, outside sim] src/content/src/save_file.cpp (encodeControllers) — AI controller state is saved
as opaque versioned bytes, outside the sim state hash; a controller of unknown kind/version "starts fresh". For
Phase 8 lockstep, an AI-state divergence is detected only once it issues different commands (m_pending is hashed),
and the AI reacts to m_events (UnitAttacked) that are not saved: whether a save between a tick and the AI's read
of its events loses a reaction depends on the game loop order, not verified here. Suggest the AI-state reviewer
or the long determinism run (save at a tick where UnitAttacked fires for an AI hand) checks it.

No other findings. EventState load: counts bounded (kMaxMissionEvents, kMaxEventActions, kMaxGoalNodes), unknown
action index fails, filter/condition validated, logs bounded by fired message actions and the tick. Event walk
actions with a bad direction or tile load but are rejected safely at fire time by orderGroupWalk.

## Missing critical tests

1. Dynamic fog, save/load across terrain and field changes in grey: hand A explores a field and a dig site,
   loses sight, a road/dig/field-stage change happens in grey; save at tick N, load, run M ticks; state hash and
   seenTiles equal the uninterrupted run (covers rememberChangedTiles + journals + recheckPlans after load).
   Place in tests/sim/fog_test.cpp or as a scenario if the vocabulary has save/load.
2. recheckPlans after load: a plan of hand A on a tile that changes in A's view in the first tick after a load
   is removed in the same tick as in the uninterrupted run (same hash, same PlanRemoved).
3. Group hunger timer: save while hungerTimer is mid-countdown, load, TroopHungry fires at the same tick and the
   hash matches (scenarios troop_hungry_*.json cover behaviour, not save/load).
4. Load reject of hungerTimer > hungerRepeat (with finding 2).

Already covered: mission events and logs (world_save_test.cpp:718-843), feed hungryOnly via the version test,
fog save/load hash (fog_test.cpp:150, 167).

## Not covered (budget)

- save_file.cpp decode paths in full (only changed lines read; notice/controller bounds look sane).
- campaign progress state (session.campaignId/campaignMission are session-level, not sim; not traced further).
- house_test/world_check: the Dying-house lock skip (world_check.cpp:111) not traced against the B-026 test.
- sim/CMakeLists.txt, hand_stats, snapshot, house_work diffs are comment-only or trivial; skimmed.

## Remainder

Verdict: approve with fixes. 0 blocker, 1 major, 3 minor (one uncertain). Method: save_file.cpp read in full
(encode and decode of every block), then each block followed to where it lands: Shell::currentSave and
Shell::loadMatch/enterMatch (src/game/src/shell.cpp:562-580, 709-817), GameSession and MatchScreen, NoticeLog and
MessageStack restore, content::restoreControllers and ai::restoreController/ClassicController::restoreState; the
Dying-house skip (world_check.cpp:111-114, commit e352947a) against destroyHouse and its B-026 test; the campaign
ref from save to recordCampaignWin. Parser robustness skipped (3-parsers.md).

Block by block: header (display; worldVersion and fingerprint gate the load), session colours, look, localHand,
camera, deletedMessages, notices + noticesUnseen, campaignId/mission, lastSaveName: all restored (shell.cpp:719-746,
781-797; match_screen.cpp:114-116). session.seed and session/header mode are not read back but stay in
m_saveTemplate and are rewritten unchanged; mode lives in the world (chartPeriod), the seed in the world RNG, so
nothing is lost. header.localHand is display only and is not cross-checked with session.localHand (harmless, one
writer). startSnapshot and commandLog go to restoreHistory unchanged. world goes through sim::loadWorld (other
reviewers). Controllers: see finding 2. ClassicController state (positions, responding, fired) is complete;
m_started is derived by design (classic_controller.hpp:95-97).

### Findings

[major] src/game/src/game_session.hpp:128-130,205 (with match_screen.cpp:111, 408-411; shell.cpp:403-408) — a loaded
save of a decided match has no outcome: m_outcome is set only from a HandWon/HandLost event of a tick this session
ran (game_session.cpp:49-62), and the sim fires those once (goal.cpp:161-167); World::handOutcome stays Won in the
save but nobody reads it on load. Failure: campaign mission won, Hold popup "Continue" (keep playing), save; or the
autosave written when the results open (match_screen.cpp:155-158) and the game closed before a results button. Load
it, Quit: matchOutcome() is empty, results say "Mission canceled", EndMatch carries MatchResult::Quit, and
recordCampaignWin is never called: the win is lost and the mission must be replayed. The comment at
game_session.hpp:128-129 says this is deliberate, so it may be a decision that did not weigh campaigns; Remake's
behaviour after loading a won save not verified. Fix: add `void GameSession::adoptSavedOutcome()` that sets
`m_outcome` from `m_world.handOutcome(m_localHand)` when it is not Playing, leaving `m_outcomeHeld` false; call it in
the MatchScreen constructor right after `m_session.setLocalHand(...)` (match_screen.cpp:111) (a new match starts
Playing, so it is a no-op there); reword game_session.hpp:128-129 ("or by the loaded save"). Owner decision whether
Quit of a loaded won match counts as a win (recommended: yes, as the world says Won for good).

[minor] src/content/src/controller_set.cpp:61-66 — a saved controller the factory cannot rebuild (unknown kind,
setup version or setup bytes loadAiSetup refuses) is dropped silently; loadSave already returned Ok, so the match
loads with that AI hand idle forever and no message. Neither duplicate hands nor a controller on the local or a
Human hand are rejected (decodeControllers bounds only hand < kMaxPlayers, save_file.cpp:276-277), so a damaged save
can hand the player's hand to an AI. ADR-0030 promises "a save always restores who plays" (save_file.hpp:88-89).
Fix: make restoreControllers return std::optional (empty when any part fails to rebuild, a hand repeats, or
`world.handController(hand) != sim::HandController::AI` — pass the world); in Shell::loadMatch
(shell.cpp:709-748) call it before enterMatch and fail the load like a Corrupt save ("cannot load"), passing the
built vector into enterMatch instead of rebuilding at shell.cpp:790-794. Callers to update:
tests/content/controller_save_test.cpp:81, tests/content/scenario_files_test.cpp:89.

[minor, uncertain] src/content/src/original_map.cpp:512-513 with src/sim/src/world_houses.cpp:511 — mission houses
are inserted with no placement check (insertBuiltHouse, world_houses.cpp:48-62), while Remake refuses a SET_HOUSE
it cannot place (KM_MissionScript_Standard.pas:362-366, CanPlaceHouseFromScript). With two overlapping houses,
destroyHouse sets TileLock::None on every plan tile, the shared ones included; the living house then lacks its locks
and housesMatchTerrain (world_check.cpp:115-132) rejects every later save of the match: "cannot load". Uncertain:
whether any shipped mission has overlapping houses (not checked). Fix (Remake parity): in original_map.cpp before
line 513, skip a house whose plan tiles are off the map or already locked, with a note like the other skipped
commands; alternative in sim: in destroyHouse's tile loop leave a tile locked when another living house's plan
covers it.

[minor] src/content/src/save_file.cpp:385-393 (and shell.cpp:725-726) — the start snapshot and command log are
carried without any consistency check against the world: the snapshot is never loaded and the log's last tick is
not bounded by the saved tick (header.gameTicks / world tickCount). A save whose history does not lead to its world
loads fine and passes the broken history into every later save; it only shows when a replay or desync tool uses
it. Fix: in loadSave after loadWorld (save_file.cpp:403) reject when `!commandLog.empty() && commandLog.back().tick
>= world.tickCount()`; optionally loadWorld the snapshot into a second makeRulesWorld(data) and reject on failure
(cost: one extra world load).

Dying-house lock check (part 2): sound. destroyHouse clears every plan tile lock before the kill
(world_houses.cpp:508-511) for every build state, so skipping the footprint fold for a not-alive house is exact;
all per-house checks above line 111 still run for it, and stray footprint locks under a Dying house are still
rejected by the final loop (planned 0 forbids footprint locks, world_check.cpp:129-132). The B-026 test
(world_save_test.cpp "A world saved between destroyHouse and the sweep loads and ticks the same") covers the load
and the next tick for a Done house.

Campaign progress (part 3): campaignId/mission round-trip (save_file_test.cpp:225) and are restored into
m_matchCampaign (shell.cpp:737-742); an unknown id only warns at recordCampaignWin. The gap is finding 1.

### Missing tests

1. Load of a decided match (finding 1): world with the local hand Won, saved and loaded through GameSession or
   MatchScreen (no UI); matchOutcome() is Won and outcomeHeld() false. A game-module test, or a content-level
   helper test if MatchScreen needs a window.
2. restoreControllers with an unknown kind, a duplicate hand, and a controller on a Human hand: the load fails
   (tests/content/controller_save_test.cpp).
3. Mission with two overlapping SET_HOUSE: the second is skipped with a note; or, with the sim fix, destroy one
   and the save still loads (tests/content or a scenario if the vocabulary places houses).
4. Dying house with a stray House lock left on one plan tile: loadWorld rejects it (keeps the B-026 skip strict);
   and the B-026 case for a Fenced and a Wood site.
5. Command log with an entry at or past the saved tick: loadSave returns Corrupt (save_file_test.cpp).
