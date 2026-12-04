# E1 handover (partial, nothing built yet)

**Done, uncompiled.** `src/data/include/kr/data/mission_events.hpp` and `src/data/src/mission_events.cpp` (events file v1:
`version`, `events[{when:{time:{op,ticks}}, do:[{message:{hand,text}}]}]`, strict reader, writer; registered in
`src/data/CMakeLists.txt`). `tools/asset_import/include/kr/asset_import/campaign_script.hpp` and
`src/campaign_script.cpp`: `readCampaignScript(text)` compacts lines (moved out of `unlock_script.cpp`), gives every line a
`LineRole` (Frame, Unlock, Difficulty, Time, Message, Deferred), swallows whole procedures owned by one consumer
(LockBuildings, TraditionalUnlock, OnHouseBuilt as Unlock; SetupAI, UnitsRandomHungerSet, HouseSightRange, UnitSightRange as
Deferred), swallows each `case States.MissionDifficulty() of` block (error if it has `mdNormal` or `else`), and fails with
`script line N: ... '<text>'` on a line no role claims. Missing include `<optional>`, `<initializer_list>` and `<string>`
probably; `fail` lambda moves `script` (check it compiles). Format the new files with clang-format.

**Remaining.**
1. `tools/asset_import/CMakeLists.txt`: add `src/campaign_script.cpp` and `src/event_script.cpp` to `kr_asset_import`.
2. `unlock_script.cpp/.hpp`: delete `compact`/`compactLines`, change to
   `importMissionUnlocks(const CampaignScript&, const data::MissionScript&)` using `script.lines`; `joined` is built from
   them as now (output must stay byte-identical). Update `tests/asset_import/unlock_script_test.cpp` (4 call sites; add a
   helper that calls `readCampaignScript` first).
3. New `event_script.hpp/.cpp`: `importMissionEvents(const CampaignScript&)` -> `{optional<data::MissionEvents>, error}`.
   Take procedure `ontick`; lines with role Time are `ifstates.gametime[()]=Nthen` (parse N strictly, else error with line);
   body is the next line, or `begin`..matching `end;` (no nesting seen). Collect `Actions.ShowMsg(H,'<$K>');` lines (role
   Message, parse hand and K strictly) into one event `{time >= N, [message...]}` in script order; skip other (Deferred)
   lines; a block with no message emits no event. ShowMsg outside OnTick (TSK01 OnUnitAfterDied, P10) is left for E5a.
4. `main.cpp`: optional first argument `--events`: read the script once with `readCampaignScript` (fail with the mission name
   prefix), then either unlocks (as now) or events (write `<dataDir>/events/<campaign>/<mission>.events.json` only when
   non-empty). Update `tools/README.md` (Polish) for the new mode.
5. `src/app/CMakeLists.txt`: second stamp `data/events/imported.stamp` with `asset_import --events` over all 34 missions
   (TSK01..TSK20, TPR01..TPR14), scripts as DEPENDS, same `KR_KAM_REMAKE_DIR` guard.
6. Tests: `tests/data/mission_events_test.cpp` (round trip, unknown key, bad op, zero actions; register in
   `tests/CMakeLists.txt`), `tests/asset_import/campaign_script_test.cpp` (refuses an unknown statement with its line, drops
   a difficulty case, refuses a Normal branch; with `KR_KAM_REMAKE_DIR` all 34 scripts read and TSK04 gives one event
   tick 10 message hand 0 text 0). Register in `tests/CMakeLists.txt`.
7. Build and quick suite via `tools/check.ps1 -BuildDir build/events-e1` with the FETCHCONTENT overrides; the real scripts
   may expose statement shapes the `classify` table misses (survey of the 34 scripts is in the table's comment; first
   run shows which); extend the table only with patterns that belong to P2-P5 or P7-P11, never to silence a real unknown.
   Check unlock output unchanged: import TSK01..TPR14 before and after and compare the `.unlock.json` files.
