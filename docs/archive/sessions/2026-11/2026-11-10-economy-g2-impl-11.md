# 2026-11-10: session 76, G2 implementation 11 (G2-18b, G2-19)

## Scope

- In scope: G2-18b (construction render), G2-19 (house panel site page, repair toggle, demolish confirmation).
- Out of scope: G2-14c (waits for a hit-tick measurement in the original).

## Done

- **G2-18b** (`654c1f4`, merged `5c6e5d0`): `SpriteInstance` is 32 bytes with `reveal` (65535 = drawn whole, the old
  path). Below that the fragment shader discards a pixel unless `mask × 65535 > (65535 − reveal) × 255` and never uses
  the mask as team colour. `addHouses` emits every non-Done site that passes the fog filter, with steps from
  `houseBuildSteps` and supplies `wareIn[0|1]`. `collectHouses` draws the wood body, then the stone body, then the
  supply sprites (slots `259 + n − 1`, `266 + n − 1`) at anchor + `buildSupply` move without the sprite pivot. A site
  draws no piles or animations. `houseSpriteReach` covers `woodPic` and the supplies. New
  `data::houseBuildCost(type, houseDat)` is used by `application.cpp`.
- **G2-19a** (`0ef2587`, merged `edd9058`): `HousePanelModel::site` shows label 141 and the wood and stone icons
  (655, 654) with "delivered/cost" for any house whose `buildState != Done`. `game::siteDelivered` implements H2 and
  is tested. The health bar uses `houseHealth`.
- **G2-19b** (`dff8941`, merged `9fade12`): repair button (39/40, hint 155) on finished own houses, stores
  included. The demolish confirmation (143, Destroy 142/144, Cancel 135, existing `Control::wrap`) opens on an erase
  click on an own house or site. Destroy and Cancel reopen the Build tab, in Erase mode when Shift is held. The
  confirmation is `GameInput::m_confirmDemolish`, cleared on selection change or a dead house. `HousePanel::actionOf`
  feeds `PanelUpdate::house`.
- Quick suite: 968/968 on merged `main`.

## Decisions

- Supplies replace the sprite pivot with the houses.dat move, as Remake's corner formula does; same anchor and lift
  as the body.
- `reveal == 65535` is the normal drawing, so the wood body in the stone phase shows whole, mask-0 pixels included.
- `unit_sprites.cpp` reads the cost from `world.houseEconomy()`, which `work_plans.cpp` fills with the same rule as
  `data::houseBuildCost`. `work_plans.cpp` could use the helper too.
- G2-19b resolves its strings in `ui::HousePanel::apply` from `texts`, like the flag hint, instead of in the game
  model.

## Open

- Owner checks in game: reveal and the wood-to-stone flip, supply sprite positions, site page fonts and positions
  (counts centred under the icons), repair button, the confirmation flow, and session 75's open items.
- `kRevealFull` (sprite_renderer.hpp) duplicates `kBuildStepOne` without a link in code.
- A stale worktree `.claude/worktrees/agent-ace40d6ba2829864b` (detached, from an earlier session) is still
  registered.

## In-game check (after the slices)

The owner's first look at G2 in game found bugs. Read-only slices diagnosed them all, and one reproduced the road bug.
The diagnoses with fixes are in [g2-ingame-fixes.md](../../recon/economy-recon/g2-ingame-fixes.md). The fix slices
G2-20 to G2-25 are in the roadmap. Also done:
- Hit ticks were read from Remake's code instead of measured: 11 per hit
  ([economy-construction-hit-ticks.md](../../../research/kam-remake/economy-construction-hit-ticks.md)). The old rows in
  `economy-construction-house.md` are corrected. G2-14c is replaced by G2-23.
- The reproduction scenario `build_road_store_no_road.json` is on branch `fix/sim-road-dig-diag` (`50a49e5`, pushed,
  not merged, `knownBug`). G2-21 builds on it.
- Owner's wording rule: "Remake" for the reference and "original" only for KaM 2000. Subagent reports often say
  "original" for Remake; relay them corrected.

## Next sessions

1. Fix session G2-20 to G2-25. G2-20 and G2-21 together fix the endless road. G2-21 starts with the Remake check
   of TER:4107-4152, and the spec L4 and research RF §4 disagree on it. Merge `fix/sim-road-dig-diag` into the G2-21
   branch. Each sim slice still needs its mapping slice. The diagnosis note gives paths as of `b7fb8b8`.
2. The owner's second in-game look, then close G2.
3. A review session is worth scheduling: the unreviewed scope is large (below).

## State

- Branch: `main` pushed; all session branches merged.
- Not reviewed: `c45fb84..main`, grown by this session's ~470 added lines in `src`.
