# E7 mapping (ADR-0031 slice E7)

Pinned to the working tree on branch `fix/sim-f164-diagnose` (E5b in, world save v90). Paths relative to the repo root. Excerpts verbatim. Not verified: nothing built or run; line numbers of the importer after E4/E5; `populateWorld` placement order; `maxCondition` value and whether it is the same for every unit type. Mapping stopped at the context budget (section 6 lists what is left to read).

## 1. Spec

- docs/status.md:66 `| E7 | Zdarzenia | Start `randomCondition` (P3) | ~120 |`.
- docs/design/mission-events.md:108 `| `randomCondition {hands, minPercent, maxPercent}` | Each unit without a group and each group of the hands gets a condition drawn uniformly in `[min, max]` percent of its type's maximum; a group's draw applies to all members | P3 | Observable |`; :129-132 "**Random draws.** `randomCondition` draws from the sim RNG with its own domain (`MissionStart`), subject = unit or group id with separate salts for units and groups, so unit k and group k draw different values and the result is deterministic and independent of other draws ... It does not reproduce Remake's exact values, only their distribution."; :274-275 test "`randomCondition` gives values in [50, 100] % and the same conditions for the same seed"; :307-308 owner question 1 (import it; as r16397 is the reference).
- docs/decisions/0031-mission-events.md:39-41 start actions run at the end of `populateWorld` before tick 1 and "leave no event state"; :55-57 "`randomCondition` draws from the `MissionStart` domain with separate salts for units and groups."
- Remake (Observable), `TPR01.script:6-32` (identical in TSK14.script:6-32; P3 in ~28 scripts per campaign-scripts-difficulty.md:15):
```
//Gives AI-Players Units a Random Hunger Level (2/3 to Max)
procedure UnitsRandomHungerSet();
var 
	aUnits: array of Integer;
	i, iGroup: Integer;
	iPlayerLoop: Byte;
begin
for iPlayerLoop := 0 to States.StatPlayerCount()-1 do
	begin
		if States.PlayerIsAI(iPlayerLoop) then
		begin
			aUnits := States.PlayerGetAllUnits(iPlayerLoop);
			for i := 0 to Length(aUnits)-1 do
			begin
				if States.UnitsGroup(aUnits[i]) = -1 then
				begin
					Actions.UnitHungerSet(aUnits[i], States.UnitMaxHunger/2 + States.KaMRandomI(States.UnitMaxHunger/2 +1));
				end else
				begin
					iGroup := States.UnitsGroup(aUnits[i]);
					if States.GroupMember(iGroup, 0) = aUnits[i] then
						Actions.GroupHungerSet(iGroup, States.UnitMaxHunger/2 + States.KaMRandomI(States.UnitMaxHunger/2 +1));
				end;
			end;
		end;
	end;
end;
```
called as `UnitsRandomHungerSet();` first in `OnMissionStart` (TPR01.script:62). The comment says "2/3 to Max" but the code is `max/2 + random(max/2 + 1)`, i.e. 50 % to 100 %; the code is the behaviour (Observable), matching the design's [50, 100]. Remake's random values are not reproduced.
- TPR02 has no `UnitsRandomHungerSet` (grep of TPR02.script: no match); TPR03 and TPR05 have it. The importer treats a missing procedure as no action.

## 2. Code to change (verbatim)

### 2.1 Where a condition lives today (content, before the world exists)

Starting units and groups are model data in `OriginalMap` until `populateWorld`: src/content/src/mission_units.cpp:358-361
```
        const std::int32_t value = command.param(0).value_or(-1);
        if (value != -1) {
            m_units[*m_lastUnit].condition = std::clamp(value, 0, m_rules.units->types.rules.maxCondition);
        }
```
and :373-379 (`SET_GROUP_FOOD`: every member of the group)
```
        const std::int32_t condition = value == -1
                                           ? m_rules.units->types.rules.maxCondition
                                           : std::clamp(value, 0, m_rules.units->types.rules.maxCondition);
        for (sim::World::MemberPlacement& member : m_groups[*m_lastGroup].members) {
            member.condition = condition;
        }
```
So `OriginalMap::units[i].condition` (standalone units) and `OriginalMap::groups[g].members[j].condition` already carry the start condition, saved with the unit after `populateWorld` (`Unit::condition`, src/sim/include/kr/sim/unit.hpp:839 "ticks until hunger"). A group member's draw applies to all members, as `GroupHungerSet`. `maxCondition` is one value in `types.rules` (so "of its type's maximum" is the same maximum for every type unless the rules hold per-type values: verify).

