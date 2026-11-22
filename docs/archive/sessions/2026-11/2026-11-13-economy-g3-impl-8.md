# 2026-11-13: session 90, G3 implementation 8 (#12 beasts, #13 beast render, #14 exhaustion)

## Done

- **#12b beasts** (`feat/sim-beasts`, merge `5f2097d`, also merges `feat/data-beast-houses` and
  `feat/scenario-beast-ages`): `House::beastAge` (five u8, each ≤ 3), save 48, `WorkSalt::Beast = 9`. At the end of
  the in-house cycle one draw `below(5)` ages a slot, the highest slot past 3 is released and reset, and only a release
  makes the product (`ageBeasts` in `house_work.cpp`). Load rejects ages on a house without `beasts`;
  `World::setBeastAges` serves scenarios. Scenarios `swine_farm_release` (product at 284), `stables_release` (168,
  both including the walk in), `swine_farm_young`, `swine_farm_full_skin`.
- **#13 beast render** (`feat/render-beasts`, merge `4658f54`): `HouseDrawItem::beastAge`; swine farm and stables draw
  their non-Work actions, then each slot with age > 0 from `houseDat.beasts` at stage `min(age,3)`, frame
  `tick % count`, no team colour, then Work1..5 (the breeder on top), as in Remake's source. Other houses keep the
  single pass. ADR-0019 point 14 and spec B3 were corrected to this order (`3f3e293`).
- **#14a exhaustion** (`feat/sim-exhaustion`, merge `a5e99a8`): `HouseExhaustion` reason enum replaces the bool, save
  49, `HouseExhausted::reason`, `World::setExhaustion` (event once per set; a non-None reason is not replaced until
  cleared). Quarry and fisher count busy stands in the same pass: only no free and no busy target sets the reason, and
  a busy-only result clears it (as Remake). Fisher "too far" is a straight-line `diagLength100` test for fish water
  within 14 of the tile below the entrance. The scenario `exhausted` condition is now a reason name. Scenarios
  `quarry_exhausted` (26), `coal_mine_exhausted` (15), `fisher_cannot_catch` (30), `fisher_too_far` (30).
- **#14b panel label** (`feat/ui-exhausted-label`, merge `626f644`): `HousePanelModel::exhaustedText`, a wrapped grey
  label below the last line; text ids 178 (no trees), 174 (stone), 175–177 (coal, iron, gold), 355 (too far), 356
  (cannot catch), equal to Remake's TX values.

## Next

G3 is closed and its slice table removed from the roadmap. The owner opened G4 (people: school, hunger, inn,
thoughts) for the next sessions: research E19–E21 first, then the design note and an ADR with its slice list.

## Open

- Owner checks in game: the list in the roadmap, now with beasts and the exhaustion label.
- The label box is 60 px high and ignores the Costs block; no exhaustible house has order rows today.
- Remake's woodcutter plant-mode message (text 1022) has no counterpart, since our woodcutter has no modes (product
  directions).
- Many `.claude/worktrees/agent-*` checkouts remain.

## State

`main` pushed at `626f644` plus the end-of-session docs commit. Quick suite 1019/1019 on the combined change. Not
reviewed: `c45fb84..main`, about 19,600 added lines in `src`.
