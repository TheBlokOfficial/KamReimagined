# ADR-0040: Group movement: slot claim by depth, then lanes

- **Status:** Accepted
- **Date:** 2026-12-10
- **Decided by:** the owner; deviation [#80](../design/deviations.md#d80) overrides the movement parts of
  [#44](../design/deviations.md#d44) and [#50](../design/deviations.md#d50)
- **Research:** [research.md](../recon/group-movement-recon/research.md) (causes in section 1, slot assignment in 4.5,
  variants in 5, order in 6, measurements in 7)

## Context
Squads jam at corners and gaps: routes ignore moving units, slots are assigned without regard to arrival order, and
arrived members are pushed and sent back (research section 1, causes C1-C3). The ladder of waits and side steps and the
slot assignment were ported from Remake r16397 row for row, so the jams are faithful but unwanted.

## Decision
One movement mechanism for every unit (civilians, soldiers, animals). There is no column or chokepoint logic, no
lock-step and no separate squad movement mode, for the reason given in [ADR-0012](0012-alternative-movement-mode.md).
Units stay local agents with a shared goal; the result must not look like a hive mind or a robot.

1. **MV1, slot claim by depth.** The Hungarian min-sum-of-squares assignment is replaced by a claim in turn. Members
   claim in order of their own distance to the order tile, nearest first, ties by slot index. Each takes the deepest
   free slot (depth is the projection on the approach vector, research 4.5), ties by the smallest lateral offset. The
   leader keeps slot 0. No save change.
2. **MV2, lanes (V1).** A derived congestion layer marks the next K tiles of every walking unit's route and is added
   to the path cost, so later routes run beside earlier ones. It is rebuilt on load from `route` and `routeIndex`, so
   there is no save change. To avoid a synchronised look: a per-unit start stagger of 0-3 ticks and a per-unit
   tie-break in the path search, both from the simulation RNG.
3. **Then measure** with the M1b baseline scenarios (research section 7).
4. **V2 "windows"** (space-time reservation, save version bump) only if stalls remain, and only after A1 and A2.
5. **Goal swap** is deferred. It returns only as a rare, rate-limited complement if measurements show shoving.

## Alternatives considered
- V3 PIBT-style local resolution → rejected: high risk of a robotic look (chains step in the same tick) and close to
  the removed `Flow` mode ([ADR-0013](0013-flow-movement-mode.md)).
- V2 windows directly → 4-6 slices and a save bump; C1 and C2 cause the open-ground jams, and V1 removes them with
  derived state only.
- Keep the global optimum (Hungarian) → ignores arrival order; its advantage is invisible in the common case.

## Consequences
- A visible deviation from Remake r16397 in slot choice, path shapes and start timing.
- Tests pinned to Remake timing change on purpose: `tests/sim/interaction_test.cpp`, `push_test.cpp`, the mission
  determinism hashes and the two `knownBug` scenarios.
- Determinism holds: integer state only, tie-breaks from the simulation RNG, ordering by slot and tick.
