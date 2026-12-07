# S4 mapping: classic AI barracks (stock import, equipping, demand, feeding)

Size: the slice is **~1050 / ~520** (read/write lines), over one opus budget once the ~40k build overhead is counted.
Split in three: **S4a ~350 / ~150** (barracks stock import), **S4b ~350 / ~150** (setup fields: army type, equip
rates, max soldiers, no-build), **S4c ~550 / ~260** (controller: demand, equipping, in-flight warriors, feeding,
state v5, scenarios). Written under a context notice: the sizes of `PlayerView`, `world_builder` and the scenario
expectation tables are estimated, not measured (marked `~`). Remake `Changelog.txt` lists nothing after r16397 (S3
addendum: top entry `:24` is r16397).

## 1. Origin and spec

- `docs/status.md:60`: S4, "Koszary: import zapasów, wyposażanie, popyt, karmienie", ~300 (unmeasured).
- ADR-0030 `docs/decisions/0030-enemy-ai.md:61`: "On the hand's cycle it runs filling, attacks and equipping (27
  ticks)". `:73-74`: state holds "equip clocks". `:81-82`: "The barracks type pick uses up to 10 sequential draws of
  that RNG, as Remake." `:96-99` (verbatim): "Army supply follows Remake exactly: demand from unfilled positions, equip
  timers, weapon orders, citizens. ... `SET_AI_NO_BUILD` stops only house, ware-flow and road planning; school
  training, auto repair, army demand, weapon orders, barracks equipping and feeding still run, and with the flag
  feeding orders the whole group, not only hungry members (`OrderFood(False, AutoBuild)`)." `:128-130`: barracks
  equipping is shaped as a general library block; "Remake-exact timers" stay in the classic controller.
- Design `docs/design/enemy-ai.md:43-46` (equipping rule), `:49` ("hungry groups not in a fight get a feed order"),
  `:27-28` ("a newly equipped warrior the first free one by list order"), `:78` (training demand counts a reserved
  group's men as present), `:136,139` (settings; supply = "last iron and last leather equip tick (one shared clock in
  `ARMY_TYPE` 0)"), `:145-147` (RNG subject = barracks slot, up to 10 sequential draws), `:163-164` (parse
  `SET_AI_ARMY_TYPE`, `SET_AI_NO_BUILD`, `SET_AI_CHARACTER` `EQUIP_RATE*`, `MAX_SOLDIER`), `:200-206` (Barracks
  equipping, Observable), `:253` (scenario keys `armyType`, `noBuild`, `character`), `:267-268` (tests: equip gates
  at 500/1000 ticks, `ARMY_TYPE` 0 resets both clocks; hungry idle group gets a feed order).
- Review `docs/design/reviews/0030-ai-as-player-review.md:102-104` (F12): the importer skips non-store
  `ADD_WARE_TO_LAST` and `ADD_WEAPON`, so no AI barracks holds weapons; S4 must name the import.
- Mission matrix `docs/research/kam-remake/mission-matrix/README.md:46,51,54`: S4 takes playable missions from 6 to 19;
  TPR09 (1000 horses), TPR12/14 (750 per ware) stock barracks; TPR repeating attacks need S4 refills.
- Commands `docs/recon/enemy-ai-recon/commands-map.md:58-60`: `EquipWarriors`, `OrderGroupFeed` exist; peacetime is
  controller logic. Recruits (school training) are S8t, not S4 (`enemy-ai-review.md:130`).

## 2. Remake r16397 rules (Observable unless marked)

