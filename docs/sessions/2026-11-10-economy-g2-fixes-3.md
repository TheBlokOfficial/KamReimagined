# 2026-11-10: session 79, G2 in-game fixes, round 3 (G2-33)

## Scope

The five open items of the session 78 note: slow stone delivery on TSK20, the release build, the plan placement
flash, the ware row draw order and the site entrance road timing.

## Done

- **Plan placement flash** (`fix/game-plan-flash`): the House-to-Road switch was checked in `GameInput::updateWorld`,
  which runs before `session.advance`, so the frame whose tick created the plan still drew the house cursor over the
  occupied footprint (red X on top of the new ropes and tablet). The switch now lives in `GameInput::afterTicks`, called
  in `application.cpp` right after the ticks, and it also refreshes the build panel. The ropes and tablet were never
  late; they are rebuilt from world state every frame.
- **Ware row order** (`fix/ui-ware-row-order`): Remake's `TKMWaresRow` draws the rightmost copy last, on top, each
  copy centred at native size in a 14 px slot. Ours drew the leftmost on top because the UI tree draws siblings in
  creation order and the rightmost icon was created first. The icons are now created leftmost first; positions are
  unchanged.
- **Entrance road timing** (`fix/sim-site-entrance-road`): `build_dig.cpp` laid the road when `tileIndex == 0` (the
  first tile dug) instead of when the dug tile is the entrance. Demolishing a Fenced site now decides "the dig laid the
  road" from the entrance tile's Digged lock. Our dig order already matches Remake's (bottom row first, right to left).
  Test in `tests/sim/site_dig_test.cpp`.
- **Release build** (`fix/build-release-werror`): `[[maybe_unused]]` on an assert-only variable in `walk_connect.cpp`,
  and an insertion sort over at most four corner groups in `TerrainStyle::layeredLook` in place of `std::sort`, whose
  inlined range GCC -O2 could not bound (a false `-Warray-bounds`).
- `main` builds without warnings in debug and release, and the quick suite passes 975/975.

## Slow stone delivery: not reproduced

A new headless probe on TSK20 (hand 0, store at 45,147 with 3999 stone, the mission's 6 serfs and 3 builders, road
plans 1–3 tiles from the door and rows of 12 plans up to 6 tiles away, 49 deliveries over 5 runs) paired every stone
demand with a serf in the tick it appeared. Demand to hand-over took 45–190 ticks, mostly the serf's walk. Forcing the
logistics pass every tick changed nothing, and neither the `chooseBest` break nor the exact-tile demand leg showed up.
Remake research agrees with our rules: pairing every `Hands.Count` ticks, unreachable candidates skipped, the serf
stops 1.42 from the builder and rechecks every 5 ticks. The session 78 figure of 1500–2000 ticks is unconfirmed, and
the owner's in-game report may have come from the occupancy assert fixed in G2-32 or from a situation the probe lacks
(plans far away, competing house demand, the UI command path).

The probe is `tests/game/stone_delivery_probe_test.cpp` in the agent worktree
`.claude/worktrees/agent-af5646f5c32d0c461` (hidden tag `[.probe]`, reads private state through
`#define private public`, not registered in `tests/CMakeLists.txt`). It is scratch and is not merged.

## Next

The owner checks the game. The game has no save from the UI yet, so if builders still wait for stone beside idle
serfs, the owner notes the map, the match seed the game prints at start (`--seed`), where the road plans were and a
screenshot; the next session rebuilds that situation in the probe. Then G2 closes.

## State

- `main` is pushed, and every session branch is merged.
- Not reviewed: `c45fb84..main`, about 16,400 added lines in `src` (the session 78 note's "about 450" was wrong).
- Stale agent worktrees under `.claude/worktrees/` are still registered, now about 20.
