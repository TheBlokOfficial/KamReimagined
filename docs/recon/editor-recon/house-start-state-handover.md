# Handover: start state of a house in a map

Branch `feat/sim-house-start-state`. The road owner (world save 97, optional `.krlayers` layer `roadOwner`) is done and
committed. Nothing of the house start state is written yet.

## To do

For each value: a field of `content::MissionHouse` (`original_map.hpp:45`), an optional key of the `.krmap` house entry
(`kr_map_json.cpp`: `writeHouses`, `readHouses` with its key list, `checkHouses`), the import in
`mission_terrain.cpp` (the handler of `SET_HOUSE_REPAIR_MODE`, line 286, is the pattern), a setup path into
`sim::World` used by `populateWorld` (`original_map.cpp:750`) and `insertHouse` (`mapdoc/display_world.cpp:38`), a
check that the mirrored display world equals a rebuilt one, and the documents and `CHANGELOG.md`.

| Value | Sim state | Remake command (`KM_MissionScript_Standard.pas`) |
|---|---|---|
| health | `House::damage` | `SET_HOUSE_DAMAGE` (:368); `World::damageHouse` destroys at the cap, so setup needs a limit below it |
| delivery mode | `House::deliveryMode` | `SET_HOUSE_DELIVERY_MODE` (:377); also see `pendingMode` / `modeAt` load checks |
| closed for the worker | `House::closedForWorker` | `SET_HOUSE_CLOSED_FOR_WORKER` (:400) |
| flag point | `House::rallyPoint` | `SET_RALLY_POINT` (:809, the file writes it 0-based with insets) |
| town hall gold | none beyond `input` | `ADD_WARE_TO_LAST` already fills the input up to 65535 |

To check before writing:

- `rallyPoint` is documented for a barracks (`world.hpp:374`, `World::canSetRallyPoint`). Whether a town hall or a
  woodcutter takes one in the sim decides what is stored for them; what the sim has no state for is left out.
- Town hall gold: confirm `addInputWares` keeps an amount above the type's `maxGold`.

No new saved field is expected: all of the sim state above is in the world save already, so the save version stays 97.

## Recorded hashes

`tests/content/terrain_work_golden_hashes.hpp` (slow) and `mission_golden_hashes.hpp` were recorded with save 95 and
were not renewed: the state hash now covers the road owners. They are renewed in the slow run.