**Recommended placement (differs from design :69-71 wording, Internal):** apply `randomCondition` to the `OriginalMap` model in `buildWorld`, before `populateWorld` (src/content/src/world_assembly.cpp:486 `const PopulateFailures failures = populateWorld(world, map, &placed);`), not through a `World` setter after it. Then no new `World` API, no saved state, no save bump, no fingerprint change; the draw is keyed on the model index (the file order, stable), not on an entity id that does not exist yet. "Leaves no event state" holds. The cost against the design: the start order of mission-events.md:75-77 concerns fog; `randomCondition` is independent of it, so the order is unaffected. If the owner or reviewer prefers the World setter, it is a `World::setUnitCondition(id, value)` (+ test), the draw then keyed on slot as in the design; no save change either since `condition` is saved.

`buildWorld` signature (src/content/src/world_assembly.cpp:474-475): `sim::World buildWorld(OriginalMap& map, const SimData& data, std::uint64_t matchSeed, PopulatedIds* ids, sim::FogMode fog)`; `map` is mutable and `matchSeed` is in hand. The `start` list is read from `map.events` (`data::MissionEvents`, src/content/include/kr/content/original_map.hpp:183-185), which E6a extends with `start` (the first of E6a and E7 to land adds the `start` key plumbing: see ordering).

### 2.2 RNG (sim header, one line) and the draw

