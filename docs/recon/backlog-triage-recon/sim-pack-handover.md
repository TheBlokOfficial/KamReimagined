# Sim pack handover (branch fix/sim-pack)

Done: B-077 (commit "fix(sim): a school fill order takes the slot its first unit frees by starting"); `SchoolEnqueue`
now starts training as soon as slot 1 is filled, so the fill order goes on to fill the freed slot (Remake
`KM_HouseSchool.pas:116-133`). Scenario `school_queue_fill_gold`.

Left, starting from that commit:

1. **B-036 `besideIn`** (`src/sim/src/logistics.cpp:71-81`). Verified: Remake's unit-demand check
   `RouteCanBeMade(PointBelowEntrance, Unit.Position, tpWalk, 1)` (`KM_HandLogistics.pas:1223-1225`) is shared by
   builders and warrior food, and radius 1 takes the tiles with distance² <= 1 = own tile + 4 orthogonal
   (`KM_Terrain.pas:4138-4152`). The code change was written and reverted: replace the 8-neighbour loop with the own tile
   plus 4 orthogonal steps (`std::ranges::any_of` over a 5-element `TilePos` array). Also update
   `docs/design/economy-g2-construction.md` L4 row (:144) and point 21 (:193), which still say "not its own tile".
   Scenario attempt failed: a warrior at (15,5) with water at (14,4),(15,4),(16,4),(14,5),(16,5),(16,6) and a
   `grown_tree` at (15,6) was still fed by the old and new code alike, so object 90 does not block the diagonal step to
   (14,6) (the tile is in the store's area). A working scenario needs a diagonal-blocking object (check
   `mapelem.dat` flags via `PassabilityRules::diagonalBlocked`) or a unit on a tile outside every Walk area; if none is
   in the palette, add the palette entry first.
2. **B-034 rest**: not started (step-aside `unit_interaction.cpp:525`, `:706`; site exit `:744`; tree planting
   `tree_growth.cpp:99,115`; drop the `group_march.cpp` bullet from `docs/backlog.md`).
3. **B-071 follow-up**: not started (keep the hungry thought instead of Quest when a hungry homeless unit finds no home,
   `KM_Units.pas:646-649`; add `inn_homeless_worker_eats` to the scenario list in
   `docs/architecture/economy/people/inn.md:55`).
