# Slice map: B-001 woodcutter cutting point, B-023 road owner on the minimap

Pinned to `d03b9000`. Nothing built or run. `R:` = `D:\Projekty\kam_remake_ref\src`. O = Observable, I = Internal.

| Slice | Content | Read / write (lines) | Save version | Order |
|---|---|---|---|---|
| S1 = B-001 | cutting point: data, sim, input, flag, scenarios | ~1500 / ~250 | 94 -> 95 | merge first |
| S2 = B-023 | road owner in terrain and fog memory, minimap | ~1400 / ~180 | 94 -> 96 | merge second |

One agent each; they can run in parallel in two slots. Shared files: `world_save.hpp:20` (version; S2 rebases and sets 96)
and `world.hpp` (separate regions). Each leaves `main` green alone. Owner decisions: none (Remake answers every point).

## 1. B-001 woodcutter cutting point

### 1.1 Remake behaviour

| Point | Behaviour | Tag | Source |
|---|---|---|---|
| Model | Same flag point as the barracks rally point; default = tile below entrance, which means "unset" | I | `R:houses/KM_Houses.pas:2550-2579` |
| Set | Right click on map or minimap with the woodcutter selected. No panel button in game (the page has only the mode radio and its cycle button) | O | `R:gui/KM_InterfaceGamePlay.pas:766-783,4063-4087`; `R:gui/pages_game/KM_GUIGameHouse.pas:524-536` |
| Refusal | No walk route to the **clicked** tile (map: from below, left or right of the door; minimap: below only): "can't place" sound, nothing changes | O | same |
| Limit | 5 tiles (Euclidean) from the tile below the entrance. A farther click is accepted and silently moved back | O | `R:common/KM_Defaults.pas:306`; `R:houses/KM_HouseWoodcutters.pas:65-68` |
| Snap | Walk from the clicked tile back towards the door until the tile is within 5 and walkable (algorithm below). Passability only, no connectivity test | O | `R:terrain/KM_Terrain.pas:3868-3894` |
| Revalidation | Every work plan (and lost-resource replan) snaps the stored point again, so a point that got built or planted over moves towards the house | O | `R:units/KM_UnitWorkPlan.pas:143-147,256-260`; `R:houses/KM_Houses.pas:2596-2600` |
| Use | A set point replaces the entrance as the centre of the radius (10), of the weighted target pick, of felling **and** planting, and of the "no trees" test | O | `R:units/KM_UnitWorkPlan.pas:146-147,170-171,259-279` |
| Trees run out | Depleted message relative to the point; the point stays, the worker does not fall back to the house | O | `KM_UnitWorkPlan.pas:276-282` |
| Message reset | Any set of the point clears the depleted state (the compare is against a field that is never assigned) | O | `R:houses/KM_HouseWoodcutters.pas:71-80` |
| Running action | Not interrupted; read at the next plan | O | `KM_UnitWorkPlan.pas:256` |
| Drawing | Only while the house is selected and the point is set: GUI sprite 660 in the owner's colour at the tile centre + pivot, dotted line from the entrance; shows through fog unless fully fogged | O | `R:res/KM_ResHouses.pas:679`; `R:render/KM_RenderPool.pas:520-561` |
| AI | Remake's AI city planner also sets cutting points | O | `R:ai/newAI/KM_CityPlanner.pas:448-450` (out of scope; useful later for skirmish AI) |

Snap (O = door tile, T = clicked, cap 5):

```
n = min(5, floor(|T-O|)); cur = T
while n >= 0 and (distSq(O,cur) > 25 or !walkable(cur)):
    cur = O + round(n * (cur-O) / |cur-O|)     // from the already rounded cur
    n -= 1
```

No floats in sim. For one component: `k = isqrt(4*n*n*d*d / lenSq)` (integer division), `result = sign(d) * ((k+1)/2)`.
`n == 0` gives O. Check values from O=(10,10): T=(22,10) -> (15,10); T=(16,14) -> (14,13).

### 1.2 Design: reuse the rally path whole

No new command, no new `House` field, no codec or panel change. `SetRallyPoint` (`command.hpp:171-176`, codec
`command_visit.hpp:105-108`, `kNeedsHand` `world.cpp:37`), `House::rallyPoint` (`house.hpp:156-158`, save and hash
`house.hpp:254-262`), scenario order and expectation `rallyPoint` (`scenario_order_table.cpp:192,433-436,708`,
`scenario_expect_table.cpp:235,693,1120`) and `pendingHouse` (`pending_view.hpp:26-27`) already carry it.

Save: layout unchanged, behaviour changes, so bump `kWorldSaveVersion` to 95 (`world_save.hpp:20`); old saves and
replays are refused, peers of another build fail the check at `guest_start.cpp:22`. Hash: no new field; the point is
now written by woodcutter commands and by replanning.

Fog: keep the rally rules unchanged (`barracks.cpp:87-98`: unexplored refused, grey tile uses the remembered
passability, visible tile live). The snap uses live passability, only within 5 tiles of the owner's own house (I).

