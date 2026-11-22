# 2026-11-07: session 69, G2 implementation 4 (G2-7, G2-8a)

## Scope

- In scope: roadmap slices G2-7a, G2-7b, G2-7c (split into c1 and c2), a guard slice for unfinished sites, the G2-8
  mapping and G2-8a.
- Out of scope: G2-8b onwards; the session stopped at the main-context notice point after G2-8a.

## Done

- **G2-7a** (`b9ec898`): `World::openSite` (P5 recheck on arrival, Fenced `House`, plan closed, builder stays 2 ticks),
  `BuildTask` phases Dig and WalkOut with `site`/`tileIndex`/`ticksLeft`, S5 tile order and S6 timing (44 ticks per tile,
  flatten hook at 4 points), S7 effects (Digged lock, object and field entry removed, entrance Road overlay at the end of
  the first tile), `RouteQuery::extraWalk` so the digging builder crosses his own Digged tiles, save version 38.
- **Site guards** (`8013aac`): `seekHome`, `assignWorker`, `updateHouses`, `offeredWares`, `addInputWares` skip
  non-Done houses; the house render draws only Done houses until G2-17/G2-18.
- **G2-7b** (`b1ee9c8`, merge `61a3eeb`): S8 `flattenTile` in sim (public in `terrain_flatten.hpp` for tests), Remake
  units with `scaleMapHeight` moved from game into `passability.hpp`, `PassabilityRules::factorable` from
  terrain_kinds.json, recursion over 3×3 neighbours to depth 32, elevate rule ignored from depth 16.
- **G2-7c1** (`685fbf0`): Fenced demolish (S11, S21, S16) as a branch of `destroyHouse`: no rubble, locks cleared, Dig3 on
  the footprint, entrance road removed unless it predates the site; any damage destroys a Fenced site; an unreachable dig
  tile ends the task and leaves the site Fenced.
- **G2-7c2** (`870f624`): walk-out S9 with the shared scorer `siteExitTile` (salts `ExitTile`, `Push`), S10 (site Wood when
  the walk-out ends or the builder is lost), S22 push of a bystander blocking the dig on Fenced ground via `tryPush`,
  start-tile rule in `planRoute` (a unit on an impassable tile can still route).
- **G2-8 map**: `docs/archive/recon/economy-recon/g2-8-logistics-map.md` (pinned `870f624`, decisions in §7).
- **G2-8a** (`02ea197`): build ware ids by key (`timber`, `stone`) at assembly, `inputSlot` maps them to slots 0 and 1 on a
  Wood/Stone site, demand opens for the type's cost at the walk-out end and is never recomputed, serfs hand over at the
  door, `isStore` requires Done, `housesMatchTerrain` accepts slots 0..1 on sites, loads keep the ware table (`World::m_wares`,
  `wares()`), `game/world_assembly.cpp` passes `data.wares`.
- Quick suite 922/922 after the last merge.

## Decisions

- G2-7c split into c1 (demolish) and c2 (walk-out and push) after G2-7a ran out of budget twice.
- Fenced sites stay attackable (S16); only homes, work, logistics sources and render skip them.
- Flatten counts an outer vertex by its own terrain kind (sim keeps kinds per vertex, ADR-0004), not by the four tiles
  around it; depth counting starts at 0 for the dig's call.
- G2-8 gaps settled in the map's §7; **G2-8c (`targetUnit`, builder demands) moved into G2-11**, where the road builder is
  its first producer.
- S9 wording "salt = its tile" differs from A9 and the code (salt = purpose); the code follows A9.

## Open

- A site whose builder hits an unreachable dig tile stays Fenced with no builder; nothing reassigns it until the site
  tiers in `build_assign.cpp` are filled (G2-9).
- `pushOffDugTile` cannot fire (one unit per tile, the builder stands on the dug tile); pushes happen through `tryPush`.
  Candidate for removal in the review session.
- `digWalkable` builds a 16-tile mask on every step check; could be a direct lock and footprint test.
- The `World` ctor's ware table defaults to empty, so a world built without it silently supplies no site.
- `house_panel.cpp` may show a site's slots under its type's inputs (not checked).
- Session 68's walk-failure re-pick loop was not observed; no test covers it.
- Scenario vocabulary still cannot express plans, sites or builders (G2-14); all tests of this session are C++.

## Next sessions

1. **G2-8b** (High4 above Norm in the pass, `better`, `findBetterTarget`) from the G2-8 map §3 item 4 and §4; files
   `logistics_cost.hpp`, `logistics.cpp`, `delivery_target.cpp`. Check the map against `main` first (G2-8a changed one-line
   lookups in those files).
2. Then G2-9 (house construction) with its own mapping slice.
3. **Owner check of G1 in game** and the review session `c45fb84..main`, when the owner picks them.

## State

- Branch: `main`, pushed.
- Tests: quick suite 922/922.
- Not reviewed: `c45fb84..main`, grown by this session's ~1,370 added lines in 33 files (`src`, `tests`).
