# Session 178 handover: classic minimap, F2, F4, M1a, scenario kill, group movement designed

**Owner's plan for the next sessions.** Finish group movement (M1b2, M1b3, MV1, MV2, then measure), fix the bugs the
owner reports from the in-game check list below, then start phase 7 (match loop) per
[ADR-0034](decisions/0034-roadmap-to-1-0.md). The owner also named multiplayer, map editor, generator and campaign as
candidate next topics; the recommendation was to keep the roadmap order (phase 7 first), not yet confirmed.

**Traps.**
- Camera: only the classic minimap exists ([ADR-0039](decisions/0039-classic-minimap-only.md)); the camera area is
  the whole map, view edges are blocked at it and never pushed. A stale `minimapClassic` settings key is ignored; a
  `margin` key in `minimap.json` is rejected.
- Group movement follows [ADR-0040](decisions/0040-group-movement-slot-claim-and-lanes.md), revised after its
  [review](recon/group-movement-recon/adr0040-review.md): start stagger only on taking a group order, stateless (from
  unit id and tick); lane parameters in `movement.json`; slot claim ordered by projection on the travel axis; lanes
  must not leak into logistics route lengths.
- M1b baselines pin ceilings only, as plain scenarios (not `knownBug`); MV1 and MV2 briefs must say "re-run the
  metrics dump and tighten the ceilings". The dump is a hidden test outside ctest (command in
  [tools/README.md](../tools/README.md)).
- `kill_diagonal_exit_step0.json` pins the F4 vertex leak, but without the fix it fails as a snapshot load error, not
  on a named expectation.

**Open decisions.**
- P7 (b): imported editor terrain types disagree with the tiles on 36 % of tiles across all 414 r16397 maps.
  Recommendation: take the types from the tiles at import (ADR-0004); queue it on a yes.
- Start camera centres on the middle of the `!CENTER_SCREEN` tile (+0.5, `src/game/src/shell.cpp`); Remake's point is
  1-based. C1c, which was to check it, was dropped with the dynamic view; recommendation: a small check slice.
- Remake's builder tower-range rule in `GetOutOfTheWay` is still absent (M1a left it out); owner decides.
- Goal swap between groupmates: deferred, only if M1b shows shoving after MV1 (ADR-0040).
- M1a small gap: a house destroyed while a unit steps out ends the doorway wait for the rest of that step (Remake
  keeps waiting). Accepted as negligible unless the owner objects.
- Package build (`tools/package.ps1`) is not reachable through `tools/check.ps1`; the owner reruns it and sends the log
  if it fails.

**Not checked in game yet** (owner): everything listed in session 176 (P0–P10c, B-063, B-064, B-075, P6 speech, F1,
C1d, F5–F8, render flip, drop-down, start camera, tile outline; `docs/recon/fullscreen-recon/` stays until checked),
F3, C4a/C4b, the zoom-out fix, plus this session: C5 (minimap shows the whole map, camera reaches all edges, no
"Classic minimap" checkbox), F2 (units fade at the grey-fog edge with bubble, flag and shot; houses and trees stay
grey), F4 (a soldier killed mid-step lies where hit), M1a (walkers wait at a house door while a worker steps in or out).
Unaudited scope: everything from `35e12fc3` to `main`.

Resume phrase: `ruch oddziałów`