### 1.3 Signatures and call sites

- Data: `std::uint8_t flagRange = 0;` next to `fieldRange` in the work plan and `HouseEconomy`
  (`work_plans.hpp:29,46,130,205`; keys and parse `work_plans.cpp:223,314,545`), and `"flagRange": 5` on the woodcutter
  (`assets_src/houses/work_plans.json:49`). 0 = no cutting point.
- `world.hpp:338-341,846,860-861`: keep the names `canSetRallyPoint` / `SetRallyPoint`, widen their contract comments.
  Predicate: `isBarracks(house) || m_houseEconomy[house.type].flagRange > 0` (bounds-check the type). Public
  `[[nodiscard]] bool hasFlagPoint(const House&) const noexcept;` for game code.
- New private `[[nodiscard]] TilePos flagPointWithin(const House& house, TilePos tile, std::int32_t range) const noexcept;`
  (the snap above). Origin: door tile if walkable, else its left, else right; none: leave the point unset. Remake
  draws a random side when both work; fixed left needs no RNG (I).
- `barracks.cpp:82-84`: predicate. `barracks.cpp:112-120`: for `flagRange > 0` snap `command.tile` first, then the
  existing door-means-unset rule, and set `house.exhausted = HouseExhaustion::None`. `barracks.cpp:181` is already
  guarded by `isBarracks`.
- `house_work.cpp:684-782` `planWoodcutterWork`: at the top, if a point is set, re-snap and store it (door result ->
  `nullopt`); `centre = rallyPoint.value_or(door)`. Use `centre` in the scan bounds and distance (707-712) and in
  `pickSpot` (776; signature at 65). Keep `area` from the door (687-690).
- `game_input.hpp:233-234`, `game_input.cpp:1022-1031`: rename `selectedOwnBarracks` -> `selectedOwnFlagHouse`, test
  `hasFlagPoint`. Uses at `game_input.cpp:367` (minimap) and `1045` (map) then work unchanged; fix comments 365-366,
  1043-1044.
- `game_session.cpp:572-603` `addRallyFlag`: sprite 249 for a barracks, 660 for a woodcutter; comments 573-575.
  `drawRallyLine` (605-631) works as is. Declarations `game_session.hpp:229,332-333`.
  Not verified: that our GUI archive holds sprite 660 with its team mask (the install exports `4_0660.png` and
  `4_0660a.png` from `GUI.rxx`). `addRallyFlag` silently draws nothing past `geometry.size()`, so check in game.
- `house.hpp:156-158`: comment (barracks and woodcutter).

### 1.4 Steps and tests

1. Data field and parser. 2. Sim predicate, snap, command, planner. 3. Version 95. 4. Input and flag. 5. Format,
tests; save format version changed, so full quick suite (contract).

Scenarios in `tests/data/scenarios/` (order `rallyPoint`, expect `rallyPoint`; see `barracks_rally.json`):

- `woodcutter_cutting_point.json`: trees near the point (outside 10 of the door) are felled; trees near the door but
  outside 10 of the point stay. Also a planting case in `PlantOnly`.
- `woodcutter_cutting_point_clamp.json`: the two check values above; a click on the door unsets; an unreachable tile
  and an unexplored tile change nothing.
- `woodcutter_cutting_point_moves.json`: a house plan or tree over the stored point moves it towards the door at the
  next plan; no trees around the point reports exhaustion, a new set clears it.

C++: one case in `tests/game/pending_view_test.cpp` (queued woodcutter point shows at once). No codec test change.

Files: `assets_src/houses/work_plans.json`, `work_plans.hpp/.cpp`, `world.hpp`, `house.hpp`, `barracks.cpp`,
`house_work.cpp`, `world_save.hpp`, `game_input.hpp/.cpp`, `game_session.hpp/.cpp`, scenarios and their registration,
`pending_view_test.cpp`.

## 2. B-023 road owner

### 2.1 Remake behaviour

| Point | Behaviour | Tag | Source |
|---|---|---|---|
| Set | Labourer's road, house dig entrance and the mission script's road command store the hand on the tile | I | `R:terrain/KM_Terrain.pas:2208-2224`; `R:units/tasks/KM_UnitTaskBuild.pas:282,743`; `R:mission/KM_MissionScript_Standard.pas:456-457` |
| Cleared | Removing the road or field clears the owner | I | `KM_Terrain.pas:2246-2310` |
| Ownerless | Road without owner (map data, script overlay) shows the terrain colour | O | `KM_Terrain.pas:3185`; `R:minimap/KM_MinimapGame.pas:112-139` |
| Minimap | Owned road in the owner's flag colour, on any revealed tile; a non-animal unit on it gives its owner's colour | O | `KM_MinimapGame.pas:96-115` |
| Hand's death | Roads keep their owner | O (inferred: the only bulk clear found is hand removal, `KM_Terrain.pas:2353-2388`) |

