# Statistics

Part of the [economy architecture](README.md). Code: `hand_stats.hpp`, `goal.cpp` (`sampleCharts`), `plan.cpp`,
`world_houses.cpp`, `world_commands.cpp`, `house_work.cpp` (`countProduced`). Page layout comes from `statsSlot` in
`houses.json` and `units.json` ([data-files.md](data-files.md)), not from the sim.

## State

`World::m_handStats` holds one `HandStats` per hand:
- per house type: `quantity`, `wip` (plans and sites), `open` (complete, not closed for a worker);
- per unit type: `quantity` and `training`;
- monotone result counters: lost, killed, trained, equipped, built, destroyed, demolished, `warfareProduced`,
  `waresProduced` per ware.

`HandChart` history per hand holds the chart samples; it is saved.

## Mechanisms

- Counters are kept at the event they follow, never by scanning, and only `World`'s functions write them.
  - House counters: plan insertion and removal, site completion and destruction, `closedForWorker` toggles.
  - Unit `quantity`: `createUnit`, `kill` (at the death tick) and `animal_steer.cpp`.
  - `training`: the school functions ([school.md](people/school.md)).
  - Production: `countProduced`; market trades are not production.
- `sampleCharts` appends one `HandChart` sample per hand on tick 1 and every chart period up to `kMaxChartSamples`.
- `HandStats::visit` writes counters and chart history; vector sizes are the world's type counts.

## Inputs and outputs

In: the events above. Out: `handStats(hand)`, `handChart(hand)`, and the counts the goal evaluation reads.

## Invariants

`handStatsHold` (`world_check.cpp`) recounts houses, plans, units and school queues; monotone counters are not compared;
`open <= quantity` on load.

## Deviations from Remake

None numbered.

## Gaps

Counters are `uint16_t` or `uint32_t` and wrap silently. There is no read for per-hand ware totals or summed offers and
demands (an AI sums `stock`, `wareOut` and `offeredWares` itself, see the AI interface in [README.md](README.md)).

## Tests

Scenarios `stats_counters_placed`, `stats_plan_build`, `stats_plan_cancel`, `stats_house_destroyed`,
`stats_school_queue`, `stats_unit_starves`; `stats_panel_test` (`tests/ui`) for the page.
