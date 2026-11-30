# Review: house unlock tree (design note)

Target: [house-unlock.md](../house-unlock.md) (uncommitted), against R = [research](../../research/kam-remake/house-unlock.md),
the TSK campaign scripts and `.dat` files of the r16397 installation (read as text), and `src/sim`, `src/content`,
`src/ui` where the note makes claims.

**Verdict: request changes.** The Observable part and the "what exists" map are accurate. The central Internal choice
(a list of trees as `releases` masks plus `handTree[hand]`) models the TSK scripts with the wrong state, and with the
`.dat` rule as written TSK20 would become buildable in places where Remake's player cannot build. A smaller model that
reuses the lock modes the scripts actually set covers the default tree, the `.dat` commands, TSK20 and TSK01 with less
code.

## TSK20 claim

**The edges hold, but OR does nothing in this map, and the mechanism is different.** `TSK20.script:35-103` matches the
note's list: `LockBuildings(0)` blocks ids 0-29 except 26 and grants the Store (`:38-41`). `TraditionalUnlock` grants
Store→School (`:77`), School→Inn (`:79`), Quarry→Woodcutters (`:81`), Inn→Woodcutters (`:99`), Woodcutters→Sawmill
(`:75`), Sawmill→{Watch tower, Iron, Gold, Coal mine, Vineyard, Farm, Weapon workshop, Barracks} (`:50-57`; Fisherman
is commented out at `:58`). Quarry, Fisherman, Marketplace, Town hall and Siege workshop have no granter. It runs for
hand 0 only: from `OnMissionStart` over the houses that already exist (`:167,210-212`) and from `OnHouseBuilt`
(`:218-224`). Three corrections:

- The Quarry→Woodcutters edge never fires. The Quarry is never granted, and hand 0 starts with a single Store
  (`TSK20.dat:71`). TSK20's effective tree is single-parent, so a per-hand `releasedBy` override could express it. The
  note's sentence "a per-type `releasedBy` cannot express it" is false for TSK20; the reason to support OR, if there is
  one, has to come from the O3 mapping.
- The script does not touch the chain bits. It sets lock modes: `HouseAllow(false)` gives Blocked and `HouseUnlock`
  gives Granted. Every type the script has not granted yet is therefore Blocked. That is observable on the ratios page
  (R §3: icon 41 for a blocked house with none built), so a model that feeds unlock bits looks different in TSK20.
- `LockBuildings` also overrides the `.dat` releases. `TSK20.dat:62,67,68` hold `RELEASE_HOUSE 21/17/9` (Barracks,
  Watch tower, Woodcutters) for hand 0, and the script blocks them again at start.

**Other scripts use a second semantics.** TSK01 opens houses with `HouseAllow(iPlayer, n, true)` (`TSK01.script:45-103`).
Per R §2 that returns a Blocked type to Default, not to Granted, so a house opens only when both the script edge and the
default chain allow it. TSK01's tree also differs from TSK20's: the mines, Stables and Swine farm are commented out, and
Inn gives Woodcutters and Quarry. Lock calls also appear in 36 campaign scripts (TSK, TPR, SUS, HFV, AED08, TBK11,
HFV11), not only in TSK and TPR.

## Findings requiring note changes (ranked)

1. **[major] Wrong `.dat` interaction for script maps** (Design, "Map and save"). Dropping only the `.dat` Blocked
   entries of types the tree unlocks leaves `RELEASE_HOUSE 21/17/9` in force, so TSK20's hand 0 gets Barracks, Watch
   tower and Woodcutters at tick 0. In Remake they wait for the Sawmill and the Inn. Fix: a map rule set starts with
   "block every type for hand h, grant the Store" (the script's `LockBuildings`), applied after the `.dat` locks and
   before the mission houses are placed, which is the `populateWorld` order at `original_map.cpp:237-245`. Then no
   `.dat` entry needs dropping.
2. **[major] Replace "list of trees + `handTree`" with unlock rules on lock modes** (Design, "Tree as data").
   Proposal: per hand, a rule table `onComplete[type] -> (mask, mode)` with mode Granted (`HouseUnlock`) or Default
   (`HouseAllow true`). The rules are applied inside `World::unlockReleasedHouses` (`world_houses.cpp:135-142`) through
   `setHouseLock`. OR comes free (two rows can set the same bit), and the rows reproduce both script semantics exactly,
   including the ratios-page look. The default chain stays the `releasedBy` loop as it is; turning it into masks is churn
   with no observable gain (29 iterations per completion). New `World` state: a 2 × 32 × `uint32` mask table per hand
   (~2 KB), saved and hashed, with a version bump. Per the contract, it needs a justification line in the brief.
   Rejected alternative, which the note should list: the goals note's condition language (all/any predicates over
   `HandStats` counters). Goals are evaluated every 27 ticks (`mission-goals-end.md:25`), while an unlock must fire in
   the completion call (R §1). The scripts only ever trigger on "house X completed", and the "ever built" counter the
   language would need does not exist before goals slice G4. Revisit only if a mapped script needs a compound condition.
