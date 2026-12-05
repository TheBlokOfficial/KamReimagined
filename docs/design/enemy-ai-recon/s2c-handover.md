# S2c handover: far-fight release, T2 leash, reservation

Branch `feat/ai-s2c` from `main` at `758ca35`. **No code changed yet**; the first implementer spent its budget
mapping the plumbing. Below are the design it settled on and every call site, so the next slice can edit straight
away. Spec rows: `s2-map.md` section 1 rows "Release of far fights", "T2", section 3 bullets.

## Design (decided)

**Leash value.** `assets_src/ai/tactics.json` = `{"comment": "...", "leashRadius": 8}`. `leashRadius` is tiles
*beyond* the position's own radius (s2-map open decision 1: "position radius + 8"): a responding group is leashed when
`diagLength100(leader, positionTile) > (position.radius + leashRadius) * 100`, or its target's tile is outside that
zone, or the target is not among the known enemies. State this choice in the return.

**Data.** New `src/data/include/kr/data/ai_tactics.hpp` + `src/data/src/ai_tactics.cpp` (add to
`src/data/CMakeLists.txt`), modelled on `minimap_settings.hpp` / `market_ratios.cpp`: `struct AiTactics {
std::uint8_t leashRadius = 0; }`, `AiTacticsResult`, `parseAiTactics(json)` using `json_fields` (`expectObject`,
`checkKeys({"comment","leashRadius"})`, `readIntegerMember`), `readAiTactics(path)`. Loaded in
`content::loadSimData` (`src/content/src/world_assembly.cpp`, next to market_ratios ~`:264`) into a new
`SimData::aiTactics` field (`world_assembly.hpp:41-59`, comment: AI-only, not for the world). Add
`dataDir / "ai" / "tactics.json"` to `rulesFiles` in `src/content/src/save_file.cpp:29-47` (AI behaviour is replayed,
so the fingerprint must cover it) and `ai/tactics.json` to the copy list in `src/app/CMakeLists.txt:8-11`.

**Passing it.** `ClassicController(data::AiSetup, data::AiTactics)`. `makeController(kind, setupVersion, setup)`
gains `const data::AiTactics&`; add `ai::ControllerFactory classicControllerFactory(data::AiTactics)` wrapping it
(`ControllerFactory` is in `src/ai/include/kr/ai/controller.hpp:39`). `content::makeControllers(setups, tactics)`
(`src/content/src/controller_set.cpp:28`, header `:24`). Call sites to update:
`src/game/src/shell.cpp:697` (`m_assets.sim.aiTactics`) and `:772` (factory),
`tests/content/scenario_files_test.cpp:82, 88` (`scenarioData()->sim.aiTactics`),
`tests/content/match_assembly_test.cpp:152, 176`, `tests/content/controller_save_test.cpp:75-81`,
`tests/ai/classic_controller_test.cpp:20, 25, 31-32`.

**State.** `std::vector<bool> m_responding` parallel to `m_positionGroups`, `kStateVersion` 3: after the id pairs,
one `u8` (0/1) per position; `restoreState` keeps `version != kStateVersion` -> false (version 2 is refused like any
other, which `restoreController` already handles by dropping the controller), size check becomes
`count * (kIdBytes + 1)`, a byte other than 0/1 or a responding empty position is refused.

**Logic** (`src/ai/src/classic_controller.cpp`):

- `update`: `std::vector<Id> ordered; const bool responded = respondToAttacks(view, sink, ordered);`
  `const bool cycle = isClassicCycleTick(...)`; `if (responded || cycle) leashResponders(view, sink, ordered);`
  `if (cycle) fillDefencePositions(...)`. `respondToAttacks` returns whether there were attacks and exposes its
  `ordered` list; its `order` lambda sets `m_responding[i] = true` when the group holds position `i` (victim's group
  too).
- `leashResponders`: for each responding position, skip groups in `ordered` (their attack is queued, not applied);
  holder gone -> leave for the fill pass. Attacking (`order == AttackUnit/AttackHouse` or `groupInFight`) inside the
  leash with the target inside -> nothing. Otherwise, unless `order == WalkTo && orderTile == positionTile`, issue
  `walkToPosition` (resent every pass until accepted: the AI gate refuses melee groups in a fight). Not attacking,
  not in a fight and `isWithinDefenceRadius(position, leader)` -> `m_responding[i] = false` (back to Holding).
  Collect known enemy tiles (`view.forEachKnownEnemyUnit`) only when a responder exists.
- `fillDefencePositions`: holder loop skips responding positions (leash owns their walk) and releases a
  non-responding holder that is in a fight (`view.groupInFight`) or has an AttackUnit/AttackHouse order with the
  leader outside the radius (`holder = {}`; add an `attacking` flag to `OwnGroup`); a dead holder also clears
  `m_responding`. Re-sort `:202-206` skips a responding `later` (continue searching). Idle fill `:230` does not
  accept a responding position.

## Tests still to write

- `tests/ai/classic_controller_test.cpp`: hand-built version-3 state bytes with one responding position restore and
  save back byte-equal; a version-2 state is refused.
- Scenarios (`tests/data/scenarios/`, model `ai_attack_holder_within_radius_answers.json`, measure ticks):
  `ai_leash_returns_to_same_position.json` (holder lured past radius + 8 by a retreating attacker, later `inside` its
  own position box) and `ai_responding_position_stays_reserved.json` (second idle same-type group never `inside`
  the responding position's box `during` the chase).
