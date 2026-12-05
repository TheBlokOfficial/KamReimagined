# Remake AI mission settings

Sources: Remake `D:\Projekty\kam_remake_ref` (c24539f; r16397 behaviour unless marked), campaign `.dat` in `D:\Gry\KaM Remake Beta r16397\Campaigns` (TSK 20 + TPR 14 = 34 missions, text files, `!COMMAND params`). Paths are under `src/`. Tags: **O** Observable, **I** Internal. Classic AI only (`!SET_AI_PLAYER`); the Advanced AI (newer, `!SET_ADVANCED_AI_PLAYER`) is out of scope (Changelog.txt:4).

## Q1 Commands (parser `mission/KM_MissionScript_Standard.pas:647-806`, defaults `ai/KM_AISetup.pas:60-83`)

Applies to the current hand (`SET_CURR_PLAYER`). Map coordinates in `.dat` are 0-based (parser adds 1).

| Command | Params | Meaning, default, range |
|---|---|---|
| `SET_AI_PLAYER [id]` | optional hand | Hand is computer-controlled. Param outside 0..n-1 means current hand (`:283`). |
| `SET_AI_START_POSITION x y` | 0-based tile | Centre for building and for attack target `ClosestBuildingFromStartPos`. Default (1,1); ignored if outside map (`:697`). |
| `SET_AI_ARMY_TYPE n` | 0..3 | 0 iron then leather (default), 1 leather only, 2 iron only, 3 iron and leather both (`KM_Defaults.pas:682`). Out of range ignored. |
| `SET_AI_NO_BUILD` | none | Town building off (`AutoBuild:=False`). Default: building ON. |
| `SET_AI_AUTO_REPAIR` | none | Repair all houses always. Default never. |
| `SET_AI_AUTO_ATTACK` / `AUTO_DEFEND` / `DEFEND_ALLIES` / `UNLIMITED_EQUIP` | none | Remake additions, default off. Auto attack/defend generate attacks/positions (`KM_AIGeneral.pas:480-514, 517+`); DEFEND_ALLIES flag only (no use found in General); unlimited equip ignores the equip timers (`:200-207`). |
| `SET_AI_CHARACTER RECRUTS n` | Byte | Recruits wanted per barracks. Default 5. |
| `... CONSTRUCTORS n` | Byte | Builder count wanted. Default 6; 0 means no builders. |
| `... WORKER_FACTOR n` | n>=1 | Serfs per house = 10/n (default n=10, so 1.0). |
| `... RECRUT_COUNT n` | ticks | Recruits (to barracks) only trained after this tick. Default 0. |
| `... EQUIP_RATE_IRON n` / `EQUIP_RATE_LEATHER n` | ticks, Word | Min ticks between two equipped soldiers of that kind. Default 500 / 1000 ("measured in KaM"). `EQUIP_RATE n` = both (deprecated). |
| `... MAX_SOLDIER n` | int | Cap on total army size; default -1 = none. |
| `... AUTO_ATTACK_RANGE n` | Byte | Close-combat auto-attack range (unit code). Default 4 ("measured in TPR"). |
| `... TOWN_DEFENSE n`, `ATTACK_FACTOR n` | int | Parsed and stored (defaults 100, 100); **no consumer found** in `src/` (grep: only AISetup, parser, save). Dead settings. |
| `... TROUP_PARAM g n r` | g 0..3, count, per row | Formation for group type g (0 melee, 1 anti-horse, 2 ranged, 3 mounted): defence group size n and units per row r. Default 9, 3 (`KM_AIDefensePos.pas:221-225`). |
| `SET_AI_DEFENSE x y dir g radius type` | dir 0..7 (N..NW, parser adds 1), g 0..3, type 0 front / 1 back | Appends a defence position; list order = fill priority. Group type outside 0..3 skipped (TPR 3 has such a typo, `:761`). |
| `SET_AI_ATTACK <field> ...` | see below | Builds one pending attack record. |
| `COPY_AI_ATTACK id` | | Stores the pending record in the hand's attack list; record is **not** reset, values carry to the next attack (`:800-803`). |
| `CLEAR_AI_ATTACK` | | Zeroes the pending record. |

