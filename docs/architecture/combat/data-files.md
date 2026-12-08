# Combat data files

Part of the combat architecture. Files live under `assets_src/`; numbers live there, loaders in `src/data`. The
simulation reads `UnitDefinitions`, never the files. Movement data: `movement/data-files.md`.

## Files

| File | Holds |
|---|---|
| `units/combat.json` (`readCombatRules`, `CombatRules`) | the fight constants of Remake r16397, in the sections below |
| `units/units.json` (`parseUnitTypes`) | per warrior type its `groupType` (`melee`, `antiHorse`, `ranged`, `mounted`) and `statPatches` |
| unit.dat (installation, `readUnitDat`) | per type hit points, attack, attack against horse, defence, speed, sight, and animation lengths |
| houses.json and houses.dat | build cost; the maximum health of a house comes from it |

## `combat.json` sections

Every key is required and an unknown key is rejected; distances are x100 tiles, fractions x10000; the reader checks
each range (stated beside the field in `combat_rules.hpp`).

| Section | Holds |
|---|---|
| `detect` | enemy check period, passing-by range |
| `melee` | strike step, pauses, hit roll, damage per hit, direction multipliers, search and keep ranges |
| `ranged` | minimum and maximum range; per shooter type aim delay, firing step, sound step, projectile |
| `projectiles` | friendly fire switch, prediction, speeds, arcs, jitters, start offsets, shield factors |
| `hitPoints` | `restorePace` |
| `fight` | stay after a fight, ranged no-target stay, follow divisor and octile minor |
| `houseAttack` | melee damage, swing and recover ticks, reach and check, too-close stay, `healthPerResource` |
| `storm` | stamina, row delay, `groupTypes` that may storm |

A shooter or shield type is named by its `units.json` key and must be a warrior of the right group. Which section feeds
which mechanism is in that mechanism's file; start at the combat contents.

## Joined records

- `UnitDefinitions::combat` holds `CombatRules`; `stats` holds the unit.dat stats of each type with `statPatches`
  applied (`applyStatPatches`: a field changes only when the file holds the `from` value, so a modded file keeps its
  own). Fight damage and shot damage read `attack`, `attackHorse` and `defence`; a unit starts with `hitPoints` and
  regenerates toward it ([life/hit-points-and-death.md](life/hit-points-and-death.md)).
- `combatTraits` (`unitCombatTraitsTable`): the Work and Die frame counts per direction, which time strikes, shots and
  the death animation. A type with no record gets zeros (no corpse).
- `houseMaxHealth` (`houseMaxHealthTable`): `(woodCost + stoneCost) * healthPerResource` per house type, the cost from
  houses.json (the marketplace has no houses.dat record) else houses.dat. A type with no cost or a result of 0 fails the
  load. Used by [groups/house-attack.md](groups/house-attack.md).
- World assembly (`world_assembly.cpp`) reads `combat.json` from the data directory after the unit types, then builds
  the health table; an error aborts the load.

## Inputs and outputs

In: the files at load. Out: `CombatRules`, `stats`, `combatTraits`, `houseMaxHealth` in `UnitDefinitions`. The zero
default (no data) regenerates no hit points and leaves houses without a maximum.

## Invariants

Ranged unit types are warriors of group `ranged`; shield types and storm group types are listed once each; `aimMin +
aimRandom - 1` does not exceed 15; `minRange` does not exceed the other ranges (melee) or `maxRange` (ranged). A house has a maximum above 0.

## Deviations from Remake

`projectiles.predictDiagonal100` keeps Remake's value after the withdrawn correction (#21). [deviations.md](../../design/deviations.md)

## Gaps

- Tower stone (`towerRock`) is not a projectile type: proposed in combat.md section 5, not built.
- Animation frame counts (`combatTraits`) come from the installation's unit.dat, so a changed unit.dat changes the
  timing of strikes and deaths.
- The unit stats are not copied into the repository (they come from the installation, ADR-0003).

## Tests

`combat_rules_test` (shipped values, rejection of data that breaks the validation, keys and names, combat traits,
house maximum health, cost pair in houses.json); `combat_kam_remake_test` (opt-in on `KR_KAM_REMAKE_DIR`: real
unit.dat counts and house health agree with houses.dat); `unit_dat_test` (format). No dedicated test: stat patches
applied to the real file beyond the opt-in check.