| Rule | Source | Tag |
|---|---|---|
| `ADD_WEAPON w n`: first barracks of the current hand (`FindHouse(htBarracks,1)`), warfare wares only; `n` clamped to -1..65535, -1 = 65535 | `KM_MissionScript_Standard.pas:549-559` | Obs |
| `ADD_WARE_TO_LAST w n`: last `SET_HOUSE` house if it accepts the ware in or out (barracks: warfare only), same amount rule; else error | `:532-547`, `KM_HouseBarracks.pas:203-206` | Obs |
| Barracks stock add saturates at 65535 | `KM_HouseBarracks.pas:191-200` | Obs |
| Order on the 27-tick cycle: defence `UpdateState`, `CheckArmy` (feed, idle fill), `CheckAttacks`, `CheckArmyCount` (equip) | `KM_AIGeneral.pas:794-799` | Obs |
| Feed: every group not dead, not `InFight(True)`, with `Condition < UNIT_MIN_CONDITION` (360) gets `OrderFood(False, AutoBuild)`: hungry members only when the hand builds, the whole group under `NO_BUILD`; runs in peacetime too | `KM_AIGeneral.pas:321-327`, `KM_Defaults.pas:372` | Obs |
| Equip exits: peacetime; `MAX_SOLDIER` (≠ -1) reached by army count; neither iron nor leather may equip; total demand 0 | `KM_AIGeneral.pas:218-239` | Obs |
| `CanEquipIron = ArmyType ≠ Leather and tick >= lastIron + EquipRateIron` (likewise leather, ≠ Iron); clocks start 0, so the first equip is at tick >= rate (500 / 1000) | `:197-207`, `KM_Game.pas:1628-1631`, `KM_AISetup.pas:72-75` | Obs |
| Demand per group type: empty position adds `TROUP_PARAM` size, held one adds `max(size - count, 0)` | `KM_AIGeneral.pas:227-233` | Obs |
| Demand minus warriors equipped by the AI but not yet walked out (not dead), floored at 0 | `:252-256`, `:17` | Obs |
| Per barracks in `FindHouse` order: up to 10 draws `KaMRandom(4)` until demand > 0; none: **Break** (no later barracks this cycle) | `:259-271` | Obs |
| Unit order per type: melee Sword, Axe, Militia; anti-horse Pike, Lance; ranged Crossbow, Bow; mounted Knight, Scout. Iron = Sword, Crossbow, Pike, Knight | `KM_Defaults.pas:701-705,656` | Obs |
| Loop per unit: while (iron unit and CanEquipIron, or leather and CanEquipLeather) and demand > 0 and under `MAX_SOLDIER`: equip one; fails (no recruit, blocked unit, missing ware): next unit type | `KM_AIGeneral.pas:273-285`, `KM_HouseBarracks.pas:331-341` | Obs |
| After an equip: iron unit resets iron clock, leather unit leather clock; `ARMY_TYPE` 0 (IronThenLeather) resets both. So at most one iron and one leather warrior per rate per hand (one in total in type 0), across all barracks | `KM_AIGeneral.pas:293-298` | Obs |
| Equipped warrior starts at condition 0.6 of max, walks out; on walk-out joins/creates a group, then takes the first free defence position in list order (`AI_FILL_CLOSEST_EQUIPPED = False`); no rally point for AI | `KM_HouseBarracks.pas:371-376`, `KM_Hand.pas:568-589`, `KM_AIGeneral.pas:78,764-768` | Obs |
| `EQUIP_RATE` sets both rates; `EQUIP_RATE_IRON/LEATHER` each; `MAX_SOLDIER`; `SET_AI_ARMY_TYPE` 0..3 else ignored; rates are `Word` | `KM_MissionScript_Standard.pas:660-667,694-695`, `KM_AISetup.pas:26-27` | Obs |
| `UnlimitedEquip` skips the clocks (not in TSK/TPR; not supported, design `:168`) | `KM_AIGeneral.pas:200` | Internal |
| In-flight list is a dictionary keyed by UID, saved sorted | `KM_AIGeneral.pas:17,148-158` | Internal |

## 3. Code to change or call

**Import (S4a)** `src/content/src/mission_terrain.cpp:218-225` dispatch, `:321-340` `addWareToLast` (store only;
comment `:321-323` names the gap). Add `ADD_WEAPON` (first barracks of the hand) and let `addWareToLast` accept a
barracks for arms wares (`data::WareGroup::Arms`, as `scenario_setup.cpp:92-94`). `MissionHouse::stock`
(`original_map.hpp:48`) is applied by `World::addStoreWares`, which already takes a barracks
(`scenario_setup.cpp:117-124`); check the world-builder call site applies it to barracks too (not read). Tests
`tests/content/` mission terrain test (not read, ~60).

