# E6 mapping (ADR-0031 slice E6)

Pinned to the working tree on branch `fix/sim-f164-diagnose` (main plus uncommitted F-164 sim edits; E5a, E5b-1, E5b-2 are in; world save is v90, `src/sim/include/kr/sim/world_save.hpp:20`). Paths relative to the repo root. Excerpts verbatim. Not verified: nothing built or run; the `.dat` binaries; the Remake coordinate convention of `FogRevealCircle` (see 5); the file layout of the sim fog `.cpp` beyond the excerpts in 2.1a. Completed in a second pass (2026-12-07): the P4 alliance fact (5.1), the `FogRevealCircle` convention (5.2), and measured sizes (6).

## 1. Spec and the conflict that decides the slice

- docs/status.md:65 `| E6 | Zdarzenia | `fogShare`, `coverFog`, `reveal`, `revealAroundOwn`, importer P4, P5 | ~250 |` (no read/write size yet).
- docs/design/mission-events.md:296 E6 row: "`fogShare` as fog-group input, start actions `coverFog` (with the explored rule), `reveal`, `revealAroundOwn` in the pinned start order; importer P4, P5; visible: TPR01 start view. After fog S1-S4".
- Vocabulary: mission-events.md:101-108 (start actions table), :113-118 (fogShare), :170-186 (JSON: top-level `"fogShare": [[0,1]]`, `"start": [{"coverFog":{"hand":0}}, {"reveal":{"hand":0,"at":[40,62],"radius":12}}]`), :75-77 start order ("fog group formation (with `fogShare`), the initial stamps of `WorldBuilder`, the `.dat` `!CLEAR_UP` discs (fog S4), then the `start` list"), :268-278 tests (tile sets of reveal and revealAroundOwn through the stamp test, radii 4/9/16 and 10/13/18, outside tile unexplored at tick 1, importer fails on a one-way `PlayerShareFog`).
- Patterns (Observable), docs/research/kam-remake/campaign-scripts-difficulty.md:16-17: P4 `PlayerShareFog(a,b,false)` both directions in TSK07,08,14,15,16,18,20 and TPR01,02,03,05 (11); P5 `FogCoverAll(0)`, circle around every own unit (r 4 civilian, 9 fighter, 16 scout) and house (10 / 13 store, barracks, hall / 18 tower), then fixed circles (TPR01 9, TPR02 7, TPR03 9, TPR05 3).

**Conflict in the specs (owner-relevant).** ADR-0031 "Start" and mission-events.md:113-118 make `fogShare` an input to fog group formation. ADR-0029 removed fog groups: docs/decisions/0029-fog-of-war.md:23-24 "Hand Y receives hand X's reveals iff `alliance(X, Y)` is `Ally`. The relation is directed and not transitive. ... There are no fog groups." and :63-65 "**Fog-share input.** Superseded in session 144: `fogShare` forms no groups; sharing is the directed `Ally` relation alone ... Whether a scripted exclusion is still needed is open, to be decided with the mission events slices (TODO)." So E6's P4 half has no input to feed today. The coverFog rule "importer requires the hand to be alone in its fog group" (mission-events.md:105) is moot too: cover clears the hand's own plane only (Remake `FogCoverAll(0)` is per hand, research fog-of-war-model.md:55).

Code facts for the decision: receivers are derived, not stored: src/sim/src/world.cpp:860-865 `FogReceivers World::fogReceivers() const noexcept { ... receivers[hand] = ~m_enemies[hand] & kAllHands & ~(1U << hand);`; `FogState::update` and `rebuildViewers` take them (src/sim/include/kr/sim/fog.hpp:122-129). A scripted exclusion therefore needs one new saved `World` field (per hand mask of hands it does not receive from), ANDed into `fogReceivers()`. Remake (Observable): sharing is directional per pair, default true, only between allies (docs/research/kam-remake/fog-of-war-model.md:45,56; `KM_ScriptingActions.pas:457-486`).

## 2. Code to change (verbatim)

### 2.1 sim: `FogState` has `explore` and `exploreAll`, no cover

