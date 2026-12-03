# House sight map

Pinned to `ac5b8e05fd642e0fe91fd9e7b03076b2a5e10e78` (main). Remake paths are in `D:\Projekty\kam_remake_ref` (read-only).

## Our code

**Where sight enters the fog.** `src/sim/src/fog.cpp`, `FogState::update` (called from `src/sim/src/world.cpp:870`; `rebuildViewers` at `world.cpp:170`).

```cpp
// fog.cpp:214-228  unit rows: every non-animal, living unit, centre = logicalTile(), radius = units.dat sight
diff(m_unitSources, units, false, houseTypes, [&](id, unit) -> std::optional<FogSource> {
    if (unit.owner >= kMaxPlayers || isDeadOrDying(unit) || type >= definitions.stats.size()) return std::nullopt;
    const TilePos tile = unit.logicalTile();
    return FogSource{id.slot, id.generation, tile.x, tile.y, m_handGroup[unit.owner], 0,
                     radiusOf(definitions.stats[type].sight)};
});
// fog.cpp:231-240  occupancy: house slot marked while an own living unit has insideHouse && insideOf == house
// fog.cpp:241-251  house rows: only buildState == Done and occupied; radius = definitions.houseSight[type]
return FogSource{id.slot, id.generation, house.x, house.y, group, house.type, radius};
```

- Stamp: `fog.cpp:148-179` `apply`; units use `unitStamp(radius)` (disc), houses `houseStamp(houseTypes, type, radius)` (union of discs over the footprint cells, as Remake's reveal).
- Sight tables: unit `definitions.stats[type].sight` (data `unit_dat.hpp:68`, read `unit_dat.cpp:25`, scout patch in `assets_src/units/units.json:24`); house `definitions.houseSight` built at `src/content/src/world_assembly.cpp:220-224` from `houses.dat`, market override `world_assembly.cpp:292-295` (from `assets_src/houses/market.json`, `sight` 10).
- Unit state: `Unit::insideHouse` (`unit.hpp:856`), `Unit::insideOf` (`:859`), set in `World::finishEntry` (`src/sim/src/world_houses.cpp:215-235`), cleared in `leaveHouse` (`:283-284`), `standOutside` (`:299-300`), `destroyHouse`.
- Position while inside: the unit keeps `tile == next == entrance tile` (`finishEntry` calls `completeStep` onto `next`, which was checked equal to `entranceTile(...)` at `:220-221`; then `m_occupancy.clear(tile)`, `stand`). `logicalTile()` (`unit.hpp:897`) returns `next` (entrance) with step 0. So **unit rows already centre on the entrance while inside, with the unit's own sight**; the unit row is never suppressed (`fog.cpp:217` checks only owner, dead, type).
- Watchtower: no sim code (grep `watch_tower|isTower` in `src/sim`: none). Recruits inside barracks are tracked in `House::recruits` (`world_houses.cpp:229`); nothing exists for tower garrison yet.

**What the candidate rule changes.**

| Change | File | Rough lines |
|---|---|---|
| Delete the occupancy pass and the whole `m_houseSources` diff (houses have no own sight); keep only a tower row | `src/sim/src/fog.cpp:229-251` | -25 / +10 |
| Tower row: only watch_tower, Done, own unit inside; radius from data (e.g. 1.5x soldier = 14) | `fog.cpp` (+ a field in `houseSight` or a tower-garrison data entry) | +10 |
| Drop `m_occupied`, `houseStamp` footprint union if tower uses a plain disc (or keep for tower) | `fog.hpp`, `fog.cpp` | -20..-0 |
| Stop importing house sight for the 27 others; keep tower value only | `world_assembly.cpp:220-224, 292-295`, `unit.hpp:69-71`, `market.json` `sight` | -10 |
| Data: tower sight value in data file instead of houses.dat 18 (or keep 18) | `assets_src/houses/*.json` | +2 |
| Tests/scenarios: `tests/sim/fog_test.cpp`, `tests/data/houses_kam_remake_test.cpp:139-164` (sight dump), `market_look_test.cpp`, scenario files with house sight | tests | ~-40 / +30 |

Net about -40 production lines. Save format: `m_houseSources` rows are derived (`viewersMatchSources`, `fog.cpp:269`); check `world_save.cpp:448` (`houseTypesBelow`) still fits.

## Remake

- **[Observable]** `houses/KM_Houses.pas:687-695` on activation, and `:2203-2212` every `FOW_PACE` (10) ticks in dynamic FOW: reveals from every build-area cell with `gRes.Houses[fType].Sight`. There is **no occupancy condition**: a house sees the same whether empty or full, once complete. It is static once built.
- **[Observable]** `units/KM_Units.pas:2610-2612`: unit reveals at `fPositionRound` with its sight every `FOW_PACE` ticks. This runs before `UpdateVisibility` (`:2616`, which returns at `:2182` for units in a house), so units inside a house keep revealing with their own unit sight. `SetPositionRound` also reveals on change (`:1744-1751`); creation `:1288-1290`.
- **[Internal]** A unit inside a house keeps `fPositionRound` (`:101`); the unit is removed from the terrain unit map while inside (`:2221` comment), but the position is the point it walked in at (the entrance; `:2192` places a displaced unit relative to `fInHouse.Entrance`). Inferred, not traced through the in-out action code.
- **[Internal]** `res/KM_ResHouses.pas:830` market Sight 10 override; `res/KM_ResUnits.pas:578-579` scout 9 to 13.
- Watchtower: no sight special case found in the files grepped (`Sight` hits only in Houses/ResHouses/ResUnits/Units); watch tower uses the plain houses.dat sight (18 here). Its archer range logic is separate (`KM_Units.pas:767`, `WATCHTOWER_RANGE_MIN/MAX`).

## Numbers

Houses (`tests/data/houses_kam_remake_test.cpp:158-163`, the dump of the installed `houses.dat`; market `market.json` / `KM_ResHouses.pas:830`):

| Sight | House types |
|---|---|
| 18 | watch_tower |
| 13 | store, town_hall, barracks, siege_workshop |
| 10 | all other 23 record types (sawmill, iron_smithy, weapon_smithy, coal_mine, iron_mine, gold_mine, fisherman, bakery, farm, woodcutter, armor_smithy, stables, school, quarry, metallurgist, swine_farm, weapon_workshop, armor_workshop, mill, butchers, tannery, inn, vineyard) and market (override) |

Units (`docs/research/kam-remake/fog-of-war-model.md:21-30`, from `units.dat.csv`; scout patch `units.json:24`):

| Sight | Units |
|---|---|
| 4 | serf, builder, recruit, all workers (woodcutter, miner, farmer, baker, butcher, fisher, carpenter, stonemason, smith, metallurgist, animal breeder) |
| 9 | all soldiers (militia, axe, sword, bow, crossbow, lance, pike, knight, barbarian, rebel, rogue, warrior, vagabond) |
| 13 | scout |
| 1 | animals, never a source |