**Setup (S4b)** `src/data/include/kr/data/ai_setup.hpp:64-76`: add `armyType` (u8, 0..3, default 0), `equipRateIron`
500, `equipRateLeather` 1000 (u16), `maxSoldiers` (i32, -1), `noBuild` (bool). `kAiSetupVersion` 2 -> 3; load
accepts 1 and 2. Import `src/content/src/mission_ai.cpp:107-141`: `SET_AI_ARMY_TYPE`, `SET_AI_NO_BUILD`,
`SET_AI_CHARACTER` `EQUIP_RATE`/`EQUIP_RATE_IRON`/`EQUIP_RATE_LEATHER`/`MAX_SOLDIER` (branch at `:112` is
`TROUP_PARAM` only). Scenario `src/content/src/scenario_parse_world.cpp:125` (comment "The rest of
SET_AI_CHARACTER comes with the barracks (S4)"), key list `:135`.

**Controller (S4c)** `src/ai/src/classic_controller.cpp:144-165` `update`: on the cycle, feed before
`fillDefencePositions`, equip after `launchAttacks` (Remake order). `kStateVersion = 4` (`:20`) -> 5 adds the two
clocks and the in-flight list. Commands `src/sim/include/kr/sim/command.hpp:165-169` `EquipWarriors{house, unitType,
count}` (one per warrior, so the clocks reset per warrior), `:180-182` `OrderGroupFeed{group}` (hungry members only).
`PlayerView` (`src/sim/include/kr/sim/player_view.hpp`, not re-read): needs own barracks list in slot order, stock
per arms ware, recruit count, unit-blocked flag, own army count, group condition/hunger and `groupInFight`; and a way
to see warriors equipped but still inside (in-flight). Which of these exist was not checked: S4c's implementer reads
`player_view.hpp` (~80) first. Hungry mechanism B-039a (`docs/recon/b039-hungry-recon/mapping.md`): group counter and
hunger event in `sim`; the AI may read member condition instead.

## 4. Save-version consequence

- `kAiSetupVersion` 2 -> 3 (S4b), loader keeps 1 and 2 (defaults).
- Controller `kStateVersion` 4 -> 5 (S4c): `lastIron`, `lastLeather` (u32), in-flight unit ids sorted; accept v4
  with clocks 0 (Remake start value) and an empty in-flight list.
- `kWorldSaveVersion` unchanged unless `ADD_WEAPON` needs a world field (it does not: barracks stock is saved).
- `kSaveContainerVersion` stays 6 (parts are versioned inside).

## 5. Slices

**S4a: barracks stock import (~350 / ~150), sonnet.** Read: `mission_terrain.cpp:170-345` 175, `original_map.hpp`
stock ~30, builder apply ~60, mission terrain test ~80. Write: `ADD_WEAPON` ~25, barracks in `addWareToLast` ~15,
builder ~10, tests ~80 (clamp -1/65535, non-arms ware skipped, no barracks skipped, saturation). Verifiable: TPR12
barracks shows 750 per ware.

**S4b: AI setup fields (~350 / ~150), opus (save record).** Read: `ai_setup.hpp` 85, `ai_setup.cpp` ~120,
`mission_ai.cpp` 154 (partly read), test ~60, scenario parse `:110-200` 90. Write: struct ~10, save/load v3 ~30,
import ~35, scenario keys ~30, tests ~45.

**S4c: feeding and equipping (~550 / ~260), opus.** Read: `classic_controller.hpp` ~110, `.cpp` ranges ~200,
`player_view.hpp/.cpp` ~200, one scenario ~40. Write: feed ~25, demand + 10-draw + equip loop + clocks ~110, in-flight
~30, state v5 ~30, `PlayerView` additions ~30, scenarios and controller test ~60. If `PlayerView` lacks most reads
(section 3), split off S4c-0 "`PlayerView` barracks and hunger reads" (sim, opus).

## 6. Critical tests (ADR-0017 scenarios)

1. `ai_equip_first_at_rate`: AI hand with a barracks (recruits, swords, iron armour), one empty position: no
   `EquipWarriors` effect before tick 500's cycle; a warrior exists after it; the next only 500+ ticks later.
2. `ai_equip_army_type0_shared_clock`: type 0, iron and leather stock: one warrior per 500 ticks in total.
3. `ai_equip_type3_both`: type 3: one iron and one leather on the same cycle.
4. `ai_equip_max_soldier`: stops at `MAX_SOLDIER`.
5. `ai_equip_walks_to_first_position`: new warrior takes the first free position by list order, not the closest.
6. `ai_feed_hungry_group`: hungry group out of fight gets food requests; with `noBuild` all members.
7. Parser: `ADD_WEAPON` / `ADD_WARE_TO_LAST` on a barracks; setup v3 round trip, v2 accepted; controller state v5
   round trip, v4 accepted.

## 7. Open questions (recommendation = Remake unless stated)

1. Peacetime gate: sim has no peacetime (S3 mapping, open question 5); no gate. Recommend.
2. RNG: draws `random(4)` from the controller's own seeded RNG with the barracks slot as subject (design `:145-146`).
3. `NO_BUILD` whole-group feed: `OrderGroupFeed` feeds hungry members only; a whole-group variant is a sim command
   change (a flag on `OrderGroupFeed`). Recommend the flag (ADR `:98-99` requires it); confirm with the owner as it
   touches `sim` and the command log format.
4. In-flight warriors: needs a view read of "warrior inside barracks, not yet walked out" or an equip event; recommend
   an event-free read from `PlayerView` (unit inside house with warrior type).
5. One-tick command delay: equips apply next tick, so the clock resets on the issue tick (controller side); harmless.
6. `Break` when a barracks finds no demand type in 10 draws skips later barracks this cycle: keep (Remake).

## Proposed status rows

| S4a | AI | Import zapasów koszar: `ADD_WEAPON`, `ADD_WARE_TO_LAST` do koszar (broń), test parsera ([mapa](recon/ai-recon/s4-mapping.md)) | 350/150 | | | |
| S4b | AI | `AiSetup` v3: `ARMY_TYPE`, `EQUIP_RATE*`, `MAX_SOLDIER`, `NO_BUILD`; import i klucze scenariusza | 350/150 | | | |
| S4c | AI | Wyposażanie w koszarach (popyt, 10 losowań, zegary żelaza/skóry, wojownicy w drodze), karmienie, stan v5, scenariusze | 550/260 | | | |

## Addendum: what S4b delivered (for S4c)

`data::AiSetup` (save v3) has `armyType` (`data::AiArmyType`: IronThenLeather, Leather, Iron, IronAndLeather = script
0..3), `equipRateIron` (u16, default 500), `equipRateLeather` (u16, 1000), `maxSoldiers` (i32, -1 = no cap) and
`noBuild`. The cap test is `maxSoldiers != -1 && armyCount >= maxSoldiers`, not `> 0`: Remake keeps any int32, and a
value below -1 caps like 0. Scenario keys: `ai.armyType`, `ai.noBuild`, `ai.character.equipRateIron`,
`equipRateLeather`, `maxSoldiers` (`tests/data/scenarios/README.md`).