src/sim/include/kr/sim/rng_domain.hpp:35-36
```
        HungryWalk = 13,
    };
```
append `MissionStart = 14,` with a comment (subject = index in the map's units or groups, salt 0 units, 1 groups, nonce 0). Draw with `core::RandomStream` (src/core/include/kr/core/random.hpp:46-73; `RngKey{.seed, .domain, .salt, .subject, .nonce}`, `below(max)` = `[0,max)`, one u32 per draw, stateless):
```
        core::RandomStream stream(core::RngKey{.seed = matchSeed, .domain = static_cast<std::uint16_t>(sim::RngDomain::MissionStart), .salt = salt, .subject = index, .nonce = 0});
        const std::int32_t low = max * minPercent / 100;
        const std::int32_t value = low + stream.below(max * maxPercent / 100 - low + 1);
```
(for 50..100 this is `max/2 + below(max/2 + 1)` for an even `max`, as the script; check `max` parity, and that the generic formula matches the script exactly at [50,100].) Use the match seed given to `buildWorld`, which the scenario and game paths both pass (check that a scenario `seed` reaches it).

### 2.3 data

`start` array and the action `{"randomCondition": {"hands": [..], "minPercent": N, "maxPercent": M}}` in src/data/src/mission_events.cpp (root keys closed at :363 `jf::checkKeys(root, {"version", "events"}, error) &&`; E6a adds `start`) and src/data/include/kr/data/mission_events.hpp (add `struct RandomConditionAction { std::vector<std::uint8_t> hands; std::uint8_t minPercent; std::uint8_t maxPercent; }` to the start-action variant). Validation: hands below 16 and distinct, 0 <= min <= max <= 100, at least one hand. Writer inverse as E6a.

### 2.4 asset_import: P3 reader

src/../tools/asset_import/src/campaign_script.cpp:86 (`"unitsrandomhungerset("` Deferred) and :102 (`name == "unitsrandomhungerset"` whole-procedure Deferred) already claim the call and the procedure. The importer must (a) match the procedure body exactly against the 27 compacted lines above (the P10 matcher `importArmiesDead` in tools/asset_import/src/event_script.cpp is the pattern per the E5b map: `lower`, `frame(k, expected)` lines, failure through `badLine`/`reason`), with the formula `unitmaxhunger/2+kamrandomi(unitmaxhunger/2+1)` fixing 50..100 (a different divisor fails the import), and (b) require the call `unitsrandomhungerset();` in `onmissionstart`. Emit `{"randomCondition": {"hands": [<AI hands>], "minPercent": 50, "maxPercent": 100}}` into `start`. The AI hands are `States.PlayerIsAI` at mission start = the hands the `.dat` gives `SET_AI_PLAYER` (the design says the importer resolves loops to `.dat` AI hands, mission-events.md:126-127; `OriginalMap::aiSetups[hand]` is the runtime equivalent, world_assembly.cpp:479-482). The `.dat` binary is read by the importer already for P7 (E4 map); how it gets the AI hand list there was not read: reuse it, or alternatively the file lists no hands and a flag `"ai": true` selects `map.aiSetups` at runtime (simpler, no `.dat` read in the importer; recommended, since the hand set is a property of the `.dat` the runtime already parsed). If adopted, the data struct is `{ bool ai; std::vector<uint8_t> hands; ...}`; keep `hands` for scenarios.

## 3. Save version

None. `condition` of units is saved already; the draw is stateless (`RngKey` from seed, no stored stream), so replay and load reproduce it, and `RngDomain` values are not saved (append-only by rule, rng_domain.hpp:7-9). No `worldSchemaFingerprint` change expected. If the World-setter variant is chosen: also none.

## 4. Scenarios (ADR-0017) and tests

Vocabulary: `condition` expectations exist (src/content/src/scenario_expect_table.cpp:442 `"condition = ... expected between"` and :539 `"condition = ... expected"`, per the grep; the exact JSON spelling to be read), group members and standalone units via `groups`/`units` with `condition`, `seed` header; top-level `start` comes from E6a (or this slice if first).
- `start_random_condition.json`: hand 1 with 12 standalone units and 3 groups of 4, `start: [{randomCondition {hands [1], minPercent 50, maxPercent 100}}]`; expect every unit's condition within [50, 100] % at tick 1 (use `at: 1` and a before-decay margin: condition ticks down; read the C1 decay rule if the expect is at tick 1), the members of a group equal, hand 2 units untouched (full).
- The same file with a different `seed` is not needed: determinism is the common check (replay hash every 10 ticks, mid-run save and load); one critical unit test, if the draw lives in a free function: same seed gives same values, units and groups with the same index differ (separate salts). ADR-0017: behaviour a scenario can express is not a C++ world.
- data (tests/data/mission_events_test.cpp): round trip of a `randomCondition`, refusals (min above max, percent above 100, hand 16, no hands).
- asset_import (tests/asset_import/campaign_script_test.cpp): synthetic script imports to the expected action; refusals: other divisor, call absent, an extra statement; real TPR01/TPR03/TPR05/TSK14 (skipped without `KR_KAM_REMAKE_DIR`) give the action; TPR02 gives none.

## 5. Owner decisions

1. **Owner question 1 (design :307-308):** import P3 (AI troops start 50-100 % food, so ask for food sooner; a Remake extra, not the 2000 game). Recommendation: import (r16397 is the reference); the default answer consistent with Remake is already "yes" per the contract, so no ask unless the owner objects.
2. **Internal, no owner decision:** apply on the `OriginalMap` model (section 2.1) instead of a World setter after `populateWorld`; deviation from design :69-71 and :129 (subject = index, not entity id). Record in the E7 return Deviations.

## 6. Size, split (measured)

Decisions needed: none for the owner from this slice (owner question 1 defaults to import). It depends on the E6 owner decision only through the shared `start` key plumbing (E6c1), not through the fogShare mask.

MEASURED 2026-12-07 (replaces the unmeasured estimates ~550/280). Rule: ~100k tokens per 1,000 lines read plus written, so sonnet (100k - 40k fixed) fits ~650 lines. Verified while measuring: `maxCondition` is one value in `types.rules` (src/data/include/kr/data/unit_types.hpp:135, example 2700 at :32), so "of its type's maximum" is one maximum and `max/2 + below(max/2 + 1)` is exact for the even 2700; Remake `KaMRandomI` is a plain `KaMRandom(aMax)` (`KM_ScriptingStates.pas:4154-4158`). Not verified: that a scenario `seed` reaches `buildWorld`'s `matchSeed` (no `"seed"` match in scenario_build.cpp; the implementer greps the scenario seed path first).

Read spans: world_assembly.cpp:474-525 (52); original_map.hpp `OriginalMap` units/groups members (60); data (after the `start` keys exist from E6c1): mission_events.hpp add-an-action pattern (60) and mission_events.cpp start reader and writer (80); mission_events_test.cpp (131); scenario expect `condition` row and one scenario model (100); importer: `importArmiesDead` model event_script.cpp:153-250 (100), campaign_script.cpp:60-205 (145), campaign_script_test.cpp model (~100) less overlap = ~260. Total ~740 (E6c1 landed). Without E6c1, +~250.

Write: sim 3; data 45 + 30 test; content 55; importer 70 + 40 tests; JSON 45. Total ~290.

Fit: ~740/290 = ~1,030 lines does not fit sonnet (~650) and is not worth opus. Split, both sonnet:

| Part | Scope | Model | Read | Write |
|---|---|---|---|---|
| E7a | sim enum `MissionStart = 14`, data action and validation, content `applyRandomCondition` on the `OriginalMap` model, scenario `start_random_condition.json`, data round-trip test | sonnet | ~480 | ~180 |
| E7b | importer P3: exact procedure match, `OnMissionStart` call, emit `randomCondition` with `ai: true` (or hands), importer tests incl. TPR02 none | sonnet | ~260 | ~110 |

Ordering: E6c1 (the `start` key) before E7a; E7b only needs E7a's format and may run beside E6b only if they do not edit event_script.cpp in the same hunk (both extend `importMissionEvents`: run E7b after E6b). Visible after both: AI troops of TPR01/03/05 and the TSK missions ask for food sooner (a hungry-group message appears, B-039a/b).
