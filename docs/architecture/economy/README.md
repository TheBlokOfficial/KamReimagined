# Economy architecture (`kr::sim`)

**Status.** How the economy inside `kr::sim` works today. Each file below holds one mechanism with its rules, inputs and
outputs, invariants, deviations from Remake, gaps and test coverage; there is no global gap list. Where today's code
differs from an ADR's target the text says "today" or "target". Behaviour is specified in the design notes
`economy-g1-*` to `economy-g5-*` in [../../design/](../../design/) and bound by
[ADR-0015](../../decisions/0015-economy-g1.md), [0018](../../decisions/0018-economy-g2.md),
[0019](../../decisions/0019-economy-g3.md), [0020](../../decisions/0020-economy-g4.md) and
[0021](../../decisions/0021-economy-g5.md); element ids in code comments (`L5`, `P11`, `F9`, `S4`) point into those
notes. Tick order, state ownership and saves are in [sim.md](../sim.md) and [saves.md](../saves.md), not repeated.

**Scope.** In: whatever changes a house, a ware or a build site. Out: the Build tab and construction render (`game`,
`ui`), movement, combat, groups, and trade between players (the market is Remake's only, deviation #46). Numbers
(ranges, cycles, ages, costs, ratios) live in the data files of [data-files.md](data-files.md), never here. Deviation
numbers refer to [deviations.md](../../design/deviations.md) (Polish).

**Words.** *Slot*: an input or output place of a recipe house. *Stock*: wares a store or barracks holds by id. *Offer*:
pieces a house can give now. *Demand*: pieces it asks for that no delivery has taken. *Delivery*: one record binding one
piece, a source, a target and a carrier. *Site*: a house under construction. *Plan*: a placed house or field no builder
has started.

## Contents

| File | Holds |
|---|---|
| [houses/record-and-slots.md](houses/record-and-slots.md) | the `House` record, ware slots, reservation counters, delivery kind |
| [houses/lifecycle.md](houses/lifecycle.md) | insert, complete, assign worker, enter and leave, damage, destroy |
| [houses/citizen-home.md](houses/citizen-home.md) | how a citizen finds a home, staffing |
| [houses/commands-and-unlocks.md](houses/commands-and-unlocks.md) | house commands, unlock rules |
| [production/work-cycle.md](production/work-cycle.md) | the worker's work task, plans, worker kinds, woodcutter, beasts |
| [production/trees.md](production/trees.md) | tree state, growth wheel, felling, planting |
| [production/fields.md](production/fields.md) | field registry, growth, placement |
| [production/deposits.md](production/deposits.md) | stone and ore deposits, fish, exhaustion |
| [logistics/offers-and-pass.md](logistics/offers-and-pass.md) | offers and demands, the `Delivery` record, the assignment pass, cost |
| [logistics/delivery-task.md](logistics/delivery-task.md) | the carrier's task, rescue and retarget |
| [logistics/stores-and-modes.md](logistics/stores-and-modes.md) | stores, delivery modes, ware distribution |
| [logistics/market.md](logistics/market.md) | the market |
| [construction/plans.md](construction/plans.md) | plans, the placement query, re-check |
| [construction/assignment.md](construction/assignment.md) | builder assignment |
| [construction/site-build.md](construction/site-build.md) | the builder's task, dig, hits, completion, demolition |
| [construction/roads-and-fields.md](construction/roads-and-fields.md) | road, corn and wine work |
| [people/school.md](people/school.md) | school queue, training, graduation |
| [people/barracks.md](people/barracks.md) | recruits, equipping, joining groups |
| [people/condition.md](people/condition.md) | condition decay, starvation, thoughts |
| [people/inn.md](people/inn.md) | eating at an inn, hungry walk |
| [people/warrior-feeding.md](people/warrior-feeding.md) | feed order, food demand, hunger event |
| [statistics.md](statistics.md) | hand statistics and charts |
| [data-files.md](data-files.md) | data files and `HouseEconomy` |

## Where the economy runs in the tick

Phase numbers are those of [sim.md](../sim.md); the order is a contract.

| Phase | Economy work | Function |
|---|---|---|
| 3–5 | Falling trees, tree growth, field growth | `updateFallingTrees`, `growTrees`, `growFields` |
| 6 | Group hunger timer | `checkHunger` in `updateGroups` |
| 7 | Per unit: hunger decay, action, then `updateHungryWalk`, `updateEat`, `updateGoHome`, `updateWork`, `updateDeliver`, `updateBuild` (the first four again in the tick a house entry ends) | `updateUnit` |
| 8 | Delivery-mode flip, unstaffed counter, house sound events | `updateHouses` |
| 9 | School graduation | `updateSchools` |
| 10b | Re-check of plans whose view changed, right after `updateFog` | `recheckPlans` |
| 11 | House, plan, school, barracks and market commands | `changeHouse` and the `apply` overloads |
| 13 | Passability update marks logistics due | `markLogisticsDirty` |
| 14 | Builder assignment | `updateBuilderAssignment` |
| 15 | Logistics pass, only when due | `updateLogistics` |

A command for tick T applies at 11, so a plan it places is assigned and its builder walks in T, while its unit effects
start in T+1. A finished task step starts the next in the same tick (#38). Hits, hand-overs and gold deliveries change a
house in phase 7, before phases 8 and 15 see the tick.

## Interface for AI

An AI reads `World` between ticks and enqueues commands for its hand; they pass the validation of the player's
([sim.md](../sim.md) "Commands"). The reads are `World` const members today, `WorldView` is the target
([game-map.md](../game-map.md)).

| Purpose | Reads |
|---|---|
| Houses | `houses()`, `houseTypes()`, `houseEconomy()`, `houseHealth`; `House` fields (`buildState`, `workState`, `exhausted`, `deliveryMode`, `closedForWorker`, `wareIn`, `wareOut`, `stock`, `schoolQueue`, `recruits`, `eaters`, market fields) |
| Wares | `offeredWares(house, ware)`, `openDemand(house, ware)`, `foodDemandListed`, `builderDemandOpen` |
| Hand settings | `wareDistribution`, `unitChoice`, `houseUnlocked`, `houseLock`, `marketRatio(from, to)` |
| Planning | `checkHousePlan`, `canPlanField`, `planAt`, `houseAt` (`build_query.hpp`), `plansAt(tile)`, `fieldAt(tile)` |
| Statistics | `handStats(hand)`, `handChart(hand)`; unit condition and `shownThought` |

Commands: `PlaceHousePlan`, `RemoveHousePlan`, `AddFieldPlan`, `RemoveFieldPlan`, `DemolishHouse`, `SetRepair`,
`SetDeliveryMode`, `SetHouseAccept`, `SetHouseTakeOut`, `SetBarracksRecruitAccept`, `SetClosedForWorker`,
`SetWoodcutterMode`, `SetWareOrder`, `SetWareDistribution`, `SetMarketWares`, `SetMarketAmount`, `SchoolEnqueue`,
`SchoolRemove`, `SchoolMove`, `SetUnitChoice`, `EquipWarriors`, `SetRallyPoint`, `OrderGroupFeed`. Events out:
`PlanPlaced`, `PlanRejected`, `PlanRemoved`, `HouseDamaged`, `HouseDestroyed`, `HouseUnstaffed`, `HouseExhausted`,
`TreeFelled`, `WareOrderCompleted`, `MarketTraded`, `UnitTrained`, `TroopHungry`, `HandAttacked`.

**Gap.** There is no read for per-hand ware totals or summed offers and demands; an AI sums `stock`, `wareOut` and
`offeredWares` itself.
