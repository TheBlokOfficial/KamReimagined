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
