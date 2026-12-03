# Session 144: phase 5, fog objects, house sight and alliance sharing

**Done.**
- Map object fog shading went through several looks; the final one is on main (`04acce1`, merge `d228763`). Each map
  object (tree, stone, mushroom...) takes ONE fog shade for the whole sprite, read exactly at its foot vertex (the
  tile's top-left corner; a vertex's value is the maximum over its four tiles). Explored but not visible is grey; an
  object with an unexplored foot vertex is not drawn. The earlier per-pixel variants (`ed7491e`, `f7d0ff8`) were
  rejected by the owner and replaced. Map: [objects-map](../design/fog-recon/objects-map.md).
- House sight radius 6 for every house type, still only while an own unit is inside (`576f733`). The root `sight` in
  `assets_src/houses/houses.json` overrides `houses.dat`; the sight in `market.json` applies only if the root value is
  removed. Map: [house-sight-map](../design/fog-recon/house-sight-map.md).
- Per-hand fog with directed alliance sharing (`7eab820`): hand Y gets X's reveals iff alliance(X, Y) is `Ally`, with no
  transitivity. Explored state is kept per hand, so it stays after an alliance breaks. Save version 82. `shareExplored`
  for alliances made mid-match is not implemented (comment in `src/sim/src/fog.cpp`). Map:
  [alliance-map](../design/fog-recon/alliance-map.md).
- [Deviations #12](../design/deviations.md#d12) updated; new proposal #65 (day and night cycle), only discussed.

**Decisions (owner).**
- House radius 6. No sight memory after a unit leaves, since it would confuse the player.
- The fog reveal and hide transition belongs to ADR-0029 slice S8 (animation variants).
- Object look as in Done.

**Next (in this order).**
1. Map objects, owner's final rule (tree or ground-level comes from object data, not code):
   - Ground-level objects (stones, bushes, mushrooms, twigs, etc.) count as terrain: every pixel takes the fog of the
     ground under it, grey and black with the gradient, exactly like terrain. The per-pixel path of `ed7491e`
     (vGround/lift and the shared `fogAtPoint`) did this.
   - Trees are drawn only if their foot vertex is explored (any of its 4 tiles explored). Grey: the whole tree takes
     one shade from the foot vertex (visible = full colour, else grey), as on main now. Black: a tree on a TOP corner
     of an unexplored tile (black in front of it, below on screen) is drawn under the fog, per pixel like terrain, so
     the crown sticks out from under the black; a tree on a BOTTOM corner of an unexplored tile (black behind it,
     above on screen) is drawn over the fog, not covered by black.
2. House sight rule (accepted by the owner): a house sees (radius 6) only while its ASSIGNED WORKER is inside. Houses
   without a worker (school, storehouse, inn, barracks, town hall) never see. Serfs and builders entering change
   nothing. Every unit still sees its own radius from the entrance. A future watchtower's recruit counts as its worker.
   This is a small change of the occupancy condition in `src/sim/src/fog.cpp`.
3. Then fog S4-S5 per the [roadmap](../roadmap.md). The events mapping and E1-E3 can run in parallel.

**Docs to fix (next session).** `docs/design/fog-of-war.md` "Render" paragraph and deviations #12 still describe
per-pixel object shading from earlier today; ADR-0029 lines ~20-26, 64-65 and 91-92 still describe fog groups and
cliques, and mention `seenHouses`/`seenTiles`, which `FogState` does not have;
`docs/architecture/game-map.md:33` and `docs/architecture/sim.md:84` mention groups. Update them to the per-hand model
and the final object rule.

**Known gaps.**
- The slow campaign fog test runs ~76 s.
- Unaudited scope since `627dc3c`: fog S1-S3, S2b-S2c, house sight, per-hand fog, object shading.
