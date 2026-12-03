# S4 gates: code map

Pinned to `main` after `fabc16c` (HEAD ref `refs/heads/main`; the working tree has an uncommitted edit of `docs/decisions/0029-fog-of-war.md`, read as is). Fog is per hand with directed `Ally` sharing (no groups), so S4 reads "group" in the older note as "hand".

## Spec rows for S4

- `docs/decisions/0029-fog-of-war.md:83`: "S4 | Gates: `fullyRevealed` replaced, enemy search, ranged check, `!CLEAR_UP`, initial revealers, mode in setup and save | `sim`, `content`, `game` | ~200".
- ADR:17-18 (Modes): "`dynamic` (default) and `classic` (Remake's static fog), a match setting stored in the save. Campaign missions default to `classic`; a scenario file without a `fog` header is `classic`."
- ADR:44-46 (Queries and gates): "`isExplored(hand, tile)` and `isVisible(hand, tile)` read the hand's own state and replace the `fullyRevealed` stub; enemy search, the ranged check, attack on a known house and world sounds use them. The computer player is bound by the same queries, with a mission flag to ignore fog; it is wired in the AI ADR."
- ADR:48-50 (Save): "`explored`, the source table, the memories and the initial revealers are saved and hashed. ... World save version 82."
- ADR:65-66 (Start order): "Before tick 1: initial stamps, `!CLEAR_UP`, then the mission's start actions (cover and reveal). In dynamic mode a cover ends with `explored = (viewers > 0)`, so visible always implies explored."
- ADR:62-64: sharing is the directed `Ally` relation alone; scripted exclusion open (TODO).
- `docs/design/fog-of-war.md:11-14`: modes; "Campaign missions default to `classic`; skirmish, procedural maps and multiplayer to `dynamic`; a scenario file without a `fog` header is `classic` ... The mode is part of the match setup, chosen in the match setup menu, and of the save".
- fog-of-war.md:42-46: "`!CLEAR_UP x y r` explores a disc around `(x+1,y+1)` at the start; `x = 255` explores the whole map ... The discs are also kept per fog group as initial revealers: the first storehouse plan may be placed inside them even on a tile that is not visible (Remake `CheckTileInitialRevelation`, `dist² < r²`). The slice that implements this exception checks the campaign missions whether any needs it, and drops the exception if none does."
- fog-of-war.md:150-155: "They replace the `fullyRevealed` stub ... Simulation rules that use fog, as in Remake: enemy search (`UnitsHitTestWithinRad`) and the ranged opponent check use `isVisible` of the searching unit's hand. ... Making the stub real may change existing combat and sound scenarios (archers beyond sight stop shooting): each difference is examined as a finding and never rewritten to pass."
- fog-of-war.md:157-158: AI bound by the same queries; mission flag to ignore, wired in the AI ADR.
- fog-of-war.md:141-143: save and hash include initial revealers; `viewers` rebuilt on load.
- fog-of-war.md:190: S4 row adds "existing scenario differences examined".

## Code to change

**`fullyRevealed` definition.** S4 removes it (or turns it into a thin wrapper over `fog().isVisible`).
`src/sim/include/kr/sim/combat_policy.hpp:26-28` declares it; `src/sim/src/combat_policy.cpp:21-23`:
```cpp
    bool fullyRevealed(const World& /*world*/, std::uint8_t /*hand*/, TilePos /*tile*/) noexcept {
        return true;
    }
```

**Enemy search (units).** `src/sim/src/combat_detect.cpp:121-125`, inside `scanForEnemy` (:95); `findEnemy` at :165. Callers of `findEnemy`: `src/sim/src/combat_fight.cpp:196`, `src/sim/src/unit_walk.cpp:431`. S4 replaces line 123 with `world.fog().isVisible(seeker->owner, target->next)`.
```cpp
                    if (target == nullptr || !isEnemy(world, seeker->owner, target->owner) ||
                        goneOrDying(world, id, *target) || !isVisible(*target) ||
                        !fullyRevealed(world, seeker->owner, target->next)) {
                        continue;
                    }
```

**Ranged check.** `src/sim/src/combat_fight.cpp:180-191` (`engaged` in `World::updateFight`). S4 replaces line 187. The melee branch has no fog check, matching the spec's "ranged opponent check".
```cpp
            if (ranged) {
                return withinRangedRange(*this, unit, opponent->logicalTile()) &&
                       fullyRevealed(*this, unit.owner, opponent->next);
            }
```

**Attack order and cursor.** `src/game/src/group_attack.cpp:9-12`. Gate on the clicked tile; the house branch (:16-19) uses the same tile. S4 swaps in `isVisible` (spec: "attack on a known house" is really S6/S7 `seenHouses`).
```cpp
        if (!selection || !selectionHolds(world, *selection) ||
            world.groups().get(selection->group)->owner != hand || !sim::fullyRevealed(world, hand, tile)) {
```

**World sounds.** `src/game/src/sound_director.cpp:408, 458, 462, 466, 470, 478, 482, 486, 490, 500`, all `sim::fullyRevealed(world, localHand, tile)`. They go through the stub, so they only need the rename or the wrapper; in dynamic mode `isVisible` is the right query (classic: visible = explored).

**Towers.** No tower target acquisition exists in `sim` (only a comment, `src/sim/src/unit_interaction.cpp:554`). Nothing to gate.