3. **[major] Ratios page missing.** "What the player sees" keeps R's ratios rule (sprite 41 for a blocked house with
   none built), but `ui/src/ratios_panel.cpp` has no lock handling and no slice covers it. The UI section says the UI
   reads `houseUnlocked` only, which cannot tell Blocked from chain-locked. Fix: add a read-only
   `World::houseLock(hand, type)` and a ratios slice (`ui`, `game`, ~40 lines), and amend the UI paragraph.
4. **[major] O3 must run before the model is fixed, not just before slice 4.** The ADR's data format depends on whether
   any mapped script uses a non-house trigger, a later re-block, or other hands. Scope it as every campaign script that
   calls `HouseAllow` or `HouseUnlock` (36 files; grep-level, since most share the TSK template). Per call, record the
   mode (Granted, Default or Blocked), the trigger event, the hand, and the `.dat` locks it overrides.
5. **[minor] Slice 4 is an invisible `sim` slice** (contract slice order). With the rules model it shrinks to about 80
   lines. It should bring the scenario line `unlockRule` (setup), so a scenario checks it headless, and slice 5 (TSK20
   data) follows at once for the in-game check. Alternatively, put the TSK20 data and `assembleMatch` wiring first,
   behind the setup call.
6. **[minor] Keying by mission name.** "Chosen by mission name in `assembleMatch`" collides across campaigns (TSK01 and
   TPR01 are distinct, while a name match on folder and file is ambiguous for user maps). Key by campaign id plus
   mission id, and store the data per campaign, e.g. `assets_src/campaigns/<id>/unlock_rules.json`.
7. **[minor] Script event timing unverified.** The slice 5 scenario implies the Inn is allowed in the tick the School
   completes. R covers `Activate` → `HouseCreated` in the same call, but not whether `OnHouseBuilt` fires in that tick.
   Mark the tick pin as uncertain, or let a researcher row settle it.
8. **[minor] Stats page wording.** R §3 says a "row shown when can build or owns one"; slice 2 and
   `stats_panel.cpp:128` say a locked cell shows sprite 41 and text 156. State one rule, per cell, and note which source
   fixes it.
9. **[minor] Slice 1 `unlocked` start flags** inject state that no game path produces. Drop them, since placing the
   parent house at setup unlocks the same way (`insertBuiltHouse` → `unlockReleasedHouses`, `world_houses.cpp:64`).
10. **[minor] Gaps paragraph.** "The Inn has two parents' worth of difference" is garbled. Also add today's visible
    defect: TSK20's hand 0 can build Barracks, Watch tower and Woodcutters from the start (`TSK20.dat:62,67,68`).

## Elements: classification and verdict

| Element | Class | Verdict | Pin / reason |
|---|---|---|---|
| Store only at start; unlock on completion or mission placement, same tick, never re-locked; plan unlocks nothing | Observable | keep | slice 1 scenarios as listed |
| BLOCK/RELEASE/RELEASE_ALL, last wins, beat the chain | Observable | keep | slice 1 |
| Build menu sprite 41, hint 156, click ignored, flips at once | Observable | keep | merged (B7); not pixel-tested |
| Stats and ratios lock look | Observable | keep, add the ratios slice | findings 3, 8 |
| Script-map trees (TSK20 Granted, TSK01 Default) | Observable | keep, as lock-mode rules | slice 5: Barracks and Woodcutters refused at tick 0; Inn after School; Quarry never |
| `releases` masks + list of trees + `handTree` | Internal | replace | finding 2 (rules on lock modes) |
| Effective permission Blocked > Granted > bit | Internal | keep | matches `world.cpp:851-863` |
| Rules in the state archive, no map read on load | Internal | keep | save and replay determinism |
| Drop covered `.dat` blocks | Internal | replace | finding 1 (block-all rule) |
| Declarative data, no script runtime | Internal | keep | key per finding 6 |
| Check only in `checkHousePlan` | Internal | keep | verified `build_query.cpp:209` |
| UI reads `houseUnlocked` only | Internal | replace partly | the ratios page needs `houseLock` |

