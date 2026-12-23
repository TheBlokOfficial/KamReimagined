# Handover: map generator, relief first

Resume phrase: "generator: relief".

**Intent.** The generator composes a map from a plan; it is not a table of cases. The owner rejected questions and rules
of the kind "how many crossings in 4v4": only the conditions of play are hard, everything else is measured on the
finished plan or follows from the terrain ([design](design/map-generator.md)). Settle look by contact sheets and
pictures from the game, not by asking the owner for numbers.

**Start with.** 11.6c, the owner's first remark on the prototype: the terrain is too flat. Give the base real relief
(soft rises, valleys along rivers, slopes at the foot of ridges), flat only where towns stand, without breaking the
conditions of play. The relief pass exists but is weak. Then show the owner a sheet and pictures from the editor.

**Known weaknesses of the look**, in the order they show on a sheet: gold and iron massifs are domes on a straight foot;
crowded maps are an even scatter of deposits with the barriers lost between them; rivers break into short pieces, because
the material is chosen per border and chains stop at the first dead end; large 1v1 maps have an empty middle; water is
1-6 % against 7.

**Traps.**

- The recon's width of a diagonal barrier is wrong for rock; the design's "Width" item holds.
- `generate` always returns a map unless the settings are out of range, so the design's "no plan passes, nothing is
  loaded" does not happen until the measures of slice 4 exist; the editor's text for it is untested in the game.
- The editor's page recognises failed conditions by the generator's English strings (`generator_view.cpp`), so a changed
  string in `accept.cpp` loses its translation.
- A layer stroke that leaves the flat map unchanged is dropped. The layers panel (11.5c) must widen this, or painting
  under a covering layer does nothing.
- The slow test of the generator does not cover the extremes of the character ranges.

**Open.** The owner will describe more overlays for the overlays panel when they remember them.