**FogState queries** (`src/sim/include/kr/sim/fog.hpp:57-60`, reached by `World::fog()` at `world.hpp:147`):
```cpp
        [[nodiscard]] FogMode mode() const noexcept { return m_mode; }
        // Both true for a hand >= kMaxPlayers; false off the map. Classic: visible means explored.
        [[nodiscard]] bool isExplored(std::uint8_t hand, TilePos tile) const noexcept;
        [[nodiscard]] bool isVisible(std::uint8_t hand, TilePos tile) const noexcept;
```
`fog.cpp:91-93`: `isVisible` returns `isExplored` in classic or for `hand >= kMaxPlayers` (nature `kNatureOwner` is such a hand, so animals' searches are unfogged). Note `visible` already reads allies through `m_feeders`.

**Start order.** `src/content/src/world_assembly.cpp:464-473` (`buildWorld`): populate, goals, then `world.startFog(fog)`; `World::startFog` (`src/sim/src/world.cpp:849-852`) runs `m_fog.start(mode)` then `updateFog()` (initial stamps). S4 inserts `!CLEAR_UP` application after `startFog`. ADR order puts the mission start list (ADR-0031 E6, not yet present) after it.
```cpp
        world.setChartPeriod(map.fightMode ? kFightChartPeriod : kBuildChartPeriod);
        world.startFog(fog);
```

**`!CLEAR_UP` parsing.** Not parsed anywhere: grep of `src` finds no `CLEAR_UP`. The dispatcher is `src/content/src/mission_terrain.cpp:170-246` (the per-command `if (name == ...)` chain; unknown commands fall to the `SET_STREET/SET_STOCK/...` tail at :228-245 and are dropped). S4 adds `name == "CLEAR_UP"` before the `x/y isPointInMap` check at :228-232 (x can be 255, which fails `isPointInMap`), storing `{hand, x, y, r}` on `OriginalMap` (`src/content/include/kr/content/original_map.hpp`, near `goals` at :159). The branch order matters: `if (!m_hand) return;` at :184 already requires a current player.
```cpp
                if (name == "SET_ALLIANCE") {
                    addAlliance(command);
                    return;
                }
```
(:206-209; add the `CLEAR_UP` branch beside it.) The scenario path builds a script from a `ScenarioFile` in `src/content/src/scenario_build.cpp:168-173`; a scenario `reveal`-like vocabulary for `!CLEAR_UP` does not exist (S3 added only `expect explored/visible` and the header).

**Initial revealers.** No storage exists in `FogState` (`fog.hpp:99-110`: only `m_explored`, sources, viewers, receivers). The spec keeps them per hand, saved and hashed; the first-storehouse rule lives in S7, so S4 only has to store and save them (or move the storage to S7 if no campaign mission needs it).

**Mode storage.** Already present from S1/S3, so "mode in setup and save" is mostly done:
- match setup: `src/content/include/kr/content/match_request.hpp:31-32` `bool dynamicFog = false;`; applied at `src/content/src/match_assembly.cpp:100-101` (`request.dynamicFog ? Dynamic : Classic`); set by the menu at `src/menu/src/menu.cpp:149-150` (`request.match.dynamicFog = true;` for every skirmish, comment "campaigns and scenarios stay classic").
- scenario header: `src/content/include/kr/content/scenario_file.hpp:529` `sim::FogMode fog = sim::FogMode::Classic;`, parsed at `src/content/src/scenario_parse.cpp:185-194`, applied at `src/content/src/scenario_build.cpp:394`.
- save: `src/sim/src/fog.cpp:327-330` writes `m_mode` and checks `<= Dynamic`; `explored` planes and both source tables follow (:338-343). `kWorldSaveVersion` is in `src/sim/include` (the ADR says 82; check its current value before bumping).
```cpp
        ar.marker("fog");
        ar.value(self.m_mode);
        ar.check(self.m_mode <= FogMode::Dynamic);
```
S5 (not S4) adds the menu selector.

## Open design findings

- **Mode in setup and save is already implemented** (S1/S3). S4's remaining part for it is only to confirm the round trip with a test and keep the campaign default `classic` (`dynamicFog` defaults false; no campaign start path was found setting it).
- **`!CLEAR_UP` x=255 vs `isPointInMap`.** The dispatcher's shared `isPointInMap` filter (`mission_terrain.cpp:230`) would reject x=255; the new branch must come before it.
- **Initial revealers have no consumer in S4.** The only consumer (first-storehouse exception) is S7 and may be dropped; storing and saving them in S4 means a save-format field that may stay unused. Decision for the orchestrator: store in S4 (the ADR row says so) or move with S7.
- **No hook for the ADR-0031 start list.** Start order "stamps, `!CLEAR_UP`, start actions" needs a seam in `buildWorld` after `startFog`; the start list (E6) does not exist, so S4 only places `!CLEAR_UP` there. `coverFog` later also has to clear the `!CLEAR_UP` tiles (mission-events.md:105 leaves whether initial revealer discs are cleared open).
- **`!CLEAR_UP` applies to the current hand only, not its allies in the script**, but `explored` writes must reach receivers like a stamp does (`FogState::apply` with `reveal`, `fog.hpp:88`); a disc reveal needs a new public method (none exists) that ORs the disc into the hand and its `m_receivers`. In classic mode there are no viewers, which is fine for explored-only.
- **Existing combat scenarios.** Real `isVisible` changes archers' search/fight (they must see the target). With `classic` default for scenarios, `isVisible` = `isExplored`, so differences arise only where units start in unexplored ground; the spec demands each difference be examined, not rewritten.
- **Spec wording drift.** `fog-of-war.md` still says "per fog group" and "resolved through the hand's group" (:43, :148); ADR says per hand. Not edited here.
- **ADR text mismatch.** The ADR table row S1 still says "`FogState` per group" (:80); no impact on S4.
- **Melee has no fog gate** except `scanForEnemy` (searches only visible targets); `combat_fight.cpp:189-190` stays unchanged, consistent with the spec.
- **AI "ignore fog" flag** is not wired (AI ADR); the S4 gate in `scanForEnemy` serves AI units too, so campaign AI units would be bound until the flag lands.
