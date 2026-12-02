# TSK and TPR campaign scripts and difficulty (EN)

Source: install `D:\Gry\KaM Remake Beta r16397\Campaigns\The Shattered Kingdom\TSKnn\` and `...\The Peasants Rebellion\TPRnn\` (`<id>.script`, `difficulty.script`, `<id>.txt`); code `D:\Projekty\kam_remake_ref\src`. Not checked against ADR-0025/0026 text (budget): section 3 lists candidates only. Partial: PascalScript runtime (`KM_Scripting`) and the TPR `TraditionalUnlock` copy were not read (assumed identical to TSK02, same author/date).

**Key fact (Internal, verified).** These scripts are Remake-era additions (headers dated 2019, "Developed for KaM Remake r10240"), not the 2000 originals. Original behaviour of TSK/TPR = the `.dat` plus `.map`; scripts add extras. Every one of the 34 missions has `<id>.script` + `difficulty.script` (`TSK01..20`, `TPR01..14`).

## Q1. Event patterns

Common prologue in 20 of 34 (TSK01,02,04,05,07,08,09,11,12,14,15,16,18,20 and TPR03,04,06,07,09,10,12,14, all with an `OnHouseBuilt`): see P1-P4. Short scripts (difficulty only): TSK03,06,10,13,17,19 (+tick events), TPR02,05,11,13.

| # | Pattern (trigger -> action) | Observable? | Missions | API |
|---|---|---|---|---|
| P1 | on start: all houses locked for P0 except Storehouse (`LockBuildings`), then `TraditionalUnlock` for each existing P0 house; on `OnHouseBuilt` of a P0 house unlock its children (tree below) | yes, build menu | TSK01,02,04,05,07,08,09,11,12,14,15,16,18,20; TPR03,04,06,07,09,10,12,14 (22) | `Actions.HouseAllow(p,type,bool)`; `States.PlayerGetAllHouses`, `HouseType`, `HouseOwner` |
| P2 | on start: AI setup: ware distribution to max for iron/coal/timber/corn consumers; block 11 raw wares in AI storehouses | yes (AI economy) | TSK01,02,04,05,07,08,09,11,12,14,15,16,18,20 (14) | `Actions.PlayerWareDistribution(p,ware,house,5)`, `Actions.HouseWareBlock(house,ware,true)`, `States.PlayerIsAI`, `StatPlayerCount` |
| P3 | on start: AI units get random hunger 50..100% of max (RNG draw per AI unit/group leader) | yes, indirectly (when AI units starve) | all TSK/TPR with the prologue (~28) | `Actions.UnitHungerSet`, `GroupHungerSet`; `States.UnitMaxHunger`, `KaMRandomI`, `UnitsGroup`, `GroupMember` |
| P4 | on start: split fog sharing between allies | yes (map knowledge) | TSK07,08,14,15,16,18,20; TPR01,02,03,05 (11) | `Actions.PlayerShareFog(a,b,false)` both directions |
| P5 | on start: cover all fog for P0, reveal circle around each own unit (r 4 civ, 9 fighter, 16 scout) and house (r 10, 13 store/barracks/hall, 18 tower), then fixed circles over the route | yes | TPR01 (9 circles), TPR02 (7), TPR03 (9), TPR05 (3) | `Actions.FogCoverAll(0)`, `FogRevealCircle(p,x,y,r)` |
| P6 | at tick N: message from the map `.libx` (`<$k>`) | yes | TSK02 (3000), 04 (10), 05 (10,1200), 07 (10,1200,1650), 08 (10), 09 (96000), 10 (10), 11 (10), 12 (1200), 14 (36000), 18 (1000,34800,66000), 19 (10), 20 (10); TPR01 (100), 03 (150), 04 (150,6000), 06 (50), 07 (50,1800), 09 (18000,72000), 10 (100), 12 (50), 13 (100), 14 (10,9000) | `Actions.ShowMsg(0,'<$k>')`, `States.GameTime` (ticks, 10/s) |
| P7 | at tick N: order named start-position groups to walk (enemy waves) | yes | TSK19 (150); TPR06 (600,850,1200), 07 (600,850), 08 (10,20,200,300), 10 (450) | `States.GroupAt(x,y)` at start, `Actions.GroupOrderWalk(g,x,y,dir)` |
| P8 | at tick N: order groups to attack a house | yes | TSK02 (4500, house at 32,86, 2 groups), TSK08 (4290, house 104,102, 2 groups) | `Actions.GroupOrderAttackHouse(g, States.HouseAt(x,y))` |
| P9 | event: first time a P4 unit is attacked by P0: halt and attack with 4 start groups (once) | yes | TSK01 | `OnUnitAttacked`, `GroupOrderHalt`, `GroupOrderAttackUnit` |
| P10 | event: when P3 and P4 army counts are 0 -> message (once) | yes | TSK01 | `OnUnitAfterDied`, `States.StatArmyCount(p)` |
| P11 | on start: block P2 from training Bowman(17)/Lancer(19); at tick 18000 unblock | yes (AI army) | TSK01 | `Actions.UnitBlock(p,type,bool)` |
| P12 | on start: force-unlock Watchtower(17), Quarry(14) for P0 (on top of P1) | yes | TSK08 | `Actions.HouseUnlock`, `HouseAllow` |
| P13 | difficulty-only: see Q2 (group scaling) | yes | all 34 | below |
| P14 | kill named groups at start (Easy) | yes | TPR11 | `Actions.GroupKillAll(States.GroupAt(x,y), true)` |

P1 tree (`TraditionalUnlock`, TSK02.script:45-101): Sawmill -> Vineyard, Farm, Weapons Workshop, Barracks; Iron Smithy -> Weapon+Armor Smithy; Iron Mine -> Iron Smithy; Gold Mine -> Metallurgist; Farm -> Swine Farm, Mill; Woodcutter -> Sawmill; Storehouse -> School; School -> Inn; Quarry -> Woodcutter; Swine Farm -> Butcher, Tannery; Mill -> Bakery; Tannery -> Armor Workshop; Inn -> Quarry. Mine and some chains are commented out (mines, Fisherman, Stables, Tower unlock via other route), so it is a script-local variant of the tree, not a pure game rule. Compare with house-unlock.md / ADR-0026.

Counts: ~33 timed messages + 1 event message (TSK 19, TPR 14); 9 walk/attack timed orders; 2 event triggers (TSK01 only); 4 fog-cover missions. Message text lives in `<id>.<lang>.libx` (`<$0>` = index 0).

## Q2. Difficulty

| Aspect | Finding |
|---|---|
| Enum | `TKMMissionDifficulty` = mdNone, mdEasy3, mdEasy2, mdEasy1, mdNormal, mdHard1, mdHard2, mdHard3 (7 levels + none). Names from `difficulty.script:241` ("[Easy3, Easy2, Easy1, Normal, Hard1, Hard2, Hard3]") and `KM_Maps.pas:1252` (enum-name parse) (Internal) |
| Where declared | per-map `<id>.txt`: line `DifficultyLevels`, next line a comma list of enum names (`KM_Maps.pas:1245-1253`). **Every TSK01-20 and TPR01-14 `.txt` lists only `mdNormal`** (verified by grep). Missing/empty list = no difficulty (mdNone) (`KM_Maps.pas:1387-1393`) |
| Selection | campaign page dropbox of the levels in the `.txt`, default = best completed, else last used, else Normal (`KM_GUIMenuCampaign.pas:205-241`); value passed to `NewGameCampaignMap` and stored in `GameParams.MissionDifficulty`, in saves (`KM_GameInfo.pas:129,204`), shown in results caption (`KM_GUIGameResultsSP.pas:209`) and in the HUD label (`KM_InterfaceGamePlay.pas:2230`) |
| Effect | **none on engine**: the engine only exposes `States.MissionDifficulty()`; everything is script (`TSK02.script:170`) |
| Net result for r16397 TSK/TPR | with only mdNormal offered, every Easy/Hard `case` branch and every modifier array is dead data; the difficulty `case` blocks of all 34 scripts do nothing (Observable: no choice shown) (inference from the `.txt` lists plus the case code) |

Script-side levels (dead as shipped, candidate mission data):

- **TSK** (7-level array, 4 used in `case`): `difficulty.script:241-245`, same in all TSK: EquipRate x [3, 2, 1.5, 1, 0.75, 0.5, 0.3]; RecruitDelay x1; RecruitLimit and WorkerLimit x [1,1,1,1,1.33,1.66,2]. `AUTOMATIC = true`, applied to AI players not allied to the human: rescales `AIEquipRate` (both types), `AIRecruitDelay`, `AIRecruitLimit`, `AIWorkerLimit` (`SetEquipRate` etc., rounded, skip when state returns -1). At Normal all x1 = no-op.
- **TPR** (3 levels): `AUTOMATIC = false` in all 14 (auto block never runs); arrays EquipRate [1.5,1,0.66], RecruitLimit/WorkerLimit [1,1,1.5]; 7 levels collapse to 3 (Easy2/3 -> Easy1, Hard2/3 -> Hard1) (`TPR01\difficulty.script:250-265`). Docs say tactical maps: Easy = +ranks for human groups, Hard = +ranks for non-allied AI groups; code for it also gated by AUTOMATIC.
- **Per-mission manual scaling** (the `case States.MissionDifficulty()` in each `.script`) with 3 primitives, all in `difficulty.script`:

| Primitive | Meaning | Use |
|---|---|---|
| `IncreaseGroupSize(p, 0)` | for every group of player p: clone leader type at a tile behind the group, `GiveGroup(p,type,x,y,dir,count=cols,cols)` = one extra rank, same hunger, `GroupOrderLink` into the group (`difficulty.script:126-150`) | Easy: own/ally groups; Hard: AI groups |
| `IncreaseTargetGroupSize(p, x, y, 0)` | same for the single group standing at (x,y) at start (`:154-179`) | most common |
| `Actions.GiveGroup(p,type,x,y,dir,count,cols)` | extra new group | Easy2 (TSK02,03,04,05,11,12,14,15,16,18,20...), Hard2 (TSK13,12,14,15) |

Also seen: Easy2 `HouseAddWaresTo(HouseAt(104,102), 1, 75)` (TSK08, +stone; Easy1 50), `AddDefencePositionAndGroup` (TSK01 Hard2: +2 AI defence groups, `AIDefencePositionAdd`), `GroupKillAll` (TPR11 Easy: removes 4 groups).

Per level in TSK: Easy2 and Easy1 add/enlarge human-side or ally groups (Easy2 = Easy1 + more); Hard1/Hard2 enlarge or add enemy groups (Hard2 a superset). Roughly 100 group coordinates are hard-coded in the case blocks (listed per file in the scripts: TSK01 5, 03 12, 04 11, 06 10, 13 20, 18 15, 19 12...).

## Q3. Scripted but must survive as data (candidates, not checked against ADR-0025/0026)

| Item | Where | Why it matters |
|---|---|---|
| Timed message list (tick, text id, to P0) | P6 | ~33 messages; the original mission `.dat` has no message command, so this is the only source of campaign text events. Needs a `message` trigger plus the `.libx` strings |
| Scripted enemy waves/attacks (tick, group at start pos, walk target + dir / house target) | P7, P8, TSK01 P9 | first attack timing is gameplay; TPR06-10 depend on it. Needs "group at start tile" references |
| Conditional triggers: first attack on unit, all armies dead -> message, unit-type block until tick | TSK01 | only 3 event-style triggers in both campaigns |
| Fog cover and reveal (`FogCoverAll`, circles at start for each own unit/house, fixed circles) | TPR01,02,03,05 | changes the starting view; sight radii in the script (4 / 9 / 16; 10 / 13 / 18) may differ from engine sight |
| Fog sharing off between allies | 11 missions | alliance visibility; check `combat-alliances.md` |
| House availability: `LockBuildings` + the script `TraditionalUnlock` tree, Watchtower+Quarry force unlock (TSK08) | P1, P12 | overlaps ADR-0026 (block/release); the script tree differs from the game tree and has commented-out entries |
| AI economy setup (ware distribution 5, blocked wares in storehouses), AI random hunger | P2, P3 | AI behaviour; hunger needs sim RNG, so keep it deterministic |
| Difficulty data: per-map level list + case blocks + AI modifier tables | Q2 | decide whether dead-as-shipped branches are worth importing; a faithful import = Normal only |
| Win/lose overrides | none found | the 34 scripts contain no `GameWin`/`Defeat` or custom goal calls, so goals stay in `.dat` (ADR-0025 sufficient for these) |

Note: other campaigns in the install (AED, OFL, TBK, TCK, VAS, OER) have scripts too; they are out of scope.
