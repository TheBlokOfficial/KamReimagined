# Handover: map generator, first step

**Intent.** Remake's generator scatters noise, hills and deposits in one go, with no idea behind the map. Ours composes:
it first decides who sits where, how one walks between them and what separates them, then builds terrain that serves
this plan. It should give a different, natural looking map each time, playable with the dynamic fog, and the player only
steers it. The full direction is in [editor-generator.md, "Generator"](design/editor-generator.md#generator); read that
section whole before planning anything, the queue rows alone do not carry it.

**Goal of the next session.** Something basic that works and can be built on, not the whole vision: a basic layer system
in the editor and a basic generator. Fancy structures come later as components.

**Start with.** 11.1, a short design note for this step only, its review and an ADR; then 11.5 and 11.6. Recommended cut,
thin and visible first:

1. Layers: a generated part below, brush work on top, the flat composite as the played map, a small panel. This also
   settles "layers to terrain" and replacing the map in the open editor (points 1 and 2 of "What the editor's code
   gives and lacks" in the same document).
2. Generator: one button in the editor that runs layout, movement space, barriers (rivers with gaps, ridges), homes with
   deposits, ground and groves, then checks that everybody can live and reach the others. The composition is done
   properly from the start; it is what sets us apart from Remake. No bridges, roads, waterfalls or ruins yet.
3. Then masks per pass and rebuilding the later passes.

**Traps.**

- The owner's words show an intent, not a specification: a river in the middle or a number of bridges was an example. In
  the document, "proposed" marks ideas the owner has not confirmed.
- The older research notes recommend plan templates and rich deposits in contested zones. Both are rejected.
- Statistics of all hand-made maps show the average, which the owner finds plain. Use them for sizes and distances, not
  for beauty.
- Row 11.7 was started and stopped. It does not block 11.1-11.6. The game itself can take the pictures from the installed
  Remake maps, nothing needs importing.

**Open decisions.**

- Brush work survives when an earlier pass is changed (recommended and recorded). The owner first assumed it would be
  lost and has not answered the question.
- One switch per layer, hidden means not played (recommended), or separate switches for view and effect.
- The owner announced more overlays for the overlays panel and has not described them yet: ask.
