# S4c handover

Branch `feat/ai-s4c-equip-feed`. S4c-1 (sim side) is done in `dfbfdac3`; S4c-2 (ai controller) is left. Findings 1-8 of
the first agent's handover stay valid (git history of this file, `2784a578`); the decisions taken in S4c-1 are below.

## S4c-1 done (`dfbfdac3`, check.ps1 green, 1273 tests)

- `OrderGroupFeed{group, hungryOnly = false}` (`src/sim/include/kr/sim/command.hpp:178-186`). With `hungryOnly` only
  members with `condition <= rules.hungryBelow` ask (still also `< feedBelow`, not `foodRequested`).
  `World::apply` (`src/sim/src/group_order.cpp:516-537`) clears `offenders`/`pushbackCount` only when
  `orderSourceOf(m_handControllers[hand]) == OrderSource::Player` (decision: controller-based, no second flag).
  Encoded in `command_visit.hpp:109-111`; world save 90 -> 91 (row in `tests/sim/world_save_test.cpp`).
- `RngDomain::Ai = 14` (`rng_domain.hpp`). RNG is counter-based (Philox keyed by seed, domain, salt, subject,
  nonce = tick), so there is no RNG state to save: `PlayerView::aiRandom(subject, salt = 0)` returns a
  `core::RandomStream` for this tick; draws from one stream are sequential (`below(4)` 10 times = 10 draws).
- `PlayerView` (`player_view.hpp`): `unitTypes()` (keys, `groupType`, `rules.hungryBelow`), `isBarracks(house)`,
  `barracksEquips(house, unitType)`, `equipCost(unitType)` (span of ware ids, one piece each; backed by the new
  public `World::equipCost`). Existing: `forEachOwnHouse` (`House::recruits`, `stock[ware]`, `buildState`),
  `forEachOwnUnit` (`condition`, `group`, `joinsGroupOnExit`, `type`), `groupInFight`, `groupType`.
- Scenario vocabulary: `"feed": "hungryOnly"` (README orders table); scenarios `feed_hungry_only.json` and
  `feed_whole_group.json` (same world, 2 vs 4 bread taken). Not tested: the AI feed keeping offenders (not
  expressible in a scenario; a sim unit test would need a combat setup) — candidate for the risk audit.

## S4c-2 brief (ai module only, `opus`)

Size: read ~350 lines (`classic_controller.cpp:140-165` update, `:318-430` fill for the demand/position pattern,
`:596-665` state, `classic_controller.hpp` ~120, `tests/ai/classic_controller_test.cpp` state tests ~100, Remake
`KM_AIGeneral.pas:195-327` ~130 for confirmation only), write ~260 (feed ~25, demand ~30, equip loop + clocks ~110,
state v5 ~30, tests ~60) plus scenarios ~3 x 50. Fits one opus agent if it skips re-reading the sim.

1. **Feed** (`feedGroups`, every cycle before `fillDefencePositions`, `classic_controller.cpp:161-162`): per own group
   (slot order) with `!view.groupInFight(id)` and member-condition sum `/` count `< unitTypes().rules.hungryBelow`
   -> `sink` `OrderGroupFeed{id, .hungryOnly = !m_setup.noBuild}`.
2. **Demand** per `data::UnitGroupType` (Melee, AntiHorse, Ranged, Mounted = Remake order; confirm): for each defence
   position, missing members = `troopParams[groupType].groupSize` minus the held group's member count (no group: the
   full size), as `KM_AIGeneral` / `TKMArmyDemand`; then minus 1 per own unit with `joinsGroupOnExit` of that group
   type (floored at 0). Confirm the exact demand formula in Remake `KM_AIDefensePos.pas` before writing.
3. **Equip** (`equipWarriors`, after `launchAttacks`, `:163`), handover finding 6: exits on `maxSoldiers != -1 &&
   army >= maxSoldiers`, neither clock open (`tick >= lastIron + equipRateIron` and armyType != Leather; leather
   likewise with != Iron), total demand 0. Barracks = own houses in slot order with `view.isBarracks(id)` and
   `buildState == Done`. Per barracks: `auto r = view.aiRandom(id.slot)`; up to 10 `r.below(4)` until that type's
   demand > 0, else **break** out of the barracks loop. Train order (units.json keys): melee `sword_fighter,
   axe_fighter, militia`; anti-horse `pikeman, lance_carrier`; ranged `crossbowman, bowman`; mounted `knight, scout`;
   iron = `sword_fighter, crossbowman, pikeman, knight`. For each: while (iron ? canIron : canLeather) and demand > 0
   and under cap and locally predicted success (`recruits` left, every `equipCost` ware in a local copy of `stock`,
   `barracksEquips`) -> `EquipWarriors{id, type, 1}`, spend locally, demand--, army++, set `lastIron` (iron unit or
   armyType IronThenLeather) / `lastLeather` (leather unit or IronThenLeather) to the tick; else next type. Unit type
   ids by key via `view.unitTypes().types[i].key`. Army count = own units whose type has a group type
   (`UnitKind::Warrior`).
4. **State v5** (`kStateVersion` 4 -> 5, `:20`): v4 layout + `lastIron`, `lastLeather` (u32). Accept v4 and v3 with
   both clocks 0. `m_started = version == kStateVersion` (`:662`) must become `version >= 4` (v4 has attacks); the
   `remaining()` size check (`:628`) adds 8 bytes for v5. Update the header comments.
5. **Tests**: tests/ai state v5 round trip and v4 accepted. Scenarios (ADR-0017, mapping section 6 rows 1-6): AI hand
   with a stocked barracks equips at the iron/leather pace; `maxSoldiers` cap; hungry AI group fed hungry-only.
   Check the README vocabulary for AI-hand barracks stock and recruits and for unit counts by type; add first if
   missing.
6. `tools/check.ps1 -BuildDir build/<name>`.

Owner's in-game check after S4c-2: a TPR mission with a stocked AI barracks (TPR12/TPR14, 750 per ware): the AI
equips about one warrior per 500 ticks (iron) / 1000 (leather) and its hungry groups walk to be fed.