`SET_AI_ATTACK` fields (`:771-793`, `ai/KM_AIAttacks.pas:15-26`):

| Field | Meaning |
|---|---|
| `TYPE t` | 0 repeating (TSK), 1 once, 2 repeating (TPR) (`KM_AIAttacks.pas:10`). Out of 0..2 is an error. |
| `TOTAL_AMOUNT n` | Men needed among eligible groups before launch; with TAKEALL also the cap of men sent. |
| `TROUP_AMOUNT g n` | Groups of type g to send. |
| `TAKEALL` | Mixed army: take groups round-robin over types until TOTAL men sent. |
| `COUNTER n` | Earliest tick at which the attack may fire (game ticks, 10 per second). |
| `TARGET t` | 0 closest enemy unit, 1 closest enemy house from the attacking group, 2 closest enemy house from start position, 3 custom position. |
| `POSITION x y` | Custom target (0-based); used by TARGET 3. |
| `RANGE n` | Stored; **not implemented** (`KM_AIAttacks.pas:83` todo). |

Not read by the parser: `ATTACK_POSITION` is a group order, not an AI setting.

## Q2 Campaign usage (34 missions, counts of lines)

| Command | Lines | Notes |
|---|---|---|
| `SET_AI_PLAYER` | 141 | In 34 files. |
| `SET_AI_START_POSITION`, `ARMY_TYPE` | 175 each | Also on human hands, harmless. Army type: 0 mostly; 1 leather and 2 iron appear in about 12 TSK missions, 3 once (TSK05). |
| `SET_AI_CHARACTER TROUP_PARAM` | 700 | 175 x 4 groups; almost all 9 3, 32 lines differ (10 files, e.g. TPR06). |
| other `CHARACTER` sub-params | 175 each | RECRUTS, WORKER_FACTOR, CONSTRUCTORS, TOWN_DEFENSE, AUTO_ATTACK_RANGE, EQUIP_RATE_IRON/LEATHER, ATTACK_FACTOR, RECRUT_COUNT: TSK use the defaults (5,10,6,100,4,500,1000,100,0). TPR varies: RECRUTS 1, CONSTRUCTORS 0, TOWN_DEFENSE 0, AUTO_ATTACK_RANGE 1, WORKER_FACTOR 7-8, RECRUT_COUNT 2-3, EQUIP_RATE_LEATHER 3-4. `MAX_SOLDIER` and plain `EQUIP_RATE` never used. |
| `SET_AI_NO_BUILD` | 124 | In 31 files; most AIs are scripted-town armies. |
| `SET_AI_AUTO_REPAIR` | 8 | |
| `SET_AI_DEFEND_ALLIES` | 17 | `AUTO_ATTACK`, `AUTO_DEFEND`, `UNLIMITED_EQUIP` never used. |
| `SET_AI_DEFENSE` | 1020 | 30 files. Position type: 509 front, 511 back. Group: 273 melee, 197 anti-horse, 337 ranged, 213 mounted. Radius 1 in all but 15 lines. |
| `COPY_AI_ATTACK` (attacks) | 265 | 31 files. |
| attack `TYPE` | 0: 221, 1: 44, 2: 0 | In file terms: 221 repeating, 44 once. |
| attack `TARGET` | 0: 35, 1: 31, 2: 163, 3: 36 | |
| attack `COUNTER` | 117 lines | Others inherit the previous value (carry-over). Values from 300 to 54000 ticks (30 s to 90 min). |
| attack `TAKEALL` | 66 | |
| attack `RANGE` | 0 | |
| attack `POSITION` | with TARGET 3 | e.g. TSK02: `COUNTER 54000`, `TARGET 3`, `POSITION 31 85`. |

## Q3 Behaviour (O unless marked)

All in `ai/KM_AIGeneral.pas`, `ai/KM_AIMayor.pas`, `ai/KM_AIDefensePos.pas`. Update is staggered per hand over `MAX_HANDS`=27 ticks (`:794`, `KM_Defaults.pas:309`), so each hand acts once per 27 ticks (**I**); Mayor every 108 ticks (`KM_AIMayor.pas:991`). Nothing happens in peacetime (`:218, :331, :395`).

