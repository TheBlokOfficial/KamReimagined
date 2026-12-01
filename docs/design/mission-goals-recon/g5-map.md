# G5 mapping: result-row counters (sim) and rows (game)

Pinned to commit `f0a17f1` (main HEAD). The working tree read was branch `feat/audio-unit-voices` at `d28061b`, whose
merge into main (`f0a17f1`, content default goals G3) is the only commit I could not diff (no shell); G3 touched
`content`, so the `sim` excerpts below are expected unchanged.

## Spec rows (verbatim)

[mission-goals-end.md](../mission-goals-end.md) line 15 (rows):
> a left panel of ten rows for the local hand ... Rows: units lost, citizens dismissed, units defeated, buildings lost, destroyed, constructed, units trained, weapons produced, soldiers equipped, mission time ("Mission completed in", or "Mission time" mid-game). Citizens dismissed stays 0 until `sim` has dismissal.

Line 44 (save):
> Per hand: the goal list and an outcome `Playing | Won | Lost`, saved and hashed (a world save version bump, the next free version at merge). A loaded save stays decided. Result-row counters (slice G5) and chart history are saved too.

Line 56 (statistics):
> The ten rows need counters `sim` lacks (lost, killed, built, trained, weapons, equipped). They are plain `uint32` per hand in `HandStats`, bumped inside `sim` where each event is raised, not by consuming `lastEvents()`. Attribution exists (`UnitDied::killerHand`, `HouseDestroyed::byHand`). Mission time is the tick count. Charts are sampled series in `sim` ... (chart history is not G5).

Review finding 6 ([mission-goals-end-review.md](../reviews/mission-goals-end-review.md) line 67):
> **[minor] Counters: where they are bumped.** "Bumped at the events that already exist" must mean inside `sim` at the point the event is raised, not by consuming `lastEvents()`. Attribution exists (`UnitDied::killerHand`, `HouseDestroyed::byHand`, `world_event.hpp:25, 77`). "Citizens dismissed" has no source (no dismiss in `sim`): say it stays 0 until dismiss exists, and row 1 then is `lost`.

Review table line 36: `Result-row counters in HandStats | I | keep, fix | F6.` Slice table (line 94 and ADR-0025 line 47):
`G5 | Result-row counters and rows | sim, game | ~200 | yes` (last column is the save bump).