Determinism, multiplayer and replay: the rules are per-hand integer masks in hashed state, evaluated in the completion
call; there is no order hazard. Performance is O(types) per house completion, independent of map size.

## Open questions

- **O1:** agree, not now. It would be a `deviations.md` entry if wanted.
- **O2:** agree, keep Remake's single hint.
- **O3:** partly answered already: the trees differ (TSK01 vs TSK20 in edges and in mode). Widen the scope to all 36
  scripts and run it before the ADR (finding 4).
- **O4:** defer the TPR data, but include its scripts in the O3 grep so the format is proven against them. They share
  the 27-28-call template.
- **O5:** agree. `BLOCK_UNIT` and `BLOCK_TRADE` stay with their own notes.

## Second review

Target: the revised [house-unlock.md](../house-unlock.md) (uncommitted), against C =
[campaign-house-locks.md](../../research/kam-remake/campaign-house-locks.md), R, the roadmap ("Skrypty", lines 75-77),
ADR-0003 point 8 and the code the note cites (`original_map.cpp:202-258`, `world_houses.cpp:50-142`,
`world_save.cpp:133-142`, `scenario.hpp:20-22`).

**Verdict: approve with changes.** The model (lock-mode rules, Granted and Default masks, applied in
`unlockReleasedHouses`) is right and matches C for all 22 scripted missions. All ten first-review findings are resolved
or soundly narrowed. What is left is where and in what form the rules live, plus slice order and save details.

**First-review findings.** 1 resolved: the script's start state overrides every hand-0 `.dat` lock, which C §2 shows
is exactly Remake's result. 2, 3, 8 and 10 resolved as proposed. 4: narrowing to TSK and TPR is sound, because the
roadmap does not support other Remake campaigns (`roadmap.md:75-77`); cite that line instead of "outside this phase".
7: settled by C §3. 9: dropped correctly. A `houseLock` mode setup is not an injected bit, since `.dat` produces it too.
5 and 6 are only partly resolved (findings 3 and 1 below).

**Checked and kept.**

- **Start of mission.** Rules fire from `insertBuiltHouse` (`world_houses.cpp:64`), after `populateWorld` has set locks
  and rules (`original_map.cpp:237-245`). This matches the script's start loop (C §1, `TSK20.script:210-212`). The
  order claim holds: a Granted rule always gives Granted, and a Default rule only lifts Blocked, so firings commute.
  The chain bit and the mode are combined only when read. Folding the rules into the start state at import would
  duplicate the rule logic in `content`, while `sim` still needs it for later completions. Keep the single path. Saves
  do not run `populateWorld`, so a load restores the result and does not replay it.
- **Tick.** C §3 puts `OnHouseBuilt` after `Activate`/`HouseCreated` in the same call. `completeSite` calls
  `unlockReleasedHouses` at `world_houses.cpp:96`. Same tick, no stand tick. Keep.
- **Default semantics.** "Default only turns Blocked into Default" matches R §2 (`house-unlock.md:61`). Effective
  permission = rule gate AND `releasedBy` bit, as C §4 row 3 states. Keep.
- **Hash.** The lock modes already go through the state archive with range checks (`world_save.cpp:133-142`). The
  masks extend the same block.

**Findings (ranked).**

