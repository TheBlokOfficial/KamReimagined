# 2026-11-08: session 71, G2 implementation 6 (G2-9d to G2-9f)

## Scope

- In scope: G2-9d, G2-9e, G2-9f (with its Remake research), closing G2-9.
- Out of scope: G2-10 onwards; the session stopped at the main-context notice point after G2-9f.

## Done

- **G2-9d** (`7c973dd`, `07ff3a7`): site tier in `build_assign.cpp` between house plans and roads. A Wood/Stone site
  with a ware of its phase or a started band (S17) gives `maxBuilders - assigned` job entries, costed to the house
  position plus +500 per builder already on it, read live from a per-pass count (later builders in the same pass see
  earlier ones, as in Remake), reachability by the area of the tile below the entrance. An ownerless Fenced site (no
  Dig or WalkOut task names it) is one job, resumed in `Dig` at the first footprint tile in dig order not yet Digged
  (`firstUndugStep`); `assignBuilder(unit, site)` has that Fenced branch. The early return also runs while any house
  is not Done. A builder standing on a tile with no walk area (a digger that gave up on its own Digged tile) takes the
  area of its first walkable 8-neighbour. `kProgressPerWare` moved to `src/sim/src/build_progress.hpp`. Tests: cap,
  +500 spread, dry site skipped until a delivery, orphan Fenced resume, plan to Done by the pass alone with the same
  hash for the same seed. The `Supply` helper now waits for Wood and kills the digger; `hire()` adds a builder.
- **G2-9e** (`04c40b0`): `damageHouse` limits a Wood/Stone site's damage to its `progress` and destroys it there
  (progress 0 dies to any damage); Fenced stays 0, Done unchanged.
- **G2-9f** (`e204130`): research section 2.17 in `docs/research/kam-remake/economy-construction-house.md`. A destroyed
  Stone site or Done house puts Dig3 on every footprint tile (the entrance road too) and a rubble object
  `68 + random(6)` on each tile whose 2×2 block with its left and upper neighbours is all footprint, drawn in plan row
  order from `WorkSalt::Rubble = 8` keyed by the house slot and tick. A destroyed Wood site's entrance road laid by its
  dig becomes Dig3 (Remake `KM_Houses.pas:770-777`; G2-9e had set None). Rubble flags from the installed `mapelem.dat`:
  `allBlocked` 0, `diagonalBlocked` 1, `canBeRemoved` 1 for 68-73.
- Quick suite 937/937 after the last merge.

## Decisions

- The +500 per builder counts builders assigned earlier in the same pass (Remake's "updated counts"), not only those
  at pass start.
- An orphan Fenced site's reachability is the walk area of its resume tile (Fenced tiles are walkable).
- S21 corrected in `economy-g2-construction.md` and row 2.16 of the research: a Wood site leaves Dig3 on the entrance
  when its dig laid the road there.
- `destroyHouse` now leaves a ruin for Done houses, superseding the "no ruin" of ADR-0011 pkt 13 / combat.md E14 (the
  doc comment says so; the ADR text is unchanged).

## Open

- Test worlds use all-zero map elements, so no test exercises rubble's real diagonal blocking.
- Whether road and field tasks remove a non-corn object such as rubble (`KM_UnitTaskBuild.pas:278, 530`) is unread;
  matters for G2-11 and G2-12.
- The +500 is also added in the J ≤ W branch, where it changes nothing.
- Session 70's open items still stand (`completeSite` matching builders by `House` address, the falling-tree stump at
  completion, `pushOffDugTile`, `digWalkable` mask per step, the `World` ctor's empty ware table, `house_panel.cpp`
  slot display).

## Next sessions

1. **G2-10** (repair: flag, `SetRepair`, repair jobs in the first tier with +500 and `maxBuilders`, A8 eligibility
   Done, damaged and flag on). Mapping slice first.
2. G2-11 (road building with delivery to the builder), then G2-12 (field and vineyard).
3. Owner check of G1 in game and the review session `c45fb84..main`, when the owner picks them.

## State

- Branch: `main`, pushed.
- Tests: quick suite 937/937.
- Not reviewed: `c45fb84..main`, grown by this session's ~500 added lines in `src` and `tests`.
