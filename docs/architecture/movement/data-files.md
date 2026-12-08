# Data files

Part of the [movement architecture](README.md). Numbers live in `assets_src/units/`; the loader is
`src/data/src/movement_rules.cpp` (`parseMovementRules`, `readMovementRules`, `stepTicksOf`, `stepTicksTable`), the
declarations and the allowed range of every key `kr/data/movement_rules.hpp`. Spec: [ADR-0009](../../decisions/0009-movement.md)
point 10. Combat numbers are in [combat data files](../combat/data-files.md).

## Files

| File | Holds |
|---|---|
| `units/movement.json` | eight sections, each a struct of `MovementRules` (below) |
| `units/units.json` | per unit type: `passability` (walk class), `groupType` (`melee`, `antiHorse`, `ranged`, `mounted`; warriors only, required), `datRecord`, `scriptUnitId`, `scriptGroupId`, equip costs, stat patches |
| unit.dat (via `UnitStats`) | the `Speed` of each type |

| Section | Used by |
|---|---|
| `speed` | step ticks of each type: `stepTicksOf(speed, unitDatSpeed)` = Round(1/v) and Round(1.41/v) with v = Speed / `divisor` (storm: v x `stormPercent`), half to even; no speed, no step ([step-and-walk-action.md](walking/step-and-walk-action.md)) |
| `pathCost` | A* costs ([astar.md](pathfinding/astar.md)) |
| `interaction`, `outOfTheWay` | wait thresholds and tile weights ([obstacles-and-waiting.md](interaction/obstacles-and-waiting.md), [push-exchange-dodge.md](interaction/push-exchange-dodge.md)) |
| `jam` | [jam-meter.md](interaction/jam-meter.md) |
| `walk` | follow divisor, house-attack re-path period, closest-tile spiral depth ([route-goals.md](pathfinding/route-goals.md), [unit-placement.md](grid/unit-placement.md)) |
| `group` | order-check and fight-check periods, pushback factor and exponent, turn stay, exact-solver limit, greedy swap passes, hunger check and repeat ([orders-and-member-task.md](groups/orders-and-member-task.md), [formations.md](groups/formations.md)) |
| `animal` | [steer.md](animals/steer.md) |

## Mechanisms

`readMovementRules` requires every section and key, rejects unknown keys and any value outside its range, and reports the
error with the file path. `loadSimData` (`src/content/src/world_assembly.cpp`) reads the file once; `makeWorld` hands it to the world, which fills
`UnitDefinitions`: one member per section plus the `stepTicks` table, one entry per unit type. `UnitDefinitions` is not
saved or hashed: the file is part of the build, not of a save. A section left at its zero default (a test world without
data) switches its rule off: no routes, animals stand, no group order ever ends.

## Inputs and outputs

In: the JSON file and unit.dat speeds at load. Out: `MovementRules`, `StepTicks` per type. The simulation never reads the
files, only `UnitDefinitions`.

## Invariants

Every range keeps derived values (step ticks, path costs, weights) far from overflow. The octile heuristic needs
`straight <= diagonal <= 2 x straight`; a positive speed gives at least one tick per step.

## Deviations from Remake

None numbered. The constants are Remake's walking constants; the weights of `outOfTheWay` and the pushback factor are scaled
to integers (x1000, x100) so the simulation holds no float.

## Gaps

Some tuning stays a code constant, not in `movement.json`: the reachable-walk-target search radius (16 tiles,
`group_order.cpp`) and the bound of a member order's coordinates. Stat patches in `units.json` belong to the combat data
file.

## Tests

`movement_rules_test`: "movement.json holds KaM Remake's walking constants", "readMovementRules rejects bad files with a
located error", "Step ticks per unit.dat Speed (T1)", "Every unit type walks with the step ticks of its patched unit.dat
Speed (T1)" (needs the Remake directory, `[kam-remake]`). `unit_types_test` and `units_kam_remake_test` cover `units.json`.