src/sim/include/kr/sim/fog.hpp:130-135:
```
        // Mission start reveals (`!CLEAR_UP`, fog-of-war.md "Mission data"): `explored` of `hand` and its
        // receivers, never `visible`, for the tiles a unit standing at the tile left-above `vertex` would
        // stamp with sight `radius` (none for a negative one), or for the whole map. A hand >= kMaxPlayers
        // has none.
        void explore(std::uint8_t hand, TilePos vertex, std::int32_t radius);
        void exploreAll(std::uint8_t hand);
```
Add `void cover(std::uint8_t hand)`: zero `m_explored[hand]` (member at :275-276 `std::array<std::vector<std::uint8_t>, kMaxPlayers> m_explored; // per hand, a bit per tile; empty = none`); in dynamic mode then set the bit of every tile with `m_viewers[hand] > 0` or a feeder's viewer (the read rule of `isVisible`, :160; `m_viewerHands` :285 is the per-tile mask), so visible implies explored (ADR-0031 "Start"). Cover touches the hand alone, not its receivers. `World` wrappers at src/sim/include/kr/sim/world.hpp:147-155:
```
        void startFog(FogMode mode);
        // After startFog, before tick 1: the mission's `!CLEAR_UP` (FogState::explore / exploreAll).
        void exploreFog(std::uint8_t hand, TilePos vertex, std::int32_t radius) {
            m_fog.explore(hand, vertex, radius);
        }
        void exploreFogAll(std::uint8_t hand) { m_fog.exploreAll(hand); }
```
add `coverFog(hand)` beside them. `explored` is saved already (ADR-0029 "Save and hash"), so cover and reveal change no layout.

### 2.2 content: where the start list goes

src/content/src/world_assembly.cpp:474-523 `buildWorld`; the insertion point is the comment at :514, after the `!CLEAR_UP` loop:
```
        // ADR-0029 start order: the initial stamps (startFog), `!CLEAR_UP`, then the mission's start actions.
        // The discs are not kept: the first-storehouse rule was dropped in S7, as no mission needs it.
        for (const MissionClearUp& clearUp : map.clearUps) {
            if (clearUp.all) {
                world.exploreFogAll(clearUp.hand);
            } else {
                world.exploreFog(clearUp.hand, {clearUp.at.x + 1, clearUp.at.y + 1}, clearUp.radius);
            }
        }
        // The mission's start actions (ADR-0031 E6) go here.
```
`clearUp.at` is the 0-based `.dat` tile and `+1` makes the vertex "left-above" (verify against Remake `KM_ScriptingActions.pas:2317-2330` and the CLEAR_UP path `mission/KM_MissionScript_Standard.pas:354` which the research cites at fog-of-war-player.md:81). The same lines show `world.startFog(fog)` at :497 and the fog mode parameter. Events are already handed over at :492 `world.setMissionEvents(toSimEvents(map.events, map.groups, placed.groups, ...))`; `placed` (`PopulatedIds`) gives the ids of populated groups and, to check, units and houses, which `revealAroundOwn` needs: iterate the hand's living units and houses in `world` pools, radius by kind from the file.

OriginalMap carries `data::MissionEvents events` (src/content/include/kr/content/original_map.hpp:183-185); the scenario path sets it at src/content/src/scenario_build.cpp:421 `imported.map->events = {.events = file.events};` (per E5b map) and `ScenarioFile::events` at src/content/include/kr/content/scenario_file.hpp:576. `MissionEvents` (src/data/include/kr/data/mission_events.hpp:138-142) is `{ std::vector<MissionEvent> events; }` only: add `std::vector<StartAction> start` and `std::vector<std::array<std::uint8_t,2>> fogShare` (if adopted).

### 2.3 data: file reader and writer

