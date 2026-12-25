# S3 handover: playable new generator

Done: points 2 (ore), 3 (bridge ends), water test seed, pencil digests. Point 1: nothing to repair after the merge.

Not done:
- Test "Bridges of both directions...": only `longBridges > 0` fails. No deck of 14 tiles or more turned up in its
  seeds 1-40 (4 players, 2 teams). Long decks need water over 11 vertices (`kSpan` in crossings.cpp); find out
  whether the pencil plan's rivers ever get that wide.
- Test "Fords and the narrowest bridges...": only `narrowFords > 0` fails (seed 18 at 8 players, then 1-12 at 4).
  A two-tile ford needs water of at most 4 vertices where three tiles do not fit; search not yet done.
  Seeds 1-3 at 4 players report no crossings at all in the mapgen tool.
- Time (release, one map): 8 players still over 3 s on some seeds. About 3/4 of the planner's time is
  `layQuarters` (pencil_quarters.cpp): 15 of 20 s over 20 plans of 8 players; most retries fail
  "stage 10: not enough room for a town", then "stage 9: no ground for coal". Re-measure after the mine change.
- Points 4 (above), 5 (square river and lake ends: 2 players seed 4; 4 players seeds 1, 2), 6 (page offers sizes
  the plan refuses, e.g. 128 from 5 players), 7 (unused numbers and declarations).
- `[slow]` acceptance case and the editor layout test not run. Pictures not looked at.