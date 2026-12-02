# Remake computer player: army behaviour (runtime)

Paths are relative to `D:\Projekty\kam_remake_ref\src` (checkout `c24539f`). Tags: **Obs** = visible to the player,
**Int** = Remake internals. Not checked against the `Changelog.txt` entries after r16397 (an open item). Syntax of the
`SET_AI_*` commands is out of scope (other researcher). Two AIs exist: **classic** (`ai/KM_AIGeneral.pas`,
`KM_AIDefensePos.pas`, `KM_AIAttacks.pas`: the KaM-compatible one, used for campaign missions) and **advanced**
(`ai/newAI/*`, `fSetup.NewAI`, skimmed only). Everything below is classic unless stated.

## Q1. Defence

**Schedule (Int).** `TKMGeneral.UpdateState` (`ai/KM_AIGeneral.pas:777-810`): each hand acts once per `MAX_HANDS`=27
ticks (`(tick+owner) mod 27 = 0`, `KM_Defaults.pas:309`), i.e. 2.7 s at 10 ticks/s, in this order:
`DefencePositions.UpdateState`, `CheckArmy`, `CheckAttacks`, `CheckArmyCount`. Nothing runs in peacetime (`:218, :331,
:395`). AutoDefend positions are rebuilt every 1350 ticks (`:786`), AutoAttack plan every 1350 ticks (`:791`); both
default off (`ai/KM_AISetup.pas:66-68`).

**Position (Int).** Fields: point+direction, group type (melee/anti-horse/ranged/mounted), `Radius`, type
front/back line (`KM_AIDefensePos.pas:92-110`). Auto-defend radius is 25 (`KM_AIGeneral.pas:582`). Formation per group
type: 9 men, 3 per row by default (`KM_AIDefensePos.pas:223-224`). List order = priority: first defined is filled first
(`:485`).

**Detection and response (Obs).** The AI does not scan for enemies itself. Response is event-driven
(`RetaliateAgainstThreat`, `KM_AIGeneral.pas:720-750`):

| Rule | Detail |
|---|---|
| Trigger | own unit attacked by a warrior, or own house attacked (`KM_AI.pas:335-376, 397-461`); attacker must be a warrior (a recruit in a tower is ignored, `:433`); a victim that is a warrior also orders its own group to attack the attacker if that group is not already fighting and can reach it (`:444-456`) |
| Who responds | every group that holds a defence position, is idle or still walking to its position, and is not in a fight/with offenders (`IsIdleToAI`, `KM_UnitGroup.pas:1218-1230`) |
| Distance test | attacker within `Radius` of the group's current position (diagonal metric: long axis + 0.41 short axis, `common/KM_Points.pas:273-284`), not of the defence point and not of the victim |
| Order | `OrderAttackUnit(attacker)`: no count, strength or proportion check; all qualifying groups go |
| Groups without a position | do nothing (`:731` todo comment) |
| Allies | `DefendAllies` (default off) lets other AIs retaliate for a human ally the same way (`KM_AI.pas:343-346`) |
| Own sight | separately, each warrior's own enemy scan (every 6 ticks when not fighting, `units/KM_UnitWarrior.pas:1110-1116`; melee AI units also check enemies passing by; `AutoAttackRange`=4, `KM_AISetup.pas:82`) makes a group engage what comes close (see `combat-warrior.md`) |

**Pursuit (Obs/Int).** The order has no leash. Melee: the group re-paths to the target (every step within 4 tiles,
every n-th step further, `KM_UnitGroup.pas:1086-1093`) until the target and its group are dead (`:1078-1081`);
ranged: walks into range and shoots only that target (`:1041-1073`). The only distance rule is on the position side:
a group fighting or ordered to attack whose position is more than `Radius` from the defence point is dropped from the
position (`KM_AIDefensePos.pas:196-200`, 27-tick cycle).

**Return (Obs).** There is no explicit "return" order. After the fight the group is idle without a position;
`CheckArmy` (`KM_AIGeneral.pas:329-340`) calls `FindPlaceForGroup(... closest=True)`: the nearest free position of the
group's type, or a position whose group has fewer than 9 men and accepts only groups of exactly one man
(`KM_AIDefensePos.pas:177-189, 334-374`). A group that kept its position gets the walk order repeated each cycle when
idle (`:204-207`). So a group may end up at another position than it left.

**Restock and linking (Int).** Surplus groups cannot join a full position. `AI_LINK_IDLE = False`
(`KM_AIGeneral.pas:79`), so idle groups are never merged. A trained warrior reports in and takes the first free
position of its type (not the closest, `AI_FILL_CLOSEST_EQUIPPED = False`, `:764-768`), appended to an existing group by
link or split (`KM_AIDefensePos.pas:377-390`). Defence slots are re-sorted each cycle: an empty slot steals the group of
a lower slot of the same type (`:485-494`).

**Training (Obs).** `CheckArmyCount` (`KM_AIGeneral.pas:195-302`): demand = per position, 9 minus current men (or 9 if
empty), per group type; minus warriors already equipped but still walking out of the barracks. Each barracks picks a
random group type with demand (`KaMRandom(4)`, up to 10 tries), then tries units in fixed order: melee sword, axe,
militia; anti-horse pike, lance; ranged crossbow, bow; mounted knight, scout (`KM_Defaults.pas:701-705`), while
`EquipWarrior` succeeds. Rate gate: one iron soldier per 500 ticks, one leather per 1000 (`KM_AISetup.pas:73-74`);
`MaxSoldiers` caps total. Hungry groups not in a fight get a food order (`KM_AIGeneral.pas:321-327`).

