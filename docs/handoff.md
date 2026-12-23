# Handover: close of phase 10

**In flight.** The audit of `35831e00..2672b98a` is done; reports are in `docs/recon/phase10-audit-recon/`. Merged to
local `main`, not pushed: `fix/phase10-host-tools` and `fix/phase10-editor-screen`. The full quick suite has not run on
the merged `main`, and a push needs it. On `2672b98a` the `[all-maps]` tests passed; the full run with the slow tests
was still going, its log is `.claude/slots/slot1/build/full.log`.

Not started, in this order:

1. `mapdoc`, `content`, `sim`, `map_stats` (`generator-base.md`): F1 (major: ore painted on an imported mountain keeps
   rock under it), F2, F3, F4, F5, F9; and the two resize findings of `map-format.md` (minor 1 and 2).
2. `content` (`map-import.md`): major 1 (a huge `SET_MAX_PLAYER` exhausts memory in the map scan), minor 2;
   `map-format.md` minor 3 and 4 and the missing `.krmap` fixture; the road half of B-107 (`documents.md`, section 1).
   Minor 3 and 4 tighten validation, so `[all-maps]` runs again after them.
3. Lobby (`lobby-map-settings.md`): bugs G1, G2, G3.
4. Documents (`documents.md`): backlog verdicts, removable recon directories and reviews, wrong statements, the
   CHANGELOG block; "For the generator's design" of `generator-base.md` goes to `design/editor-generator.md`. B-109 now
   covers only the match, a test match started from the editor included, where unsaved editor changes are lost.
5. Full check, audit marker, version 0.5.0 and tag.

**Traps.** `sim-save-net.md` calls the `HandLeft` resume test missing; it exists in `tests/game/match_pacer_test.cpp`.
A map's teams, colours and places edited in place reach the lobby only after a rescan; no backlog item yet.

**Open decisions.** Lobby, details in `lobby-map-settings.md`: D1, an untouched "-" team turns a team map into free for
all (recommended: show the map's teams); D2, an untouched colour stays random and D3, an untouched place stays random
(both recommended). B-110, which terrain kinds the editor offers, because the generator's kind set depends on it.

**Start with.** Point 1.
