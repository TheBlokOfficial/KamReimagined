# House commands and unlocks

Part of the [economy architecture](../README.md). Today's code: `world_commands.cpp`, `build_query.cpp` (unlock rules),
`world_houses.cpp`. Decision: [ADR-0026](../../../decisions/0026-house-unlock.md), note
[house-unlock.md](../../../design/house-unlock.md).

## Commands

House commands apply at phase 11 through `World::applyToHouse`; each `changeHouse` overload checks ownership and
applicability, and a refused command is dropped without effect. None draws RNG.

| Command | Effect and rule |
|---|---|
| `SetRepair` | builders repair a damaged `Done` house; owner only |
| `SetDeliveryMode` | records `pendingMode`, `modeAt = tick + kDeliveryModeDelay`; flips in the houses update of that tick; only a `Done` house that `acceptsWares()` ([stores-and-modes.md](../logistics/stores-and-modes.md)) |
| `SetHouseAccept` | store or barracks (barracks: arms only): refuse a ware or all; armor workshop: per input, no "all". At once, marks logistics due; stored wares stay |
| `SetHouseTakeOut` | store or barracks: the keep-in flag a TakeOut evacuation reads. At once |
| `SetBarracksRecruitAccept` | whether recruits pick this barracks; a recruit walking there seeks again |
| `SetClosedForWorker` | toggles; `Done`, has a post, not a barracks; updates `open` in `HandStats` |
| `SetWoodcutterMode` | only a type whose field work has chop and plant; switching to a single mode clears `exhausted` |
| `SetWareOrder` | signed delta to an order house's output slot, clamped to `kMaxWareOrder`; resets the completed flag |
| `SetWareDistribution` | writes the hand's table, resizes demand of all the hand's houses at once |
| `DemolishHouse` | `SetRepair` off, then `destroyHouse` ([lifecycle.md](lifecycle.md)) |
| `SetUnitChoice` | the hand's unit on a chooser page (school, barracks); per hand, not a house field |

## Unlocks

`World::houseUnlocked` says whether a hand may build a type: `Blocked` never, `Granted` always, `Default` only once a
house whose `releasedBy` is the type's parent has been built. `unlockReleasedHouses` runs in `insertBuiltHouse` and
`completeSite`: the `releasedBy` chain sets the unlocked flag, then the hand's unlock rules for the completed type set
other types `Granted` or back from `Blocked` to `Default`. Nothing re-locks. Masks and modes (`m_houseUnlocked`,
`m_houseLocks`) are saved and hashed; mission data supplies them. The placement query reads them
([plans.md](../construction/plans.md)). The Build tab order is `build_menu.json` ([data-files.md](../data-files.md)).

## Deviations from Remake

Distribution sliders, accept switches, take-out mode and woodcutter modes are Remake's own, kept (#45, ADR-0021). The
delivery-mode delay follows Remake (r16397).

## Gaps

`kMaxLockableHouseTypes` caps the lock masks ([record-and-slots.md](record-and-slots.md)).

## Tests

`house_test` (ware orders), `build_query_test` (unlock by `releasedBy`, lock modes, unlock rules), `command_codec_test`;
scenarios `unlock_rule_*`, `closed_worker_*`, `delivery_mode_*`, `store_refuse_*`, `no_take_out_*`.