Root keys are closed at src/data/src/mission_events.cpp:363 `jf::checkKeys(root, {"version", "events"}, error) &&` (events required at :365). Change to `{"version", "fogShare", "start", "events"}` with `events` still required (design JSON has all three; an E6-only file with no events is legal for TPR01? TPR01 has the tick-100 message, so events exist; make `events` optional anyway, a mission with only start actions is real: TPR05/TPR02 have no OnTick events). Writer :399-400 `writer.addInt("version", kMissionEventsVersion); writer.beginArray("events");` writes `fogShare` and `start` only when non-empty (the file stays byte-identical for existing missions). Version stays 1 (additive keys, strict reader rejects them in older readers only, and no file is shipped outside the build): recommendation, no bump. New neutral structs in mission_events.hpp: `CoverFogAction{hand}`, `RevealAction{hand, EventTile at, radius}`, `RevealAroundOwnAction{hand, unitRadius {civilian, warrior, scout}, houseRadius {normal, store, tower}}`, variant `StartAction`; header comment at :16-28 documents the layout and gets the new keys. `RevealAroundOwn` JSON per design :107 (`units`, `houses` radii in the file, never in code); concrete keys are the implementer's (suggest `"units": {"citizen": 4, "warrior": 9, "scout": 16}`, `"houses": {"default": 10, "store": 13, "tower": 18}`, "store" covering store, barracks and town hall as the script does).

### 2.4 asset_import: P4/P5 reader

src/../tools/asset_import/src/campaign_script.cpp:86-91 already claims every line as Deferred:
```
            if (startsWithAny(line, {"setupai(", "unitsrandomhungerset(", "actions.playersharefog(",
                                     "actions.fogcoverall(", "actions.fogrevealcircle(", "actions.grouporder",
                                     "actions.unitblock(", "ifnotbunitsattacked", "ifnotbmessageshowed",
                                     "if((states.", "bunitsattacked:=", "bmessageshowed:="}) ||
                line.find(":=states.groupat(") != std::string::npos) {
                return LineRole::Deferred;
```
and :102-104 `if (name == "setupai" || name == "unitsrandomhungerset" || name == "housesightrange" || name == "unitsightrange") { return LineRole::Deferred; }` (the two helper functions are skipped whole, so the importer must read their bodies itself to confirm the radii tables; do not trust them). The reader to extend is `importMissionEvents` in tools/asset_import/src/event_script.cpp (E5b map section 2.5 describes its structure: P10 procedure, `variables` from `name[k]:=states.groupat`, helpers `lower`, `parseNumber`, `splitArguments`, matcher pattern `importArmiesDead`); not re-read for this map.

The OnMissionStart text to match, from the install, TPR01 (`D:\Gry\KaM Remake Beta r16397\Campaigns\The Peasants Rebellion\TPR01\TPR01.script:75-98`, tabs):
```
	//Disable Sharing Fog With Ally
	Actions.PlayerShareFog(0, 1, false);
	Actions.PlayerShareFog(1, 0, false);
	Actions.PlayerShareFog(0, 2, false);
	Actions.PlayerShareFog(2, 0, false);
	//Cover All In Fog
	Actions.FogCoverAll(0);
	//Reveal Terrain For Units And Buildings
	aUnits := States.PlayerGetAllUnits(0);
	for i := 0 to Length(aUnits) -1 do
		Actions.FogRevealCircle(0, States.UnitPositionX(aUnits[i]), States.UnitPositionY(aUnits[i]), UnitSightRange(aUnits[i]));
	aHouses := States.PlayerGetAllHouses(0);
	for j := 0 to Length(aHouses) -1 do
		Actions.FogRevealCircle(0, States.HousePositionX(aHouses[j]), States.HousePositionY(aHouses[j]), HouseSightRange(aHouses[j]));
	//Reveal certain areas of the Map to Player0
	Actions.FogRevealCircle(0, 25, 12, 17);
	...
	Actions.FogRevealCircle(0, 35, 44, 12);
```
Helpers (TPR01.script:35-53): `HouseSightRange` `0..10, 12..16, 19, 20, 22..29: 10; 11, 18, 21: 13; 17: 18`; `UnitSightRange` `0..13: 4; 14..20, 22..27: 9; 21: 16`. Variants found by grep (Observable text, not whole-file read): TPR02 (`TPR02.script:30-47`) has four ShareFog lines (0-1, 0-2), unit loop, 7 fixed circles and no `HouseSightRange`, so no house loop and no hunger procedure; TPR03 (`:133-157`) shares only 0-1, has the house loop, 9 circles; TPR05 (`:64-77`) four ShareFog lines, unit loop only, 3 circles. TSK07, 08, 14, 15, 16, 18, 20 carry the ShareFog pair per the research and the mission matrix (`docs/research/kam-remake/mission-matrix/tsk-11-20.md`: "`PlayerShareFog(0,h,False)` and `(h,0,False)` (TSK14, 15, 16, 18 with h=3; TSK20 with h=1) ... Harmless copy where hand 3 is absent or hostile"); their exact lines were not read. TPR01's script file is 106 lines; the P3 call `UnitsRandomHungerSet();` is E7.