1. **[major] The rule data's form and location are undecided and conflict with the stated direction** (Design, "Map
   data and save"; slices 3-4). The note says the rules are "produced by the import from the Remake installation
   (ADR-0003)" and "keyed by campaign id and mission id". Yet slice 3 puts a "script-frame reader" in runtime `content`
   next to `mission_terrain.cpp`. The mission is found there by path (`original_map.cpp:210-221`: the `.dat` next to
   the `.map`), so no campaign/mission key exists or is needed. The game would then parse PascalScript text at mission
   load. The roadmap instead says campaign events become "a small declarative format at import" (`roadmap.md:75-77`).
   ADR-0003 point 8 says the game does not read Remake files at runtime, and phase 5 will extend that format with
   mission events. Fix: define the declarative unlock data in the note, before the ADR:
   - Schema: per hand, start mode per type plus `rules: [{when, type, mode}]`.
   - File: one file per mission, next to the mission the importer copies, or `assets_src/campaigns/<id>/<mission>.json`.
   - Producer: the script-frame reader runs on the import or tool side and fails on a script that leaves the frame.
     Runtime `content` reads only the declarative file into `OriginalMap::houseRules`.
   - Keying: drop "campaign id + mission id" if the file sits next to the mission. Otherwise say which code holds that
     key, since `assembleMatch` has no campaign id today.
2. **[minor] The first slice is invisible, and its tests come one slice later** (Slices). Slice 1 (`sim`) shows nothing
   until slice 3. Its scenario ideas need slice 2's vocabulary, so slice 1 ships without its critical save/hash test.
   Fix: make the first slice the start state alone. The importer or reader writes TSK20's hand-0 "Blocked but Store"
   plus the existing `setHouseLock` (no `sim` change). Barracks, Watch tower and Woodcutters then show as locked in the
   game at once. Then merge the rule table with its scenario line (`sim` ~110 + `content` ~130 is over 300, so put the
   vocabulary first). Then the TSK20 edges.
3. **[minor] No mapping slice** (contract Workflow step 4). The `sim` slice and the scenario vocabulary touch code the
   note does not excerpt: the scenario loader and runner tables, and the `World` lock fields and their save block. Add
   "1m: mapping" (`world.hpp:144-152,1324`, `world_save.cpp:133-142`, the scenario setup/expect tables, and
   `original_map.cpp:231-258`) ahead of the `sim` slice.
4. **[minor] Save details for the masks** (Design, "Map data and save"). Name the checks and the load rule:
   - On load, `ar.check((granted | dflt) & ~houseTypeMask) == 0` per entry, like `world_save.cpp:137`.
   - Index the table only by types below `kMaxLockableHouseTypes`.
   - State that saves of the old version are refused (or load with empty rules), so the version bump has a defined
     effect.
5. **[minor] Scenario vocabulary should go through the importer** (slice 2). A scenario becomes an in-memory `.dat`
   that goes through the same importer (`scenario.hpp:20-22`). Map setup `houseLock` to `BLOCK_HOUSE` and
   `RELEASE_HOUSE` lines, and `unlockRule` to the new `OriginalMap` rule field. Then `populateWorld` sets locks and
   rules before it places houses, in a scenario too, and slice 2 adds no second set-up path.
6. **[minor] The start Store mode is unstated.** TSK20 grants the Store (Granted), while the other 12 sets use
   `HouseAllow(true)` (Default) (C §1). The two look the same today, because the Store's chain bit is set at start.
   State the mode per set in the data. Also state that the script's start locks are appended after the hand-0 `.dat`
   entries, or replace them, since `populateWorld` applies `houseLocks` in vector order (`original_map.cpp:237-243`).

**Open, no action now.** Rules fire on every `insertBuiltHouse`. A later mid-game caller, such as a phase-5 event that
gives a house, would trigger them too. C §3 does not cover what Remake does for script-given houses. Note it for
phase 5.

| Element | Class | Verdict |
|---|---|---|
| Start, unlock same tick, no re-lock, plan unlocks nothing | Observable | keep; scenarios of slice 2 |
| `.dat` lock commands, last wins | Observable | keep |
| Scripted trees (TSK20 Granted, 12 sets Default) | Observable | keep; TSK20 scenario of slice 3 |
| Build menu, stats row rule, ratios sprite 41 | Observable | keep |
| Granted and Default masks in `unlockReleasedHouses` | Internal | keep |
| Rules fire from the creating call, also at start | Internal | keep |
| Import writes the final hand-0 start state | Internal | keep (finding 6) |
| Rules in the state archive, hashed | Internal | keep (finding 4) |
| Script-frame reader in runtime `content`, campaign/mission key | Internal | replace (finding 1) |
| `World::houseLock` read | Internal | keep |
