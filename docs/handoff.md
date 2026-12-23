# Handover: map generator, craft of the look

Resume phrase: "generator: rzemiosło".

**Start with.** 11.6c. In a blind test on `main` at `639024d2` a judge told all 72 pictures (half hand-made) apart, so the
look is still far off. Report: `screenshots/generator/blind-1/report.md` (kept out of git). Its tells come from one agent
that saw every picture at once and knew some commit titles: have a fresh agent confirm a tell on a few pictures before
fixing it. In order of strength, with the owner's remarks:

1. Coal in a chequerboard: full black tiles, square holes and a stepped rim, where hand-made coal thins out gradually
   into the soil. Its place in the scene comes second.
2. Rivers like canals beside crossings. Only the strip is regular; the river must stay irregular. Rows and columns only,
   never a diagonal (the report's advice of a ragged ford does not hold). The strip is raised along one side; measure which on hand-made maps.
3. Crossings and dirt drawn with a ruler; dirt in parallel ribbons and halos.
4. Flat plains: grass steps are 2/6 (median/p90) against 4/11.
5. Mountain outlines like stamped hexagons, straight as a ruler: they need deep bays and enclosed meadows
   ([recipe](research/kam-remake/mountain-shape.md)); the foot stays straight only where mines go.
6. An even grey collar one tile wide round barren iron mountains. Hand-made ones meet brown earth instead (picture
   0188). Read in `tiles.cpp`, not yet reproduced: `unifyRims` gives the whole unbroken outline of a mountain one ground
   kind that must pair with every hard kind it touches, and grass wins by votes or as the fallback. So one contact with
   stone, coal or water can decide the rim of the whole mountain, and the grass-to-iron transition is drawn as grey
   rubble. The same rubble makes grey threads and dots where iron is one vertex wide. Direction: earth round iron and
   gold, chosen per stretch and not per outline, grass beyond it, and no strips of rock one vertex wide.
7. Stone lying as flat patches, or fused by chance with an iron ridge into a two-coloured mountain. `separateHardTile`
   lets barren ore eat into stone where they touch; keep the player's stone away from a ridge or compose the two.
8. Few reeds, boulders, bushes; tracks that end at the crossing.

**Order.** Coal, then rivers, then stone bridges as the usual crossing, because good maps cross rivers by bridges and
  rarely by bare land; the causeway stays as a rare second form. Then the rest of the list. One fault at a time: fix it,
  photograph the same element beside hand-made ones, let a fresh judge look, and only then take the next.

**How to judge.** Pattern book: `screenshots/inspiration/README.md` and `catalog.csv` (search by tag); `capture.py` there
photographs any map or place in the game. Next blind test: several fresh judges with about 8 pictures each, counting
only what more than one of them sees, on hand-made places without walls, bridges or ruins. The key of the first test,
the measuring scripts and before/after sheets are in `screenshots/generator/`.

**In flight.** `feat/mapgen-sketch` (pushed, `54a52622`): slice 1 of the composition sketch, green on its own, not merged
with `main`; `relief.cpp` will conflict. It waits for the owner to look at `screenshots/generator/sketch.png`;
[ADR-0062](decisions/README.md) is Proposed until then.

**Traps.**

- A script found a start without an iron mine site on 4 of 36 generated maps, while acceptance passed them. Check first
  which of the two is wrong.
- `paveCrossings` must run before `separateKinds`.
- The grid test of the sketch is `[slow]` and only quick in release.
- The editor's page recognises failed conditions by the generator's English strings (`generator_view.cpp`), so a changed
  string in `accept.cpp` loses its translation.
- `generate` always returns a map, so the editor's text for "nothing loaded" is untested in the game.
- A layer stroke that leaves the flat map unchanged is dropped; the layers panel (11.5c) must widen this, or painting
  under a covering layer does nothing.

**Open decisions** (owner). The sketch's direction and the four questions at the end of
[its design](design/generator-sketch.md), each with a recommendation. More overlays for the overlays panel, when the
owner remembers them.
