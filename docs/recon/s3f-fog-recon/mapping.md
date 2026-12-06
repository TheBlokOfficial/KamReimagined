# S3f mapping: knowledge flag in `FogState` for the AI (TSK and TPR)

Size (read/write, lines): **~650 / ~85** production plus test lines (below). One slice, one subsystem pair (`sim` fog,
`content` import), no split. Agent: `opus` (a save slice, contract Workflow).

## 1. Origin and spec

- `docs/status.md:55`: S3f, "Flaga wiedzy w `FogState` dla AI na TSK i TPR", ~50; follows D2 (`status.md:54`).
- Origin: design review `docs/design/reviews/0030-ai-as-player-review.md:17-37`. F1: `exploreAll` is shared with allies
  (`fog.cpp` `exploredPlanes`) and in dynamic fog does not make houses known; fix = "a per-hand knowledge flag in
  `FogState` (a saved, hashed bitmask, not propagated to receivers, set by import on TSK/TPR AI hands) that `knowsHouse`,
  the new `knowsUnit` and the visibility test of `orderGroupAttackUnit` honour; leave `isVisible` used by combat
  detection untouched". F2: move it before S3, because 194 of 265 campaign attacks target houses.
- ADR-0030 `docs/decisions/0030-enemy-ai.md:85-89` (spec, verbatim):
  > `PlayerView`'s `knowsHouse` and `knowsUnit` are the same queries the fog order rules use. Remake's `ignoreFog`
  > becomes a per-hand knowledge flag in `FogState`: a saved and hashed bitmask, not shared with allies or other
  > receivers, set by the import on TSK and TPR AI hands. `knowsHouse`, `knowsUnit` and the visibility test of the
  > attack-unit order honour it, so campaign house attacks stay house attacks; `isVisible` used by combat detection does
  > not, so the hand's units gain no sight. No new command.
  Rejected alternative `ignoreFog` as `exploreAll`: `0030-enemy-ai.md:149-150`.
- ADR-0029 `docs/decisions/0029-fog-of-war.md:47,61`: mission-source orders bypass the gates already
  (`group_order.cpp:259,347`); the AI is bound by the same queries "with a mission flag to ignore fog; wired in the AI ADR".