**Advanced AI (Int, skimmed).** Same shape with different numbers: cycle `tick mod 27 = owner`
(`newAI/KM_ArmyManagement.pas:552`), position update every 135 ticks (`KM_ArmyDefence.pas:510, 515`), a defence group
that is fighting or has an attack order is released at once (no radius test, `:180-184`), no `RetaliateAgainstThreat`
("too CPU demanding", `KM_AI.pas:359-362, 427-430`); defence status ratio feeds attack decisions.

## Q2. Attacks

**Source (Int).** Classic attacks are map-script data (`Attacks` list: type once/repeating, delay in ticks, `TotalMen`,
group amounts or random groups, target, custom point, `Range` unused: `KM_AIAttacks.pas:13-26, 83`) or one synthetic
repeating attack when `AutoAttack` is on (`KM_AIGeneral.pas:480-514`: target closest building from start position,
`TotalMen = avg group size * backline positions / 2`, random groups).

**Assembly (Obs).** `CheckAttacks` (`KM_AIGeneral.pas:365-477`), every 27 ticks:

1. Pool = idle groups with no defence position, plus groups on back-line positions, lowest priority first. Front-line
   groups are never taken.
2. `CanOccur` (`KM_AIAttacks.pas:62-81`): not yet done (or repeating), `tick >= Delay`, men in the pool of the needed
   types >= `TotalMen`, enough groups per type.
3. Fixed amounts: take the first n groups of each type, then add more of those types until `TotalMen`; random mode: one
   group of each type in rotation until `TotalMen`. Whole groups only, so the total can exceed `TotalMen`.
4. One attack per pass, pool recomputed, at most 10 passes (`:397-476`).

**Target (Obs).** Per group, evaluated at launch (`OrderAttack`, `:681-717`): closest enemy unit from the group;
closest enemy house (any type incl. unfinished) from the group or from the start position; or a custom tile (house
there, else unit, else walk). House beats unit. Distance by house cells, nearest enemy hand wins
(`hands/KM_HandsCollection.pas:523-567`). Single target for the whole group, no re-targeting by the general: the group
walks and fights by its own rules; melee kills its target and its group.

**After.** No victory or loss handling: no retreat, no strength check, no reinforcement wave logic. A group whose
target died is idle without position and returns to the pool; a repeating attack launches again when `TotalMen` are
available again, otherwise the group takes a free defence position via `CheckArmy`.

**Advanced AI (Int, skimmed).** Attacks become a "company" of squads (`newAI/KM_ArmyAttack.pas:583-716`): every cycle
it rescans houses and enemy soldiers in a radius, picks primary targets from barracks, store, school, townhall
(`:156`), destroys watch towers and those houses when in range (`:158`), else closest group, else closest unit/house;
squads walk in stages and wait until all are in place (`SquadsInPosition`); target change delay ~350-416 ticks
(`KM_AIParameters.pas:231, 412`). Skimmed: whether it is used by shipped maps was not checked.

## Q3. Exploitable weaknesses

| Weakness | Evidence | Tag |
|---|---|---|
| **Single-unit baiting confirmed.** One warrior (archer) hitting any unit or house from inside a group's radius makes every position group within `Radius` of the attacker chase it. Developers kept this (the check is on the attacker, not the victim) and noted that the alternative sends too many groups against one archer | `KM_AIGeneral.pas:739-747` | Obs |
| Retaliation is not proportional: no comparison of attacker and responder strength | `:733-749` | Obs |
| Pursuit has no leash; a group drawn beyond `Radius` loses its position and later takes any free one, leaving the line open | `KM_UnitGroup.pas:1078-1093`, `KM_AIDefensePos.pas:196-200` | Obs |
| Pursuers walk under towers and archers: target is the attacker only, no danger evaluation | `:720-750` | Obs |
| Groups without a position (idle, surplus, new) ignore all threats, even adjacent | `:731` | Obs |
| Idle groups are never merged (`AI_LINK_IDLE False`), splits stay | `:79` | Obs |
| Kills trigger retraining of exactly the missing men; the supply is paced (500/1000 ticks), so sustained trickle kills starve it | `:195-302`, `KM_AISetup.pas:73-74` | Obs |
| Attack needs `TotalMen` idle/back-line men; killing back-line men delays or stops attacks. Front line never attacks | `:407-426` | Obs |
| Attack targets fixed at launch; closest-house targeting can send groups through a strong defence | `:681-717` | Obs |
| Slow reaction cycle: 27 ticks per decision; position check only every 27 ticks | `:794` | Obs |
| Peacetime freezes defence, attack and training | `:218, :331, :395` | Obs |

**What the AI reads that a human cannot.** No fog-of-war or visibility check anywhere in `ai/` (grep for
`Revealed`, `CheckRevelation`, `fog`: no matches). Target search iterates all enemy houses and units globally
(`hands/KM_HandsCollection.pas:523-567`, `KM_AIGeneral.pas:693-695`), including unfinished houses. Advanced AI also reads
influence maps and an army evaluation of the whole map (`newAI/KM_ArmyAttack.pas:627-628`, `KM_ArmyManagement.pas:297`).
The classic AI needs no sight because it responds to events and its targets are global; the target search picks even
units it has never seen (Int, inferred from absence of any visibility test). Food cheat: with `AutoBuild` only hungry
members are fed (`KM_AIGeneral.pas:325`).

## Design hints (for the ADR, not a spec)

- Proportional response: compare strength of attacker (and its group) with the groups that would respond; send the
  minimum, keep the rest in position.
- Leash: end pursuit at a distance from the defence point (Remake has `Radius` but applies it only to release the
  position), and return to the same position (Remake does not).
- Respond to an attacker only if the response group does not enter tower/archer range without advantage; ignore a lone
  archer outside the radius that shoots into it, or answer with ranged units only.
- Neighbour support: Remake has none except `DefendAllies` for allied AI.
