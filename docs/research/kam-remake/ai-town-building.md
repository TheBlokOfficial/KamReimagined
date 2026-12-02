# Classic AI: town building and army supply (EN)

Sources: Remake `D:\Projekty\kam_remake_ref` (c24539f), `src/ai/` unless noted; campaigns `D:\Gry\KaM Remake Beta r16397\Campaigns`. Tags: **O** Observable, **I** Internal. Classic AI only. `SET_AI_*` syntax, defaults and campaign numbers: [ai-mission-settings.md](ai-mission-settings.md); army behaviour: [ai-army-behaviour.md](ai-army-behaviour.md). **Changelog.txt after r16397 (lines 17-22): three unrelated fixes, nothing touches Mayor or Balance; all findings below are r16397 behaviour.** Per-hand timing: `MAX_HANDS = 27` (`common/KM_Defaults.pas:309`).

## Q1 Town building (Mayor + MayorBalance + CityPlanner)

**Cadence and gate**

| Fact | Value | Tag | Source |
|---|---|---|---|
| Mayor update | when `(tick + hand) mod 108 = 27`: every 108 ticks (10.8 s) per hand, first at tick 27-ish; hands staggered | O | `KM_AIMayor.pas:991` |
| Order in one update | AutoRepair, `CheckUnitCount`, `CheckArmyDemand`, `CheckWeaponOrderCount`, then only if `AutoBuild`: `CheckHouseCount`, `CheckWareFlow`, `CheckRoadsCount` | I | `:993-1010` |
| Concurrent plans | `GetMaxPlans = ceil(WorkerCount / 4)` (default 6 -> 2; TSK `CONSTRUCTORS` 6; Remake preset 20 -> 5); new plan only while `houses WIP <= MaxPlans` (check is `>`, so one more can slip in) | O | `:455-458, 522, 736` |
| No School, no town | `Refresh` stops after Core advice if no School exists; builds nothing else until a School stands | O | `KM_AIMayorBalance.pas:967` |
| Low materials | after Materials advice, stops if stone or wood production `< 0.5` | O | `:973-974` |

**Choosing what to build (`CheckHouseCount`, `Refresh`)**

The loop: rebuild the advice list from scratch, take the head, try to place it, on success `Take` and `Refresh` again, on failure `Reject` (drop it, try next). Advice order is fixed (`Refresh`, `:955-995`):

| Step | Rule | Source |
|---|---|---|
| 1 Core | Appends the single most negative of Store `(count-1)`, School `(count - 1 - [barracks and WarriorsPerMinute>2])`, Inn `(count - citizens/80)`, Barracks `(count - [any warfare produced])`, Tower `(count - 1 per barracks)`. Counts include WIP houses. Sequence in practice: Store, School, then Inn, Barracks only after the first weapon exists | `MayorBalance.pas:228-239, 763-784` |
| 2 Materials | Stone balance, woodcutter theory, sawmill theory (each vs `WoodNeed 3.5`, `StoneNeed 10`); append quarry / woodcutters / sawmill for the lowest until all `>= 0`. Skips extra houses when no quarry, stone minus planned road tiles `< 40`, and a quarry is already advised or 2+ WIP | `:242-283, 787-814` |
| 3 Gold | If gold balance `< 0` (consumption `1 + WarriorsPerMinute` once a barracks exists): lowest of gold ore, coal, metallurgists theory; coal mine added x2 | `:287-297, 629-655` |
| 4 Food | If food balance `< 0`: lowest of sausage, bread, wine production; farm x2 / swine / butcher; mill / bakery; vineyard. `ArmyType = iron` skips sausages | `:300-325` |
| 5 Weaponry | Weapons with demand `> 0`, `WeaponUsed` for the army type and production `< demand`, sorted by satisfaction; each adds the lowest link of its chain: iron (coal, iron mine, iron smithy, weapon/armour smithy), leather (woodcutter, sawmill, farm, swine, tannery, armour workshop), wood weapons (woodcutter, sawmill, weapon workshop), horse (farm, stables) | `:328-411` |
| Prerequisites | `Append` also adds the house that unlocks a blocked one (e.g. Armor Workshop before Tannery); duplicate requests of one house are merged | `:201-224` |

- **I** Theory values use `PRODUCTION_RATE` per ware (`res/KM_ResWares.pas:87-93`, wares per minute x120 basis) and house counts including WIP; `WoodNeed`, `StoneNeed`, `GoldNeed 1` are constants, not adapted to the real builder pace.
- **O** Army demand feeds Step 5 (see Q2): with no defence positions needing troops, demand is 0 and no weapon chain is built.
- **O** Watch towers: planned once, when advice is empty and nothing is WIP ("village finished"), or at peacetime-minus-15-min (`600*(PT-15)` ticks) if peacetime is set. Tower spots from navmesh defence lines every 7 tiles; each tower is placed within 6 tiles of its spot and kept only if its road is `<= 50` tiles. Towers use the free plan slots, leaving one for Balance after 2 towers are WIP. `KM_AIMayor.pas:332-452, 701-752`.