## 3. What each action means in our model

| Script | Start action | Notes |
|---|---|---|
| `PlayerShareFog(a,b,false)` x2 | `fogShare [a,b]` | needs the decision in section 5.1 |
| `FogCoverAll(0)` | `coverFog {hand: 0}` | `FogState::cover`, section 2.1 |
| unit loop with `UnitSightRange` and house loop with `HouseSightRange` | one `revealAroundOwn` | radii and the type classes come from the importer's reading of the two helpers; units in the `0..13`, `14..20 22..27`, `21` classes are Remake unit type indices; content maps them from our unit type keys |
| `FogRevealCircle(0,x,y,r)` | `reveal {hand, at, radius}` | `at` 0-based tile (importer converts the script's 1-based coordinates as E4 did for groups), `world.exploreFog(hand, vertex, radius)` |

## 4. Save version

`explored` is saved: no change. Only the fogShare mask (if adopted) adds a `World::visitFields` field: bump v90 to v91 (`world_save.hpp:20`), add the history row in tests/sim/world_save_test.cpp (history table near :379-380 per the E5b map, fingerprint test :1418), and mind S3f/S3-era merge order (check `docs/status.md` for any slice holding v91). Without the mask: no bump.

## 5. Open decisions

1. **P4 `fogShare` after ADR-0029.** Options: (a) a saved per-hand "does not receive from" mask in `World`, set from the file's `fogShare` at start, folded into `fogReceivers()` (+ save v91, about 40 lines sim + test); (b) drop P4: the importer verifies the shape and writes nothing.

   **Fact settled (Observable, 2026-12-07; read-only check of the install's `.dat` files).** In the 11 P4 missions, 7 missions and 10 of the 14 pairs are hands that are mutually `Ally` in the `.dat` (each side's `!SET_ALLIANCE other 1` inside its own `!SET_CURR_PLAYER` block). Under ADR-0029 alone those pairs share fog both ways; the script switches both directions off. Pair table (script lines in `Campaigns/<campaign>/<M>/<M>.script`, `.dat` lines in `<M>.dat`):

   | Mission | Script pairs (both directions) | `.dat` relation | Mutually Ally? |
   |---|---|---|---|
   | TPR01 | 0-1, 0-2 (`.script:76-79`) | 0->1,2 `.dat:41-42`; 1->0 `:242`; 2->0 `:380` all `1` | yes, both pairs |
   | TPR02 | 0-1, 0-2 (`:30-33`) | 0->1,2 `.dat:36-37`; 1->0 `:80`; 2->0 `:177` | yes, both pairs |
   | TPR03 | 0-1 (`:133-134`) | 0->1 `.dat:37`; 1->0 `:155` | yes |
   | TPR05 | 0-1, 0-2 (`:64-67`) | 0->1,2 `.dat:40-41`; 1->0 `:84`; 2->0 `:179` | yes, both pairs |
   | TSK07 | 0-4 (`:192-193`) | 0->4 `.dat:56` `1`; 4->0 `:554` `1` | yes |
   | TSK14 | 0-3 (`:175-176`) | 0->3 `.dat:44` `1`; 3->0 `:1167` `1` | yes |
   | TSK20 | 0-1 (`:214-215`) | 0->1 `.dat:54` `1`; 1->0 `:182` `1` | yes |
   | TSK15 | 0-3 (`:188-189`) | 0->3 `.dat:44` `0`; 3->0 `:1076` `0` | no, mutual Enemy |
   | TSK16 | 0-3 (`:189-190`) | 0->3 `.dat:41` `0`; 3->0 `:829` `0` | no, mutual Enemy |
   | TSK08 | 0-4 (`:183-184`) | the `.dat` has hands 0-3 only | no, hand 4 absent |
   | TSK18 | 0-3 (`:175-176`) | the `.dat` has hands 0-1 only | no, hand 3 absent |

   (TSK scripts are under `Campaigns/The Shattered Kingdom`, TPR under `The Peasants Rebellion`.) So the "harmless copy" in the matrix holds for 4 of the 11 missions only; for TPR01-03, 05 and TSK07, 14, 20 dropping P4 would let the allied story hand's sight reach the player's fog (and TPR01/02/05 hand 0's reveals reach hands 1 and 2), which is a visible, Observable difference from r16397. Outside the 11: the install has the same pattern in more campaigns (TCK01-20 mostly with `0-h`, TBK04/08/12, OER04/06/08/09/12/14, OFL11, plus `PlayerShareFog(..., true)` re-enabling in OER04 `.script:282-312`); these are not in the P1-P11 scope and not checked against the `.dat` files here. Note the Remake call is directed per pair; all in-scope scripts call both directions, while one-way calls exist outside scope (TBK08 `1..3 -> 4` only, TBK09 `PlayerShareFogCompliment`), so the importer must accept only the two-way form (design test: one-way fails).

   Code fact that sharpens (a): `FogState::explore`/`exploreAll` write to the hand's plane and to every receiver's plane (src/sim/src/fog.cpp:221-236 `exploredPlanes`: `(1U << hand) | m_receivers[hand]`), and `m_receivers` is fed by `fogReceivers()`. So the mask must be folded into `fogReceivers()` before `startFog`, otherwise the `coverFog`/`reveal` start actions of hand 0 also reveal for the allied hands 1, 2. Also order: with no mask the initial stamps (`startFog`) of an allied hand's units already explore hand 0's plane before `cover` runs; with the mask they do not.

   **Recommendation: (a)**, per-hand no-share mask, save v91. Reason: the owner's rule that the reference is r16397 observable behaviour, and 7 of the 11 missions pair allied hands. (b) is cheaper (no sim, no save bump) but is a visible deviation in 7 missions; if chosen it must be recorded in deviations.md (Polish). The mask is also the only way to make a scripted `fogShare` real for later mission scripting. Needs the owner (amends ADR-0029 "Fog-share input" and ADR-0031 "Start").
2. **Reveal coordinates (settled, Observable/Internal).** Observable: `FogRevealCircle(hand, X, Y, r)` takes `X, Y` as 1-based tile coordinates: `KM_ScriptingActions.pas:2320-2323` guards `gTerrain.TileInMapCoords(X,Y)` (= `X >= 1 and X <= fMapX - 1`, `KM_Terrain.pas:1137-1141`) and passes `KMPoint(X, Y)` to `FogOfWar.RevealCircle` unchanged; `States.UnitPositionX` returns `U.Position.X` (`KM_ScriptingStates.pas:5002-5012`, 1-based tile) and `States.HousePositionX` returns `H.Entrance.X` (`:3075-3085`, the house's entrance tile, not its anchor). The `.dat` `CLEAR_UP` calls the same routine with `KMPoint(P[0]+1, P[1]+1)` (`KM_MissionScript_Standard.pas:354`), where `P` is the 0-based `.dat` tile. Internal: `RevealCircle` (`KM_FogOfWar.pas:148-181`) lights vertex array cells within `Sqr(dx)+Sqr(dy) <= Sqr(r)` around the point, no further offset. Conclusion for our side: our vertex argument of `FogState::explore` equals the script's `(X, Y)` verbatim, which is `at + 1` for a 0-based tile `at` (the same convention as the existing `!CLEAR_UP` call, world_assembly.cpp:50). So the importer converts a script circle `(X, Y)` to `reveal.at = (X-1, Y-1)` (0-based tile; `world.exploreFog` then adds 1), and `revealAroundOwn` uses each unit's 0-based tile and each house's entrance tile (not its anchor; check how our `Houses` expose the entrance) with the same `+1`. Not verified by running: the equality of our disc and Remake's tile test (`CheckTileRev`, not read); the existing `!CLEAR_UP` tests already pin the disc rule, and this slice reuses it. Not an owner question.
3. **File version.** Recommendation: stay at 1 (additive).
4. **Reveal radii.** ADR-0031 and design question 2: script radii for the start view only; already recommended (owner may have answered; check status).

## 6. Reads beyond the excerpts, writes, size, split

Section 6 items closed: all reads listed by the first mapper are measured below (not re-excerpted; the implementer reads the named spans).

## Decisions needed (owner)

One: per-hand no-share mask with save v91 (option a, in slice E6a) versus dropping P4 (option b). Recommendation (a): 7 of the 11 P4 missions (TPR01, 02, 03, 05, TSK07, 14, 20) pair hands that are mutually Ally in the `.dat`, so dropping P4 changes what the player sees in r16397 observably; (b) saves one opus slice (E6a shrinks to 270/70 and no save bump) but needs a deviations.md entry. Everything else in this note is Internal or settled (coordinates 5.2, file version stays 1).

MEASURED 2026-12-07 (replaces the estimates above, which undercounted: the measured total is ~1,500 read and ~710 write). Rule: ~100k tokens per 1,000 lines read plus written, so opus (150k - 40k) fits ~1,100 lines and sonnet (100k - 40k) ~650. Spans: fog.cpp:221-285 plus the dynamic viewer rule and fog.hpp:125-165, :270-290 (185); world.cpp:846-870 and world.hpp:140-160 (45); save, only with 5.1a (100); data mission_events.hpp 164 + mission_events.cpp:340-453 and `readEvent` pattern 150 + mission_events_test.cpp 131 (445); content world_assembly.cpp:474-525 + original_map.cpp:445-500 + scenario_build.cpp/scenario_file.hpp wiring (177) + README 40 + two fog scenario models 80 (297); importer campaign_script.cpp:60-205 + event_script.cpp helpers and `importArmiesDead` model + campaign_script_test.cpp model (~420). Write: sim 80, data 170 incl. test, content 150, JSON 120, importer 230 incl. tests.

| Part | Scope | Model | Read | Write |
|---|---|---|---|---|
| E6a | sim `FogState::cover`, `World::coverFog`, no-share mask folded into `fogReceivers()`, save v91 with history and fingerprint rows (without the mask: 270/70, no bump) | opus (sim, save) | ~370 | ~110 |
| E6b | importer P4/P5: prologue matcher, helper radius verification, `(X-1, Y-1)` conversion, events files of the 11 missions, importer tests (synthetic plus real TPR01/02/03/05 and a TSK `[kam-remake]`), refuses a one-way pair | sonnet | ~420 | ~230 |
| E6c1 | data `fogShare`/`start` keys, structs, reader, writer, round-trip test | sonnet | ~445 | ~170 |
| E6c2 | content: apply the start list in `buildWorld` after the `!CLEAR_UP` loop, `revealAroundOwn` loops, scenario keys, scenarios `start_cover_reveal.json` (classic, dynamic), `start_reveal_around_own.json`, `start_fogshare.json` | sonnet | ~300 | ~230 (120 JSON) |

Order: E6a and E6c1 in parallel (no shared files), then E6c2 (needs both) and E6b (needs E6c1's format). Visible result only after all four: TPR01 starts covered with the script's circles. The old E6a (700/330) and E6b (420/230) figures are void; E6b is unchanged.

## 7. Scenarios to add (ADR-0017)

Vocabulary exists: a `fog` header (`classic`/`dynamic`) and fog expectations from the fog slices (grep `explored` in src/content/src/scenario_expect_table.cpp; `scenario_file.hpp:568` mentions `"explored": "all"`). New: top-level `start` and `fogShare` keys parsed by the shared data reader (design :261-265).
- `start_cover_reveal.json`: hand 0 with a unit, `start: [coverFog {hand 0}, reveal {hand 0, at, radius}]`, `fog: classic`; expect the disc tiles explored at tick 1 and a tile outside not (and the unit's own stamp area unexplored in classic: Observable per `FogCoverAll`, then only the `FogRevealCircle`).
- Same under `fog: dynamic`: tiles under own sight explored (explored = viewers > 0), proving the amended rule.
- `start_reveal_around_own.json`: a citizen, a warrior, a scout and a store with radii 4/9/16/13 from the file; explored sets match the stamp rule.
- If 5.1a: two allied hands with `fogShare [[0,1]]`: hand 1's unit does not explore for hand 0, and a save and load mid-run keeps it (the scenario common checks give the save/load and replay hash free).
Not tested: the radii constants, which come from the file.