Row formulas, [mission-end.md](../../research/kam-remake/mission-end.md) lines 48-61 (Remake's `Stats` of the first human hand):

| Row | TX | Value |
|---|---|---|
| 1 | 245 Units lost | CitizensLost + WarriorsLost - CitizensRetired |
| 2 | 1604 Citizens dismissed | CitizensRetired |
| 3 | 246 Units defeated | CitizensKilled + WarriorsKilled |
| 4 | 247 Buildings lost | HousesLost |
| 5 | 248 Buildings destroyed | HousesDestroyed |
| 6 | 249 Buildings constructed | HousesBuilt |
| 7 | 250 Units trained | CitizensTrained |
| 8 | 251 Weapons produced | WarfareProduced |
| 9 | 252 Soldiers equipped | WarriorsTrained |
| 10 | 253 Mission completed in / 1512 Mission time | MissionTime as time string |

Layout (same file line 40): 10 rows of `label | right-aligned number`, step 25 px, +15 px gap before rows 4, 7, 8, +45
before the last (time) row. Left panel at (20,146), backplate `rxGuiMain` 18, 385x399. The rules for what each Remake
counter counts (e.g. whether "weapons" means output of weapon wares) are not in the project docs beyond these rows; the
implementer must decide and flag it (see findings).

## Code: HandStats, save, hash

`src/sim/include/kr/sim/hand_stats.hpp:26-46` (whole struct; no counters yet):
```cpp
struct HandStats {
    std::vector<HouseStats> houses; // by house type id, one per type of the world
    std::vector<UnitStats> units;   // by unit type id, one per type of the world
    friend bool operator==(const HandStats&, const HandStats&) = default;
    // The sizes are the world's type counts, written once by World::visit, not here.
    template <class Ar, class Self> static void visit(Ar& ar, Self& self) {
        for (auto& house : self.houses) { ar.value(house.quantity); ar.value(house.wip); ar.value(house.open);
            ar.check(house.open <= house.quantity); }
        for (auto& unit : self.units) { ar.value(unit.quantity); ar.value(unit.training); }
    }
};
```
`src/sim/include/kr/sim/world_save.hpp:20`: `inline constexpr std::uint32_t kWorldSaveVersion = 78;` (comment lines 18-19: bumped
whenever the layout of `World::visit` changes; "the version test in tests/sim/world_save_test.cpp keeps the history").
Also fed into the rules fingerprint at `src/content/src/save_file.cpp:232` (`hasher.add(sim::kWorldSaveVersion)`).

`src/sim/src/world_save.cpp:198-201` (stats saved right before the goals section; goals/outcomes already exist, so G1 is merged):
```cpp
for (auto& stats : self.m_handStats) {
    HandStats::visit(ar, stats);
}
ar.marker("goals");
```
`world_save.cpp:401`: `ar.check(self.handStatsHold());`. `handStatsHold()` (`src/sim/src/world_check.cpp:198-257`) recounts houses and
units from the entities and compares `counted == m_handStats` (operator== is defaulted, so new counter fields would
break it: the recount cannot rebuild event counters, so the check must compare only quantity/wip/open/training, or
the counters be excluded from `==`/copied from `m_handStats` into `counted`). Storage: `world.hpp:1399-1400`
`std::array<HandStats, kMaxPlayers> m_handStats;`; reader `world.hpp:199-200` `handStats(hand) const`.
Reset at `src/sim/src/world.cpp:115` (loop over `m_handStats`). The hash is the saved bytes' hash through the same visit
(not separately verified here: check how `stateHash` walks `visit`).

## Code: where the events are raised

All inside `World`; each already has the owner/hand at hand.

1. Unit killed (citizens/warriors lost and killed): `src/sim/src/unit_death.cpp:28-39`:
```cpp
void World::kill(EntityId<Unit> id, std::uint8_t hand) {
    Unit* unit = m_units.get(id);
    if (unit == nullptr || !m_units.isAlive(id) || isDeadOrDying(*unit)) { return; }
    m_events.emplace_back(UnitDied{
        .unit = id, .type = unit->type, .owner = unit->owner, .killerHand = hand, .tile = unit->next});
    // The count drops at the death tick, not when the corpse goes (ST3); vanish() skips the dead.
    if (unit->owner < kMaxPlayers) {
        --m_handStats[unit->owner].units[static_cast<std::size_t>(unit->type)].quantity;
    }
```
   `hit()` (same file :13-26) calls `kill(id, hand)` at 0 hp. `hand` is the killer (a `kNoHand` value for non-combat
   deaths, check `kNoHand`, used at `build_task.cpp:129`). Animals: `isAnimal(*unit)` (:52) and `owner >= kMaxPlayers`
   are skipped by the owner guard; the killer side needs the same `< kMaxPlayers` guard and a "not an animal" test.
   `src/sim/include/kr/sim/unit_kind.hpp:13,16`: `isWarrior(world, unit)`, `isCitizen(world, unit)` for the
   citizen/warrior split (rows 1 and 3 add both, so no split is needed unless desired).
   Other death-like removal: `src/sim/src/animal_steer.cpp:157` (animal vanish, quantity only, not a loss).
2. House destroyed (buildings lost, destroyed): `destroyHouse(id, hand)` `src/sim/src/world_houses.cpp:415-420`, stats at
   `:460-469`, event at `:572-573`:
```cpp
HouseStats& stats = m_handStats[destroyed.owner].houses[destroyed.type];
if (destroyed.buildState == BuildState::Done) { --stats.quantity; if (!destroyed.closedForWorker) { --stats.open; } }
else { --stats.wip; }
...
m_events.emplace_back(HouseDestroyed{
    .house = id, .type = destroyed.type, .owner = destroyed.owner, .byHand = hand, .tiles = tiles});
```
   Callers: damage `world_houses.cpp:356-360` (`hand` = attacker, kills sites too), player demolish
   `world_commands.cpp:243-250` (`destroyHouse(id, hand)` with the owner's own hand), site abandoned
   `build_task.cpp:123-130` (`destroyHouse(site, kNoHand)`). A bump must decide: count only `Done` houses? count
   self-demolition as "lost"? count `hand != owner`, `kNoHand`? Remake rules unspecified in the docs.
3. House built (buildings constructed): `World::completeSite` `src/sim/src/world_houses.cpp:72,96-100`
   (`unlockReleasedHouses(site.owner, site.type); HouseStats& stats = m_handStats[site.owner].houses[site.type]; --stats.wip; ++stats.quantity; ++stats.open;`).
   The other `++stats.quantity` is at `:65-67` (house placed already Done, e.g. map setup; inspect its function name
   at `:40-55` before bumping: Remake does not count map-placed houses as built, which also matches "constructed").
4. Units trained: school `src/sim/src/school.cpp:150-183`, emit `:180`
   `m_events.emplace_back(UnitTrained{.unit = unit, .house = id});` after `--m_handStats[house.owner].units[house.schoolQueue[0]].training;` (:175).
5. Soldiers equipped: barracks `src/sim/src/barracks.cpp:40-73`, emit `:72`
   `m_events.emplace_back(UnitTrained{.unit = warrior, .house = command.house});` inside the per-count loop, after `vanish(recruit, removed)`.
   Both 4 and 5 emit the same `UnitTrained` event (`world_event.hpp:156-162`), so the event itself cannot tell them
   apart without looking at the house; bump at the call site instead.
6. Weapons produced: wares enter a house's output in two places in `src/sim/src/house_work.cpp`: the `make` lambda
   `:877-881` (`out = clamp(out + economy.resProduction, 0, 0xFFFF); markLogisticsDirty();`, slot of the produced
   ware) and the field `Store` step `:1080-1087`. Weapon wares come from the economy `produces`/`outputs` ware ids; no
   "is weapon" predicate was found (`grep isWeapon|warfare` hits only comments): needs a ware category from data
   (see `ware_types.hpp:24` comment: warfare pseudo-ware has no entry) or the barracks input list. Not verified which
   houses (Armory, Weapon Workshop, Armory Workshop, ...) and which wares Remake counts.
7. Citizens dismissed: no dismissal exists in `sim` (no source); counter stays 0 (review F6).

Unit creation counts `quantity` at `src/sim/src/world.cpp:216-220` (`createUnit`), used by school and barracks
(`spawnInHouse`) and by map setup, so "trained" must not be bumped there.

## Code: how game reads hand stats

- `src/game/src/game_input.cpp:601-619` (`showStats`, the Statistics panel): `const sim::HandStats& stats = world.handStats(m_options.localHand);` then per row `stats.houses[type]`, `stats.units[type]`. Another read at `game_input.cpp:655`.
- Other readers: `src/content/src/world_assembly.cpp:41`, `src/content/src/scenario_expect_table.cpp:727,748` (scenario `statsHouses`/`statsUnits`, schema doc at `src/content/include/kr/content/scenario_file.hpp:462`: the new counters need scenario expect keys for the critical tests), `src/sim/src/goal.cpp:98`.
- No results panel exists yet in `game` (G4 builds the header, buttons, mission time; G2 a placeholder panel); the match tick for "mission time" is `World` tick.
- `friend operator==` on `HandStats` is used by `handStatsHold` (`world_check.cpp:257`).

## Design findings

1. Add to `HandStats` (hand_stats.hpp) plain `uint32` fields (names after the rows: unitsLost, unitsKilled, housesLost,
   housesDestroyed, housesBuilt, unitsTrained, weaponsProduced, soldiersEquipped; no `citizensDismissed` field, shown 0).
   `visit` appends them; sizes stay fixed so the layout needs no count.
2. `handStatsHold` recounts and compares with defaulted `==`: counters cannot be recounted; copy them into `counted`
   before the compare (or compare only the old fields), otherwise every save check fails.
3. Save version: next free is 79 (`kWorldSaveVersion = 78`), if G1/G6 have not bumped it first; the version history test
   `tests/sim/world_save_test.cpp` and `worldSchemaFingerprint()` need updating with it (not read).
4. No new event needed: `UnitDied.killerHand`, `HouseDestroyed.byHand`, `UnitTrained` exist, but bump in `kill`,
   `destroyHouse`, `completeSite`, `updateSchools`, `apply(EquipWarriors)`, and the two `wareOut` sites in `house_work.cpp`,
   not from `m_events`. The `UnitTrained` event is shared by school and barracks.
5. Open: counting rules not in the project docs: killer on own units/animals/`kNoHand`; whether `Done` only for
   buildings lost/destroyed and site destruction/demolish; what "weapon" means for row 8 (needs a ware set from data,
   no predicate exists); whether "units trained" includes every school unit. Decide in the brief or from the research
   `economy-g5-stats.md` (not read beyond the grep).
6. Row 1 per spec is CitizensLost + WarriorsLost - CitizensRetired; with dismissed always 0 it is just `lost`.
7. `game` has no results panel yet; G5's `game` part reads `world.handStats(localHand)` and `world.tick()` and fills rows
   in whatever panel G2/G4 made (those slices' state at HEAD not read).

## Counting rules (Remake research)

Source: Remake `src/` under `D:\Projekty\kam_remake_ref`. `Changelog.txt` lists nothing after r16397 touching these
rules (only terrain/animal fixes). O = Observable (in the results rows), I = Internal. Row 1 to 9 are read by
`GUIGameResultsSP.pas:236` (row 8 is `GetWarfareProduced`).

| # | Rule | Tag | Source |
|---|---|---|---|
| H1 | Houses built: `HouseCreated(type, wasBuilt)` in `TKMHouse.Activate`; `wasBuilt=True` bumps `Built`, `False` (map-placed or script) bumps `Initial` only. Row = sum of `Built`. Bumped when a site completes, not when started. | O | `KM_Houses.pas:669-685`, `KM_HandStats.pas:241-247,643-650` |
| H2 | Houses lost and destroyed are bumped only for finished houses (`BuildingState` not in `hbsNoGlyph..hbsStone`). A site destroyed, cancelled or abandoned counts as neither (only internal `Ended`). | O | `KM_Hand.pas:1571-1578` |
| H3 | Owner demolishes own finished house (`aFrom = own hand`): counts `SelfDestruct`, not `Lost`, not `Destroyed`. Row 4 (buildings lost) excludes it. | O | `KM_Hand.pas:1586-1587`, `KM_HandStats.pas:257-260` |
| H4 | Finished house destroyed by another hand (enemy or ally; no team check): victim `Lost`++, attacker `Destroyed`++. | O | `KM_Hand.pas:1589-1593`, `KM_HandStats.pas:251-267` |
| H5 | Finished house destroyed with no attacker (`aFrom = HAND_NONE`): victim `Lost`++, no hand gets `Destroyed`. | O | `KM_Hand.pas:1590-1592` |
| U1 | Death: owner `Lost`++ for every unit type of that hand (citizen or warrior, one counter per unit type); killer hand `Killed`++ if `KilledBy <> HAND_NONE`. No own/ally filter: a unit killed by its own hand bumps both `Lost` and `Killed` of that hand; an ally's kill bumps the ally's `Killed`. | O (own/ally: inferred from the absent check) | `KM_Hand.pas:2074-2078`, `KM_Units.pas:1550` |
| U2 | Death with no killer (starvation, no space to place, script `Kill(HAND_NONE)`): `Lost`++ for the owner, no `Killed` for anyone. | O | `KM_Units.pas:1258,2196-2200,2608-2638` |
| U3 | Animals: `OnUnitDied` is wired only for hand units (creation at `KM_Hand.pas:502,543`, load `:2042`), so animals add no `Lost`; they have no owner hand. Killing an animal bumps no `Killed` through this path. | O (inferred from wiring) | `KM_Hand.pas:502,543,2042`, `KM_Units.pas:1117` |
| U4 | Dismissed citizen (walks into school): `Lost`++ and `Retired`++. Row 1 = CitizensLost + WarriorsLost - CitizensRetired, so a dismissal is not a loss; row 2 = CitizensRetired. | O | `KM_UnitTaskDismiss.pas:138-139`, `KM_HandStats.pas:613-630` |
| U5 | Citizens and warriors live in the same per-type arrays; the rows add both ranges. Citizens = `utSerf..utRecruit`, warriors = `utMilitia..utVagabond`. Row 1 = citizens + warriors lost minus retired; row 3 = citizens + warriors killed; row 7 "units trained" = `Trained` of citizens only (school output, `CITIZEN_MIN..MAX`, includes recruit); row 9 "soldiers equipped" = `Trained` of warriors only. | O | `KM_Defaults.pas:637-640`, `KM_HandStats.pas:603-610,674-681,GetCitizens*` |
| U6 | `Trained` is bumped on `UnitCreated(type, True)` (`KM_Hand.pas:564`, school and barracks/town hall via `TKMHand.AddUnit` path with a house); map and script units go to `Initial`. The barracks recruit at `KM_HouseBarracks.pas:416` is `UnitCreated(utRecruit, False)` and not counted as trained. | O | `KM_Hand.pas:514,522,564`, `KM_HandStats.pas:294-300`, `KM_HouseBarracks.pas:416` |
| W1 | Row 8 "weapons produced" = `GetWarfareProduced` = sum of `Produced` over `WARFARE_MIN..WARFARE_MAX` = wtWoodenShield, wtIronShield, wtLeatherArmor, wtIronArmor, wtAxe, wtSword, wtLance, wtPike, wtBow, wtCrossbow, wtHorse (11 wares, horses included). `GetWeaponsProduced` (10 wares, no horse) exists but the results rows do not use it. | O | `KM_ResTypes.pas:17-19,32-35`, `KM_HandStats.pas:740-757`, `KM_GUIGameResultsSP.pas:236` |
| W2 | Bumped when a house worker finishes the production step: `WareAddToOut` followed by `WareProduced(product, count)` for both products of the work plan, for every producing house (workshops, armory, breeder, farms, mines alike). Not at barracks delivery. | O | `KM_UnitTaskMining.pas:413-418` |
| W3 | Other bumps: market trade adds `WareProduced(wareTo, count)` (the received wares); scripts (`Actions.GiveWare*`) and the store cheat add production too. Only the market is a normal-play path; the market cannot trade warfare wares in the original, so rows stay unaffected (not verified here). | I | `KM_HouseMarket.pas:264-267`, `KM_ScriptingActions.pas:2155-2246`, `KM_HouseStore.pas:194` |
| W4 | The results rows show no other produced-ware counter. "Civil" produced (`GetCivilProduced`, all non-weapon wares) is used only by the MP results page and charts. | O | `KM_HandStats.pas:728-736`, `KM_GUIGameResultsMP.pas:1460` |