**Placement (`FindPlaceForHouse`, `KM_AICityPlanner.pas:94-137`)**

| House | Seed (builds next to) | Rule |
|---|---|---|
| Store, Inn | any house (3 random); Store/Inn avoid their own type | Candidates within 32 tiles of seeds, 12 best by planner tag; bid = tag minus own-influence/5; lowest wins. `:245-275` |
| School | Store, Barracks | same |
| Barracks | any house | same |
| Sawmill, Mill, Swine, Stables | Woodcutters / Farm / Farm / Farm | same |
| Bakery, Butcher, Tannery | Mill / Swine / Swine | same |
| Iron/Weapon/Armour smithy, Metallurgist | Iron mine + coal mine (+ barracks) / Gold mine | same |
| Weapon/Armour workshop | Sawmill+Barracks / Tannery+Barracks | same |
| Woodcutters | Store, Woodcutters, Sawmill; needs trees; after placing blocks other buildings in radius `WOOD_BLOCK_RAD` | `:417`, `Mayor.pas:609` |
| Mines | ore-aware (`NextToOre`); exhausted mines are demolished once empty, then rebuilt on demand | `:358`, `Mayor.pas:676-698` |
| Quarry | `NextToStone` | `:279` |
| Farm, Vineyard | grass: scan +-7 x (-7..+6) around seeds, needs room for 16 / 10 fields; bid = distance - ownership/5 + random(0..4) | `:185-242` |
| Fallback | any non-resource house failing its rule is placed next to any house | `:134-136` |

- **O** Fish, market, town hall, siege workshop, towers by Balance: never built (`:126-131`).
- **I** Random calls use the game RNG (`KaMRandom`), so seeds and farm bids are replay-relevant.

**Plan, roads, fields (`TryBuildHouse`, `Mayor.pas:507-620`)**

1. House plan is added first; then the road: route from the door tile to the nearest house (WIP or done) over walkable ground, joining the road network of the nearest finished house; abandoned (plan removed) if no route or route `> 150` tiles.
2. Road plans only on tiles where a player could plan a road; the tile below the door always gets a road, also clearing a field plan there.
3. Farm: up to 16 corn plans in x -4..+4, y -2..+4 around the house; weight `3*|dx| + |dy-2|`, +100 above row y+2, +1000 on the road row; lowest weights first. Vineyard: same, 10 plans.
4. Second Store: road plans on the 5 x 6 block around it. At more than 14 houses the first Store gets the same block, once.
5. **O** Shortcuts (`CheckRoadsCount`, `:762-831`): each update, units are sampled (random `< 10` of serf count; ~all when few serfs) and for serfs delivering (not to units) and citizens going to eat, a shortcut route between their walk start and end is planned if the path uses roads. Roads therefore appear where traffic is.
6. **O** Ware flow (`CheckWareFlow`, `:632-672`), each Store: stops accepting timber, stone, gold above 50; refuses trunks once a sawmill exists, ore/coal/iron/corn/leather/flour once their consumer houses exist (iron once any weapon or armour smithy exists). Pigs and skins never blocked.
7. **O** Not done: the plan check `CheckHousePlans` is an empty stub (`:625-628`); broken or unconnected plans are not repaired. No road upkeep or demolition besides exhausted mines. Houses are never closed.

## Q2 Army supply