- **Attack firing (`CheckAttacks :365-477`).** Every 27 ticks collect eligible men: idle groups without a defence position, then groups at **back-line** positions (lowest priority first); front-line groups never attack. An attack fires when (repeating, or not yet done) and tick >= COUNTER and men in the required types >= TOTAL_AMOUNT and enough groups per TROUP_AMOUNT (`KM_AIAttacks.pas:62-84`). One attack per pass, up to 10 passes. Once: flagged done. Repeating: refires whenever conditions hold again.
- **Who is sent.** Each type's requested group count first, then more groups of those types until TOTAL men; with TAKEALL a round-robin mix up to TOTAL men. Whole groups, so the real count can exceed TOTAL.
- **Target (`OrderAttack :681-717`).** 0 closest enemy unit to the group; 1 closest enemy house to the group; 2 closest enemy house to start position; 3 house or unit at POSITION, else walk there. Allied targets dropped. No target means no order (the attack still counts as occurred).
- **Defence filling (`CheckArmy :306-362`, `FindPlaceForGroup :334-374`).** Every idle group (not already holding a position) takes a free position of its own group type, closest one (`AI_FILL_CLOSEST_IDLE`, in r16397 behaviour the first by list order for newly equipped ones: `AI_FILL_CLOSEST_EQUIPPED=False`). A position accepts a group when empty, or a 1-man group when below TROUP_PARAM size; a larger idle group is never split to restock (`RestockPositionWith` gets a larger group only from the `AI_LINK_IDLE` path, which is `False`, `KM_AIGeneral.pas:79,343`; from `FindPlaceForGroup`, `KM_AIDefensePos.pas:372`, it gets a 1-man group, so the split moves the whole group). Position freed when its group dies or is in a fight/attack farther than the radius (`CanAccept`, `UpdateState :192-208`); the group is re-ordered to walk to its tile every pass.
- **Retaliation (`RetaliateAgainstThreat :720-748`).** When an enemy unit (not recruit) attacks, every positioned group within the position radius attacks it. Idle groups without a position do nothing (**I**/gap).
- **Restocking (`CheckArmyCount :195-302`).** Demand = for each position, TROUP_PARAM size minus current group size, per type. Barracks equip a random type with demand, units in ARMY_TYPE order, gated by EQUIP_RATE timers (separate iron/leather clocks; in mode 0 both clocks reset together) and MAX_SOLDIER; units already equipped but not yet out of the barracks reduce demand. Wares for it come from the Mayor's army demand, not from these settings alone.
- **NO_BUILD.** Mayor skips `CheckHouseCount`, `CheckWareFlow`, `CheckRoadsCount` (`KM_AIMayor.pas:1001-1010`). Still runs: auto repair, unit training (citizens for existing houses, serfs, builders, recruits) and army demand/weapon orders (`:993-999`). Group feeding is general: groups below min condition order food, with only hungry members when AutoBuild is on (`KM_AIGeneral.pas:327`).
- **Citizens (`KM_AIMayor.pas:230-264`).** School queue up to 2: house workers first, then serfs (`SerfsPerHouse * (houses + builders/2)`), builders up to CONSTRUCTORS, recruits after RECRUT_COUNT up to RECRUTS x barracks.
- **Auto attack (not in campaigns).** Every 1350 ticks per hand replaces the attack list with one repeating TAKEALL attack, target closest building from start position, TOTAL = average group size x back-line positions / 2 (`:480-495`); start position defaults to the first storehouse.

## Gaps and notes

- r16397 vs later: the Advanced AI (Changelog.txt:4) and "AI parameters used only by ClassicAI shown separately in UI" (Changelog.txt:119) are later; the classic code above is unchanged in what I read. Not diffed against the r16397 binary.
- Importer (`src/content/src/map_locations.cpp:65-72`) reads only `SET_AI_PLAYER` and `SET_ADVANCED_AI_PLAYER` (flags `canBeClassicAI`, `canBeAdvancedAI`), plus `SET_CURR_PLAYER`. None of the other AI commands above is parsed yet.
- COUNTER in ticks assumes 10 ticks per second (not re-verified here); `TOWN_DEFENSE`/`ATTACK_FACTOR` dead per grep only.
- Army tactics (fight, retreat, formation walking) are another slice (see [ai-army-behaviour.md](ai-army-behaviour.md)).
