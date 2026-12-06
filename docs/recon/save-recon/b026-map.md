# B-026 mapping: a save in the tick of `destroyHouse` does not load

**Question.** Why a world saved after `destroyHouse` and before the end-of-tick sweep is refused by `loadWorld`, whether
it is still current, and where the fix goes.

**Answer in short.** Still current on `main` (`c794410`), reproduced: `loadWorld` returns `ReadError::InvalidValue`
(5). The destroyed house stays in its pool slot as `Dying` until `sweepUnits()` frees it, and the pool saves Dying
slots with their value. `destroyHouse` has already cleared the footprint locks of its plan tiles (`TileLock::None`), but
the load check `housesMatchTerrain` walks the houses with `forEach`, which includes Dying ones, and demands a footprint
lock on every plan tile of each, so the Dying house's own cleared tiles fail it. Skipping only the footprint part of the
check for a Dying house makes the save load, with the same state hash before and after one more tick on both sides
(throwaway test, reverted). The save bytes and layout do not change, so `kWorldSaveVersion` stays 87.

**Reach.** Players are not affected: `World::tick()` applies commands and damage before `sweepUnits()`, and the game
saves between ticks, so no Dying house exists at a save point. Only a caller of the public `destroyHouse` (or
`damageHouse`) outside `tick()` reaches it: tests (the 14a recount test, where it was found). It still breaks the
documented contract of `saveWorld`, "Valid at any frame" (`world_save.hpp:22`).

## Origin

`git show c03901b` (backlog review), the removed backlog entry:

```
- **B-026** (2026-11-15) Saving in the same tick as a house destruction fails to load.
  - A save right after `destroyHouse` in the same tick (before the sweep); found writing the 14a recount test, not investigated.
  - Real saves are taken between ticks, so it may only affect tests.
```

## The state between destroy and sweep

`src/sim/include/kr/sim/pool.hpp:14-19`, `:74-97` (kill marks Dying, sweep frees):

```
    enum class SlotState : std::uint8_t {
        Free = 0,
        Alive = 1,
        Dying = 2, // killed this tick: still resolvable, freed by the next sweep()
    };
...
        bool kill(Id id) noexcept {
            Slot* slot = findSlot(id);
            if (slot == nullptr || slot->state != SlotState::Alive) {
                return false;
            }
            slot->state = SlotState::Dying;
            --m_aliveCount;
            return true;
        }

        // Frees every Dying slot in increasing slot order, so the highest one is the first reused.
        void sweep() {
            ...
        }
```

`src/sim/include/kr/sim/pool.hpp:193-203` (a Dying slot is saved with its value):

```
            for (auto& slot : self.m_slots) {
                ar.value(slot.generation);
                ar.value(slot.state);
                ar.check(slot.generation != 0 && isValidState(slot.state));
                if (!ar.ok()) {
                    return;
                }
                if (slot.state != SlotState::Free) {
                    T::visit(ar, slot.value);
                }
            }
```

`src/sim/src/world_houses.cpp:465`, `:505-508` (`destroyHouse`: kill, then the plan tiles lose their locks):

```
        static_cast<void>(m_houses.kill(id));
...
        forEachPlanTile(
            m_terrain, type.plan, destroyed.x, destroyed.y,
            [this, &type, &destroyed, fenced, ruin, &random](std::int32_t tileX, std::int32_t tileY) {
                m_terrain.setTileLock(tileX, tileY, TileLock::None);
```

`src/sim/src/world.cpp:997-1013` (in a tick, commands run before the sweep, so a save between ticks sees no Dying
house):

```
        for (const IssuedCommand& issued : m_pending) {
            ...
        }
        m_pending.clear();
        ...
        m_lastTerrainDirty = dirty;
        sweepUnits();
```

`src/sim/src/animal_steer.cpp:162-169`: `sweepUnits()` sweeps units, groups, projectiles, houses, deliveries, house and
field plans.

## The check that refuses it

`src/sim/src/world_save.cpp:342-348`:

```
        Pool<House>::visit(ar, self.m_houses);
        if constexpr (Ar::kLoading) {
            if (ar.ok()) {
                ar.check(housesMatchTerrain(self.m_terrain, self.m_houses, self.m_houseTypes,
                                            self.m_houseEconomy));
            }
        }
```

`src/sim/src/world_check.cpp:43-56`, `:111-128` (Dying houses included; every plan tile needs a lock its build state
allows):