- Design: `docs/design/enemy-ai.md:168-170` (ignore-fog flag: mission data, on for imported TSK and TPR, off elsewhere),
  `:172-183` (one knowledge query; both true for a hand with `ignoreFog`; "The fog note's order table gains this
  exception"), `:277-278` (open: global or per mission; recommendation global, on). `docs/design/fog-of-war.md:168-169`
  (same sentence; needs the amendment promised at ADR-0030:122). Deviations #10/#12 (`docs/design/deviations.md:7-10`)
  need no new row: the flag is inside #10's "AI as player" and #12's classic/dynamic; Polish text unchanged.
- Sessions: `docs/sessions/2026-12-05-ai-s2-events-e5a.md:25-27` "then S3f and S3 (mapping first)". `2026-12-06-docs-cleanup.md`
  does not mention S3f.

## 2. Remake r16397 observable rule (reference read only)

| Finding | Tag | Source |
|---|---|---|
| The AI code has no fog or visibility check: target search iterates all enemy houses and units globally, including unfinished houses and units never seen | Observable (AI attacks anything) | `docs/research/kam-remake/ai-army-behaviour.md:114-120`; `D:\Projekty\kam_remake_ref\src\hands\KM_HandsCollection.pas:523-567` (`GetClosestUnit/GetClosestHouse`, no fog test), `src\ai\KM_AIGeneral.pas:693-695` |
| There is no `IgnoreFog` setting in Remake at all (grep over `src\` for `ignore.?fog`: no hit; `src\ai` has no fog symbol). "ignoreFog" is our name for "the AI never consults fog". It holds for every AI hand of every mission, not per mission | Observable | greps above; `fog-of-war-model.md:62,85` |
| An AI hand still has and updates its own fog array like any hand | Internal | `KM_Hand.pas:402,2113`; `fog-of-war-model.md:62` |
| Units of an AI hand still obey fog in their own enemy search: `UnitsHitTestWithinRad` skips tiles not revealed for the searching unit's hand, AI warriors included. So combat detection is not exempt (matches ADR "isVisible ... does not honour") | Observable | `KM_Terrain.pas:2046-2049`; `fog-of-war-model.md:62,72` |
| AI house placement ignores fog (`IsComputer or ...`): town building only, S12, out of scope of S3f | Observable (AI only) | `KM_Hand.pas:1096-1100` |
| Script orders are not fog-gated (already `OrderSource::Mission`) | Observable | `fog-of-war-model.md`; `fog-of-war.md:88-89` |
| Changelog after r16397 touching fog: none | - | `fog-of-war-model.md:1` |

Answer to enemy-ai.md:277 (global vs per mission): Remake gives it: every AI hand, every mission. So the flag is set for
every hand that the import makes an AI hand (`OriginalMap::aiSetups[hand]` present), TSK and TPR alike.

## 3. Current code (excerpts)

- `src/sim/include/kr/sim/fog.hpp:165-175`: `knowsHouse(hand, id, house, houseTypes)` ("True for a hand >= kMaxPlayers");
  `knowsUnit(hand, unit) { return !isDeadOrDying(unit) && isVisible(hand, unit.next); }`. Members `:259-279`
  (`m_mode`, `m_explored`, sources, `m_seenHouses` ... `m_feeders`).
- `src/sim/src/fog.cpp:156-173` `knowsHouse` (`hand >= kMaxPlayers || receivesFrom(hand, house.owner)` -> true; lit view
  vertex; `seenHouses`). `fog.cpp:85-105` `start(mode)` clears all. `fog.cpp:810-839` `visit`: `ar.marker("fog")`,
  `m_mode`, explored planes, sources, seen houses/tiles/vertices (SchemaArchive, Save, Load, Hash instantiations
  `:841-844`).
- Callers, all through the two queries (so no change there): `src/sim/src/group_order.cpp:254-259`
  (`source != OrderSource::Mission && !m_fog.knowsUnit(...)`), `:345-348` (`knowsHouse`), `src/sim/src/player_view.cpp:23-32`
  (`PlayerView::knowsUnit/knowsHouse`), `:67-74,123-130` (`forEachKnownEnemyUnit/House`), `:109-121`
  (`forEachAttackOnOwn` hides the attacker id unless `knowsUnit`). Not changed: `isExplored/isVisible`
  (`PlayerView::isExplored/isVisible`, `player_view.cpp:15-21`), combat detection (`combat_detect.cpp:123-124`,
  `combat_fight.cpp:187` per review F1).
- `src/sim/include/kr/sim/world.hpp:144-153`: `startFog(mode)`, `exploreFog`, `exploreFogAll`, `fog()`;
  `world.cpp:850-853` `startFog` calls `m_fog.start(mode)`. `world_save.cpp:456-459` loads `FogState` (built for the
  terrain size first) via `FogState::visit`.
- `src/content/src/world_assembly.cpp:476-482` sets `HandController::Ai` for each `map.aiSetups[hand]`; `:496-505`
  `startFog` then `!CLEAR_UP`. `src/content/src/match_assembly.cpp:100-105` `--hand` on an AI hand resets
  `aiSetups[hand]` before `buildWorld`, so a human-played AI hand correctly gets no flag.
- `src/content/src/scenario_build.cpp:354-380` `applyAiSetups` copies `player.ai` into `map.aiSetups`
  (so scenarios with an `ai` block get the flag with no new key: they are AI hands, as in Remake). The key list in
  `scenario_parse_world.cpp:135` stays.
- Version: `src/sim/include/kr/sim/world_save.hpp:20` `kWorldSaveVersion = 88` (B-039a, `tests/sim/world_save_test.cpp:380`
  row 88). So S3f takes **89**. Rule `docs/architecture/saves.md:37-57`: bump and append a row to `kSaveVersions`
  (`world_save_test.cpp:275-380`), never edit old rows; the layout test `:1425-1427` gives the new fingerprint.
  Container version (`kSaveContainerVersion`) unchanged: the flag lives in the world blob.
  `docs/recon/b039-hungry-recon/mapping.md:125-127` anticipated the order (B-039a took 88).

## 4. Design

`FogState` gains `std::uint32_t m_knowsAll` (bit per hand, one `uint32` like `m_feeders`): `void setKnowsAll(hand, bool)`
(ignored for hand >= kMaxPlayers), `bool knowsAll(hand)`. `start()` clears it (a restart is a clean state);
`World::setFogKnowsAll(hand, bool)` forwards, like `exploreFog`. Not touched by `update`, `rebuildViewers`, the sharing
masks or `explore*`, so allies and receivers never see it. `knowsHouse`: `hand >= kMaxPlayers || knowsAll(hand) ||
receivesFrom(...)` first; `knowsUnit`: `!isDeadOrDying(unit) && (knowsAll(hand) || isVisible(hand, unit.next))`. Dead
units stay unknown (the attack order rejects them anyway). Everything else (`PlayerView::forEachKnown*`,
`forEachAttackOnOwn`, group-order gates, S3's target pick) inherits it. No `PlayerView` change except a doc line; no
new command. `isVisible`, `isExplored`, `seenHouses`, memories, the player view of terrain: unchanged (a flagged hand
still sees nothing through them; terrain knowledge for AI placement is S12's concern).

Save: `FogState::visit` writes `ar.value(self.m_knowsAll)` right after `m_mode` (so hashed too), with
`ar.check((self.m_knowsAll >> kMaxPlayers) == 0)` (kMaxPlayers bits; check the constant's width). `kWorldSaveVersion`
88 -> 89, new `SaveVersion{89, <fingerprint>}` row ("FogState knowsAll, S3f"). On load the flag is restored from the
blob; the controller state is untouched (ADR-0030:71-77 keeps AI state outside the world).

Import: in `buildWorld`, after `world.startFog(fog)` (because `start` clears), `for hand: if (map.aiSetups[hand])
world.setFogKnowsAll(hand, true)`. This is "TSK and TPR AI hands" now, since only imports and scenario `ai` blocks
create AI hands. A future skirmish AI would not be set (ADR: off elsewhere).

## 5. Tests (critical only, CLAUDE.md)

- Save: new row in `kSaveVersions` (mandatory, the layout test fails otherwise); a round-trip of `m_knowsAll`
  (save/load/hash equal) in `tests/sim/world_save_test.cpp` or fog test, one case.
- Observable behaviour by scenario (ADR-0017): an AI hand with an `ai` block orders `attackHouse` on an enemy house in
  unexplored dynamic fog and it is accepted, while the same order from a non-AI hand is refused. If the scenario
  vocabulary lacks an `OrderSource::Ai` command order, use `PlayerView::knowsHouse` expectation or one small C++ case;
  the implementer checks `tests/data/scenarios` vocabulary first (not measured here).
- Not tested: constants, accessors.

## 6. Size, line by line (write)

| File | Lines |
|---|---|
| `fog.hpp` members, setter, getter, `knowsUnit` | ~14 |
| `fog.cpp` `start`, `knowsHouse`, `visit` | ~8 |
| `world.hpp` `setFogKnowsAll` | ~4 |
| `world_save.hpp` version | 1 |
| `world_assembly.cpp` import loop | ~6 |
| tests (row + fingerprint, round trip, one scenario) | ~50 |
| docs: `fog-of-war.md:168-169` and ADR-0030 pointer already says it; `saves.md`/`sim.md` version mention if D2 lists 88 | ~6 (doc-writer) |

Read: the files above, ~650 lines (fog.hpp 280, fog.cpp ranges ~150, world_assembly 50, tests 100, scenario vocabulary).

## 7. Owner questions

None blocking: Remake answers global (all AI hands). Open only if wanted: should a human-played AI hand (`--hand`) keep
the flag? Recommendation: no (code already resets `aiSetups`).

## 8. Discrepancies

- The brief and ADR name `PlayerView` as `ai`-module; it is in `sim` (`src/sim/include/kr/sim/player_view.hpp:23`).
- The flag is not in `data::AiSetup` (`ai_setup.hpp:36-43`) though `enemy-ai.md:134,252` lists `ignoreFog` among settings
  and a scenario key `ignoreFog`; the design here derives it from "is an AI hand" so no `kAiSetupVersion` bump. If a
  scenario must switch it off for a test, add the key later.
- Remake has no `IgnoreFog` setting; the AI simply never reads fog (observable result equal).
- `enemy-ai.md:175` says "With ignoreFog all are known" for terrain as well; ADR-0030:88 and this design exclude
  the terrain view (Remake only exempts AI house placement, `KM_Hand.pas:1096`, S12).
- D2 text (`status.md:54`) quotes 87; code and B-039a are at 88, S3f makes 89.