Our warriors are already painted after roads and civilians are skipped by deviation #66 (`minimap.cpp:369-374`), so the
unit-on-road rule needs no code. Remake has no tile memory for the owner; ours must remember it with the overlay, or a
grey tile would reveal who rebuilt a road.

### 2.2 Signatures

- `terrain.hpp`: `static constexpr std::uint8_t kNoRoadOwner = 255;`,
  `[[nodiscard]] std::uint8_t roadOwnerAt(std::int32_t x, std::int32_t y) const noexcept;`,
  `void setTileOverlay(x, y, TileOverlay overlay, std::uint8_t roadOwner = kNoRoadOwner) noexcept;` (line 232),
  `TileWrite::roadOwner` (257-263), `std::vector<std::uint8_t> m_roadOwners;` (near 299). Invariant: an owner only on
  `TileOverlay::Road`; the setter drops it otherwise.
- `terrain.cpp`: constructor (~23), `noteTileWrite` (60-63), setter compares overlay **and** owner (73-83),
  `visitFields` adds `ar.bytes(self.m_roadOwners, tileCount)`, size check and load check
  (`255, or < kMaxPlayers on a Road tile`) (131-153). Save and hash both come from this visit.
- `terrain_state.hpp:39`, `terrain_state.cpp:30-37`: owner parameter; the early return must also compare the owner.
- `world.hpp:960`, `build_field.cpp:72-74`: `setTileOverlay(TilePos, TileOverlay, std::uint8_t roadOwner = 255)`.
- `fog.hpp:78-91`: `SeenTile::roadOwner = 255` (default member, in `==`). `world_fields.cpp:131-143` (`liveTile`) and
  179-184 (`look.roadOwner = row.roadOwner`). `fog.cpp:651-676`: serialise and validate it.

`TerrainView` and the render's seen view stay as they are.

### 2.3 Writers of a road

| Site | Owner |
|---|---|
| `build_field.cpp:257` (labourer finishes) | the builder's hand |
| `build_dig.cpp:99` (house dig entrance) | `site->owner` |
| `world_houses.cpp:561` (demolish restores road) | `destroyed.owner` |
| `mission_terrain.cpp:539` (script house entrance) | `*m_hand` |
| `mission_terrain.cpp:113-115,792-794` (`layRoads`) | index into `m_roadsByHand` (pass it in) |
| `original_map.cpp:184-187`, `scenario_build.cpp:120-127`, `mission_units.cpp:105` (scratch) | none |

Before editing, grep `TileOverlay::Road` again for a writer added since this commit.

### 2.4 Minimap

`minimap.cpp:355-367` `paintRoads`: owner = `objects.unfiltered ? objects.world.terrain().roadOwnerAt(x, y)
: objects.world.seenTile(objects.hand, {x, y}).roadOwner`; keep the explored test; skip `kNoRoadOwner`; colour
`ownerColour(objects, owner)` (321-323). Remake shows terrain under an ownerless road, so `roadColor` goes:
`assets_src/ui/minimap.json:2`, `minimap_settings.hpp:18,25`, `minimap_settings.cpp:72-74`,
`tests/game/minimap_test.cpp:372-383`.

Command codec: none. Save: version 96; the layout gains one byte per tile and one per remembered tile. Hash: every
state hash changes; any pinned hash value must be regenerated from the new code, not hand-edited.

### 2.5 Steps and tests

1. Terrain array and invariant. 2. TerrainState, World setter, writers. 3. Fog memory. 4. Version. 5. Minimap and
settings. 6. Format, area tests, full quick suite.

- Scenario vocabulary: tile expectation `roadOwner` (hand or none) beside `overlay`
  (`scenario_file.hpp:452`, `scenario_expect_table.cpp:878,1143`; README of scenarios).
- Scenario: a labourer's road and a house dig entrance belong to the builder; demolishing restores the entrance road
  with its owner; a map road has none; a removed road has none.
- `tests/sim`: save/load keeps the owner and hash; a load with an owner on a non-road tile fails; dynamic fog: a hand
  that lost sight keeps the old overlay and owner after the road changes hands.
- `tests/content`: a `.dat` road command (`ctSetRoad`) under two players gives each tile its hand.
- `tests/game/minimap_test.cpp`: owned road painted in the player colour, ownerless road not painted.

Files: `terrain.hpp/.cpp`, `terrain_state.hpp/.cpp`, `world.hpp`, `build_field.cpp`, `build_dig.cpp`,
`world_houses.cpp`, `fog.hpp/.cpp`, `world_fields.cpp`, `world_save.hpp`, `mission_terrain.cpp`,
`scenario_file.hpp`, `scenario_expect_table.cpp`, `minimap.cpp`, `minimap_settings.hpp/.cpp`, `minimap.json`, tests.

## 3. After the merges (not for the implementers)

Deviation #66 (`docs/design/deviations.md:31-32`, Polish) drops "drogi w neutralnym kolorze"; `docs/design/minimap.md`
row 2 and lines 91-93; ADR-0032 mention; remove B-001 and B-023 from `docs/backlog.md:7,56`.