```
    bool housesMatchTerrain(const Terrain& terrain, const Pool<House>& houses,
                            const data::HouseTypeTable& types, std::span<const data::HouseEconomy> economy) {
        bool valid = true;
        std::vector<std::uint8_t> planned(terrain.locks().size(), 0);
        houses.forEach([&](EntityId<House>, const House& house) {
            ...
            if (house.type >= types.types.size() || house.owner >= kMaxPlayers || house.x < -margin ||
                ...
                valid = false;
                return;
            }
...
            const std::uint8_t allowed = footprintLocks(house.buildState);
            bool onMap = false;
            forEachPlanTile(terrain, types.types[house.type].plan, house.x, house.y,
                            [&](std::int32_t x, std::int32_t y) {
                                std::uint8_t& tile = planned[terrain.tileIndex(x, y)];
                                tile = tile == 0 ? allowed : static_cast<std::uint8_t>(tile & allowed);
                                valid = valid && tile != 0;
                                onMap = true;
                            });
            valid = valid && onMap;
        });
        // planned is 0 off every plan, else the locks allowed there; RoadWork and FieldWork are not
        // checked here.
        const std::span<const std::uint8_t> locks = terrain.locks();
        for (std::size_t i = 0; valid && i < locks.size(); ++i) {
            const std::uint8_t bit = locks[i] <= kTileLockMax ? lockBit(static_cast<TileLock>(locks[i])) : 0;
            valid = planned[i] == 0 ? (bit & kFootprintLocks) == 0 : (bit & planned[i]) != 0;
        }
```

The other house checks already treat Dying houses right: `handStatsHold` counts `forEachAlive`
(`world_check.cpp:207`), `houseAt` searches `forEachAlive` (`world.cpp:769`). The later per-house loop in the load
(`world_save.cpp:425-448`) runs `forEach` and indexes `m_houseEconomy[house.type]` and `isBarracks`, which relies on
`housesMatchTerrain` having bounded `type` for Dying houses too.

## Reproduction (throwaway, reverted)

Appended to `tests/sim/world_save_test.cpp`, built with `tools/check.ps1 -BuildDir build/b026 -Target kr_sim_tests
-NoTests`:

```
    World original = makeWorld();
    const EntityId<kr::sim::House> house = original.insertBuiltHouse(0, 0, 14, 14);
    original.tick();
    original.destroyHouse(house, 0);
    World loaded = makeWorld();
    CHECK(kr::sim::loadWorld(kr::sim::saveWorld(original), loaded) == ReadError::None);  // 5 == 0 on main
    CHECK(stateHash(loaded) == stateHash(original));
    loaded.tick();
    original.tick();
    CHECK(stateHash(loaded) == stateHash(original));
```

On `main` the first check fails with `5 == 0`. With fix option A below all checks pass, and the `[save]` cases stay
green (6629 assertions in 74 cases).

## Fix options

- **A (recommended).** In `housesMatchTerrain`, keep the bounds, ware and worker checks for every house but skip the
  footprint contribution of a Dying one: name the id in the lambda and `if (!houses.isAlive(id)) return;` before
  `footprintLocks`. About 4 production lines in `world_check.cpp`, plus the comment above the function ("of the living
  houses"). Keeps `type` bounded for the later `forEach` at `world_save.cpp:425`.
- **B.** `forEachAlive` for the whole lambda. Shorter, but a corrupt Dying house with an out-of-range `type` would pass
  and reach `m_houseEconomy[house.type]` at `world_save.cpp:446`; rejected.
- **C.** Narrow the contract instead: `saveWorld` documented as between ticks only, with an assert on Dying slots.
  Contradicts "Valid at any frame" and other pools (units, groups) already load Dying entries; rejected.

**Format version.** Unchanged at 87: the written layout is the same, only a load check relaxes, and the schema
fingerprint does not move.

## Proposed slice

One `implementer` (opus, save): option A in `src/sim/src/world_check.cpp:36-121`, plus one critical case in
`tests/sim/world_save_test.cpp` (the reproduction above; for a Done house, optionally a Fenced site too). A scenario
file cannot express it: the harness saves between ticks (`tests/content/scenario_support.hpp:79-81`) and a scenario's
`demolish` is a command applied inside the tick before the sweep, so no Dying house ever exists at its save point; no
new vocabulary is worth adding for a state players cannot reach. Size: read ~0 beyond this note (excerpts suffice;
`makeWorld`/`stateHash` helpers in the test file), write ~5 production + ~15 test lines: `0/20`.