| Fact | Value | Tag | Source |
|---|---|---|---|
| Demand source | `CheckArmyDemand` each Mayor update: sum of required troops of unfilled defence positions per group type (melee, anti-horse, ranged, mounted), normalised to ratios | O | `Mayor.pas:270-275, 895-909` |
| Warfare per minute | ratio per ware x `WarriorsPerMinute` of iron / leather; `WarriorsPerMinute = clamp(600 / EquipRate, 0.1, 6)`, sum for IronAndLeather. Defaults 500 / 1000 ticks -> 1.2 iron + 0.6 leather per minute | O | `Mayor.pas:937-957`, `AISetup.pas:109-124` |
| Army types | leather: shield, leather armour, axe, lance, bow, horse; iron: iron shield and armour, sword, pike, crossbow, horse; `IronAndLeather` makes both; if no iron mine exists or is planned, leather rate gains the iron rate; `IronThenLeather` leather 0 while iron produced. Blocked unit types get ratio 0; a blocked partner type in mixed mode doubles the ratio | O | `Mayor.pas:848-886, 941-947` |
| Weapon orders | any smithy/workshop with zero outstanding order gets an order per output: `round(ratio * 8)` ("portions") for each of its wares; re-ordered when all four counters reach 0 | O | `Mayor.pas:279-329` |
| Equipping | `CheckArmyCount`, every 27 ticks per hand. Never in peacetime; stops at `MAX_SOLDIER` (default none). Group requirement per type = missing members of defence-position groups, minus soldiers already equipped but still walking out. Per barracks a random group type (up to 10 tries) with demand; trains from `Sword, Axe, Militia` / `Pike, Lance` / `Crossbow, Bow` / `Knight, Scout` as stock allows (`common/KM_Defaults.pas:701-705`); loops while demand and equip timer allow | O | `AIGeneral.pas:195-302, 794-799` |
| Equip timer | iron soldiers: at most one batch per `EquipRateIron` ticks (default 500), leather per `EquipRateLeather` (1000). `UnlimitedEquip` ignores the timer. In `IronThenLeather` one timer is shared. Timer is reset only after an actual equip | O | `AIGeneral.pas:197-206, 294-298` |
| Recruit supply | school queue (max 2 units per school) in this order: house workers for existing houses (not barracks), serfs up to `round(SerfsPerHouse * (houses + builders/2))`, builders up to `WorkerCount`, then recruits (only after `RecruitDelay`). Recruits needed: peacetime = what current weapon stock can equip (iron sets, leather sets, leftover axes as militia); after peacetime `RECRUT_COUNT * barracks` | O | `Mayor.pas:142-267` |
| Gold gate | serfs, builders and recruits only trained if gold produced `> 1` unit or stock `> 20` | O | `Mayor.pas:148-153, 253` |
| Interplay | `MAX_SOLDIER`, `EQUIP_RATE_*`, `RECRUTS`, `ARMY_TYPE`, `NO_BUILD` as in [ai-mission-settings.md](ai-mission-settings.md); here: the equip rate sets both barracks pace and how many weapons per minute the Balance builds chains for | O | above |

- **O** Hands with NO_BUILD never get weapon chains: army only grows from weapons the map already stores (map-placed houses/wares) or, in TSK, from scripts; recruits and equip still run.
- **I** Equip (`EquipWarrior`) consumes barracks stock; demand is recomputed from live groups, so losses are refilled without any queue state besides `fUnitsEquipOrdered`.

## Q3 What matters for TSK / TPR

| Fact | Value | Tag | Source |
|---|---|---|---|
| AI hands with building enabled (no NO_BUILD) | TSK 10 of 69, TPR 7 of 72 (count of `SET_AI_PLAYER` minus `SET_AI_NO_BUILD` lines per file): TSK01 2, TSK03 1, TSK15 1, TSK17 6; TPR01 1, TPR06 1, TPR13 5 | O | `Campaigns/*/*.dat` counts |
| Same hands in practice | Inspected TSK17 hand 1 and TPR13: army-only definition (start position, defence, attacks), no house lines in the `.dat`, `RECRUT_COUNT 0` in TSK17. A hand with no houses cannot place anything: road connection fails ("no houses left"), plan removed (`Mayor.pas:478-479, 541-545`) | I (inferred, map-embedded houses not read) | `TSK17.dat:69-99` |
| Conclusion | Campaign AI mostly trains and equips from fixed stock and scripts; real town building is rare (AI hands in at most ~7 missions, and some of those hands are probably house-less) | O | above |
| Settings that matter for campaigns | `CONSTRUCTORS`, `WORKER_FACTOR`, `RECRUT_COUNT`, `RECRUTS`, `EQUIP_RATE_*`, `ARMY_TYPE`, defence positions; building rules (Q1) only affect the few hands above | O | [ai-mission-settings.md](ai-mission-settings.md) |
| Implication for slices | Build order: Remake-faithful Q2 (units, equip, orders) first; Q1 town building can be later and simpler (Core, Materials, a weapon chain) | I | recommendation |

## Not verified

- Per-ware `PRODUCTION_RATE` meaning of each array slot (enum order not read); `FindNearest` planner tag formula and `CanAddHousePlanAI` rules (not read); `WOOD_BLOCK_RAD` value; `DistributeCoal/Steel/Wood/Corn` split rules (`MayorBalance.pas:420-627, 817-855`); map-embedded houses of TSK17 / TPR13 hands (binary `.map`).
- Whether the single-line `SET_AI_PLAYER` count equals hand count (assumed; matches the earlier "17 building hands" total in `enemy-ai.md`).
