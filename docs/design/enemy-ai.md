# Enemy AI

Design note for phase 5, from [deviation #10](deviations.md#d10) (accepted) and the research
[ai-mission-settings.md](../research/kam-remake/ai-mission-settings.md) and
[ai-army-behaviour.md](../research/kam-remake/ai-army-behaviour.md) and
[ai-town-building.md](../research/kam-remake/ai-town-building.md), the code map
[enemy-ai-recon/code-map.md](../recon/enemy-ai-recon/code-map.md) (pinned to `24fb8e5`) and [fog-of-war.md](fog-of-war.md). Tags:
**Observable** (the player sees it) and **Internal** (how we build it). Remake numbers are r16397 behaviour. Reviewed
in [reviews/enemy-ai-review.md](reviews/enemy-ai-review.md); decided in [ADR-0030](../decisions/0030-enemy-ai.md).

## What the player sees

**One computer player, no difficulty levels (Observable).** Every computer hand runs the same AI. Its posture comes
from mission data: whether it builds a town, how it trains, which defence positions it holds and which attacks it
launches when, with what and on what. TSK and TPR missions get all of it from their `SET_AI_*` commands, so their
course stays as in Remake. There are no difficulty levels and no difficulty-dependent tactics (Remake's levels are a
Remake addition and are dead as shipped in r16397: [campaign-scripts-difficulty.md](../research/kam-remake/campaign-scripts-difficulty.md)).

**Kept from Remake (Observable).** Pinned by scenarios with the research numbers:

- cadences: position filling, attacks and barracks equipping run once per 27 ticks per hand, staggered by hand
  (`(tick + hand) % 27 == 0`); the Mayor (citizens, repair, weapon orders, town building) runs once per 108 ticks per
  hand (`(tick + hand) % 108 == 27`); retaliation runs on the tick the hit is seen (see Where the AI runs);
- retaliation: a warrior hit by an enemy warrior makes its own group attack the attacker if that group is not fighting
  and can reach it; positioned groups whose radius holds the attacker attack it; an attacker that is not a warrior (a
  recruit in a tower) is ignored;
- defence positions: list order is fill priority; an idle group takes the closest free position of its group type, a
  newly equipped warrior the first free one by list order; each cycle an empty position takes the group of a lower
  position of the same type (re-sort); a position is restocked up to its `TROUP_PARAM` size, and a position below that
  size accepts only 1-man groups, which link into the holder whole (a larger idle group is never split:
  `KM_AIDefensePos.pas:177-189`, and the idle-link branch is off, `AI_LINK_IDLE = False`); `TROUP_PARAM` also sets the units per row,
  sent as `OrderGroupFormation`; a position whose group fights farther away than its radius is released (T2 replaces
  this for `Responding` groups only);
- distances: radius and closest-position tests use Remake's diagonal metric (long axis plus 0.41 times the short
  axis); closest targets use Remake's metric and order: squared Euclidean distance, per enemy hand the nearest unit
  (by tile) or house (by its position tile, sites included), then of those per-hand winners the nearest unit, or the
  house nearest by its nearest footprint cell; ties keep the earlier-created within a hand and the lower hand across;
- attacks: firing rule (`tick >= COUNTER`, enough men of the needed types in the pool, enough groups per type), the
  pool (idle groups without position, then back-line groups lowest priority first; front line never attacks), whole
  groups only, `TAKEALL` round-robin, once/repeating, at most one attack per pass and 10 passes per cycle;
- targets: 0 closest enemy unit to the group, 1 closest enemy house to the group, 2 closest enemy house to the start
  position, 3 house or unit at `POSITION`, else a walk there; house beats unit; allies never targeted;
- barracks equipping (see Economy): demand per group type from position shortfalls; per barracks up to 10 random
  draws of a group type until one has demand, units in `ARMY_TYPE` order, `EQUIP_RATE_IRON`/`LEATHER` gates
  (500/1000 ticks by default; in `ARMY_TYPE` 0 one shared clock, so both reset together), `MAX_SOLDIER` cap, never in
  peacetime;
- `NO_BUILD`: no house, road or field plans; citizen and recruit training, auto repair, weapon orders to existing
  workshops, barracks equipping and group feeding still run;
- hungry groups not in a fight get a feed order.

**Smarter tactics, deviations of #10 (Observable).** Only the orders change; unit and group mechanics stay as Remake
([#50](deviations.md#d50)). Each item is listed under #10 when the ADR is accepted.

| # | Remake | Here |
|---|---|---|
| T1 Proportional response | the victim's own group and every positioned group whose radius holds the attacker attack it, no strength check | the victim's own group answers first, then the closest positioned groups in position-priority order, until their strength reaches `responseRatio` times the threat's; the rest hold |
| T2 Leash and return | pursuit has no leash; the group loses its position beyond the radius and later takes any free one | a responding group that gets farther than `leashRadius` from its defence point, or whose target leaves that zone, is ordered back; it returns to the same position, which stays reserved for it |
| T3 No walking into fire | pursuers walk under towers and archers | a melee response, the victim's own group included, is not sent when its route end lies inside the known range of enemy towers or ranged groups unless own strength reaches `assaultRatio` times the threat including them; a lone ranged attacker outside the zone is answered by own ranged groups only, else ignored |
| T4 Neighbour support | none (only `DEFEND_ALLIES` for allied AI) | groups of other positions within `supportRadius` of the threatened point count for T1; `supportRadius` is measured from the threatened point, independent of the position's own radius |
| T5 Groups without a position | ignore every threat, even adjacent | an idle group without position responds to a threat inside `supportRadius` of itself, under T1 to T3 |
| T6 Fog | targets searched over the whole map | targets come from what the hand knows (see Fog), unless the mission lets the AI ignore fog |

So one archer can no longer bait a whole defence line: the threat is weak (T1), the zone is small (T2), and a lone
archer gets ranged answers or none (T3). In the campaigns almost every position has radius 1 (1005 of 1020
`SET_AI_DEFENSE` lines), so most baiting runs through the victim's own group; T1 and T3 govern that group too (open
question below, recommendation taken). A group still fights an attacker in melee contact through its own unit scans;
only its chase order goes through T3. T4 and T5 make near-passive radius-1 lines answer threats around them, a larger
change for the campaign than T1 to T3, kept small by the start values of `supportRadius`.

The tactics numbers live in `assets_src/ai/tactics.json` (game data, not code); their start values are a `TODO` for
the first T-slice, tuned by the owner in game. Strength of a group is the sum over living members of a strength
computed in fixed point from the unit type's attack, defence and hit points in `units.json`, with weights from
`tactics.json`, so it follows the unit stats without a second table.

**Leash and reservation (T2).** A melee group in a fight rejects AI orders (`acceptsGroupOrder`), and a pursuer can
pass `leashRadius` between cycles. So the leash of every `Responding` group is checked on each response pass and on
each cycle, and the return order is re-sent until it is accepted. A reserved position is not free for the re-sort
steal or for idle filling, and training demand counts the reserved group's men as present.

**Attack with no known target (Observable, only when fog binds the AI).** As in Remake, the attack counts as fired and
sends nobody: a once-attack that finds no target is consumed, a repeating one fires again on later cycles.

## Where the AI runs

**Superseded.** [ADR-0030](../decisions/0030-enemy-ai.md) replaced the in-tick design below: the AI is the `ai`
module's controller of a hand, run after `tick()`, reading `PlayerView` and issuing commands through `CommandSink`.
The rest of this section is kept as the record of the rejected option.

**Inside the tick, as a sim system (Internal).** A new slot 15c *AI* after triggers runs on the settled state of tick
T in three steps:

1. every tick, for every AI hand, it folds this tick's attack events against that hand into `AiState.threats`, since
   events are cleared each tick and a cycle tick would miss the other 26 (cost bounded by the events);
2. on a tick on which a hand got a new threat, it runs that hand's response pass (retaliation, T1 to T5, leash), at
   most one per hand per tick, so the AI reacts as fast as Remake's event-driven retaliation;
3. for the hands whose 27-tick or 108-tick cycle is due, it runs filling, attacks, equipping and the Mayor.

Its commands go to a per-hand outbox in `AiState` and apply at step 11 of tick T+1, after that hand's external
commands, through the same validation as a human's, so they act from T+2: the same latency a human gets. Everything
the AI does is a `sim::Command`; it calls no system internals.

| Concern | Inside the tick (chosen) | Module beside the tick (rejected) |
|---|---|---|
| Lockstep | every peer runs the same sim, so AI output is identical with nothing sent | every peer must run the AI at the same boundary; a second hash to compare |
| Replay | the log holds external commands only; the replay re-runs the AI | the log must hold AI commands, and the replay must not run the AI, or commands double |
| Save | one world archive and one hash with the `AiState` block | a second saved block beside the world, its own versioning and hash combination |
| Tests | scenarios run the AI with no driver change | the scenario driver and `GameSession` must both call it |
| Boundary | not enforced by CMake; enforced by the read rule below | enforced by CMake deps |

The tick time cost is bounded by the stagger: with at most 27 hands, at most one hand's cycle pass per tick. A pass
scans the unit pool for visible enemies, searches closest targets only when an attack fires, and checks positions
against threats; no spatial index is needed on 1024×1024. Steps 1 and 2 are bounded by attack events. Pathfinding
(`canGroupWalkTo`) runs only for the chosen responders, never per candidate. Town building plan searches are bounded
by a radius around the seed houses and a cap on tiles per pass. The ADR amends [sim.md](../architecture/sim.md): the
tick gains an AI phase (15c), the AI reads the tick's events like triggers do (the list is complete at 15c), and AI
commands bypass the command log; `game-map.md`'s proposed `ai` module is dropped.

**Read rule (Internal).** AI code lives in `src/sim/src/ai/` with headers `kr/sim/ai_*.hpp`, and reads the world only
through `AiView`: own hand state unrestricted, other hands through the fog queries (see Fog). It writes only `AiState`
and its outbox. This keeps a later move to a separate library possible. A check script in `tools/` rejects any include
of `world.hpp` under `src/sim/src/ai/`, so the rule is enforced and not only a convention.

**Which hands (Internal).** The match setup carries the set of human-controlled hands. `WorldBuilder` sets
`HandController::Ai` on every `SET_AI_PLAYER` hand outside that set, and `chooseLocalHand` picks from that set. So every
lockstep peer and a replay viewer of another hand build the same controllers. Controllers are already saved and hashed
in `HandSettings`. A hand with neither stays passive. The existing AI hooks apply then: `passingByRange100` gives AI
melee units the passer-by attack of `AUTO_ATTACK_RANGE`, and `acceptsGroupOrder` takes AI orders.

## State, save and hash

**`AiState` (Internal), owned by the AI system, one entry per AI hand**, a self-contained save block with a world
save version bump, saved and hashed:

| Part | Content | Changes |
|---|---|---|
| settings | start position, army type, flags (`noBuild`, `autoRepair`, `defendAllies`, `ignoreFog`), character (recruits, constructors, worker factor, recruit delay, equip rates, max soldiers, auto attack range, troop params per group type) | set once by `WorldBuilder` |
| defence positions | tile, direction, group type, radius, front/back, in list order; per position the assigned group (`EntityId`, generation-safe) and state `Holding` / `Responding` (reserved) | every AI pass |
| attacks | the mission's attack records in order, each with a `fired` flag | on firing |
| supply | last iron and last leather equip tick (one shared clock in `ARMY_TYPE` 0) | on equip |
| threats | known enemy attackers: unit id, tile, last tick seen, from attack events (folded every tick) and visible enemies; dropped when dead or unseen for `threatMemoryTicks` | every tick |
| outbox | commands of the hand for the next tick | filled at 15c, emptied at step 11 |

Nothing is read from an earlier tick's events, so a load (which brings no events) changes no decision.

**Randomness (Internal).** A new append-only `RngDomain::Ai`, as `sim.md` requires. The subject of the barracks type
pick is the barracks house slot, so two barracks of one hand draw differently on the same tick; its up to 10 draws
are sequential from that one stream (Remake's rejection rule, kept as an observable training pace). Town building
draws (seed houses, farm bids) use the same domain with the hand as subject. Iteration over groups, units and houses
by slot; ties by distance, then position list order, then slot.

**Distance (Internal).** One sim function gives the diagonal metric in integers: `max * 100 + min * 41` of the axis
differences, compared with `radius * 100`. Radius, closest-position, closest-target and support tests all call it.

## Mission data

**Parsed by `content` (Internal)** into a per-hand `AiSetup` in `OriginalMap`, handed to `WorldBuilder`, then held in
`AiState` (part of the save, no runtime mission object). Tile coordinates follow the same 0-based convention as
`SET_GROUP`.

| Command | Handling |
|---|---|
| `SET_AI_PLAYER` | controller `Ai` unless the hand is in the match's human set |
| `SET_AI_START_POSITION`, `SET_AI_ARMY_TYPE`, `SET_AI_NO_BUILD`, `SET_AI_AUTO_REPAIR`, `SET_AI_DEFEND_ALLIES` | settings; out-of-range values ignored as Remake |
| `SET_AI_CHARACTER` `RECRUTS`, `CONSTRUCTORS`, `WORKER_FACTOR`, `RECRUT_COUNT`, `EQUIP_RATE_IRON`, `EQUIP_RATE_LEATHER`, `EQUIP_RATE`, `MAX_SOLDIER`, `AUTO_ATTACK_RANGE`, `TROUP_PARAM` | character; Remake defaults when absent |
| `SET_AI_DEFENSE` | appended position; group type outside 0..3 skipped (the TPR typo) |
| `SET_AI_ATTACK` fields, `COPY_AI_ATTACK`, `CLEAR_AI_ATTACK` | pending record; `COPY` stores it without reset, so fields carry to the next attack |
| `TOWN_DEFENSE`, `ATTACK_FACTOR`, attack `RANGE` | dead in Remake: not stored |
| `SET_AI_AUTO_ATTACK`, `SET_AI_AUTO_DEFEND`, `SET_AI_UNLIMITED_EQUIP` | unused by TSK and TPR: not supported until the skirmish AI |

**Ignore-fog flag (Observable).** Not a `.dat` command: a match setting from mission data, on for imported TSK and TPR
missions, off elsewhere (#12 direction). The AI economy start-up of the campaign scripts (ware distribution, blocked
wares, random AI hunger: patterns P2 and P3 of the scripts research) comes through the mission events format, not here.

## Fog

**`AiView` (Internal).** Enemy units are known when they stand on a tile visible to the hand; enemy houses when visible
or in the fog memory `seenHouses`; terrain through the player view of terrain. With `ignoreFog` all are known. Own and
allied state is read live. Until fog lands in `sim`, the fog queries are the always-true stubs, so AI slices do not
wait for fog.

**One knowledge query (Internal).** `knowsHouse(hand, house)` and `knowsUnit(hand, unit)` are one sim query that both
`AiView` and the fog order rules call; both are true for a hand with `ignoreFog`. So the AI's orders obey the fog order
rules like a human's (attack only known houses, walks into the unknown accepted), and an `ignoreFog` campaign AI's
house attacks stay house attacks instead of turning into walks (194 of 265 campaign attacks target houses). The fog
note's order table gains this exception.

**Attack events through fog (open, decided in the S7 brief).** An archer shooting from a tile the victim's hand cannot
see creates an event naming the attacker. Either the threat records the tile only and the attacker is resolved
through `AiView`, answered by a walk towards the tile while unseen, or the leak is accepted because the player also
sees arrows land. It matters only for AI hands without `ignoreFog`.

## Economy

From [ai-town-building.md](../research/kam-remake/ai-town-building.md); its Observable findings are the spec.

**What the campaign needs.** Only 10 of 69 AI hands in TSK and 7 of 72 in TPR may build (no `NO_BUILD`), and the
inspected ones (TSK17, TPR13) define no houses, so they cannot place any plan. Campaign AI mostly trains and equips
from fixed stock and scripts. So army supply comes first and is faithful; town building comes last, in stages.

**Barracks equipping (Observable, all AI hands, 27-tick cycle).** Never in peacetime; stops at `MAX_SOLDIER`. Demand
per group type is the missing members of defence-position groups, minus soldiers equipped but still walking out of the
barracks. Per barracks a random group type with demand (up to 10 draws) is trained from `Sword, Axe, Militia` /
`Pike, Lance` / `Crossbow, Bow` / `Knight, Scout` as stock allows, looping while demand and the equip timer allow. The
timer allows one iron batch per `EQUIP_RATE_IRON` ticks (500) and one leather batch per `EQUIP_RATE_LEATHER` (1000),
one shared timer in `ARMY_TYPE` 0, reset only after an actual equip. Equipping uses barracks stock; demand is
recomputed from live groups, so losses refill with no queue state.

**Mayor (Observable, all AI hands, 108-tick cycle).** In order: auto repair, citizen training, army demand, weapon
orders, then, only without `NO_BUILD`, house count, ware flow and roads.

- Citizens: school queue up to 2 units per school, filled in order with house workers for existing houses (not
  barracks), serfs up to `round(serfsPerHouse * (houses + builders / 2))` with `serfsPerHouse = 10 / WORKER_FACTOR`,
  builders up to `CONSTRUCTORS`, then recruits after `RECRUT_COUNT`'s delay. Recruits needed: in peacetime what the
  weapon stock can equip, after it `RECRUTS` per barracks. Serfs, builders and recruits are trained only while gold
  production exceeds 1 unit or gold stock exceeds 20.
- Army demand: the required troops of unfilled defence positions per group type, as ratios. Weapons per minute are the
  ratio times `warriorsPerMinute = clamp(600 / EQUIP_RATE, 0.1, 6)` of iron and of leather (defaults: 1.2 iron, 0.6
  leather), summed in `ARMY_TYPE` 3. `ARMY_TYPE` picks the wares (leather: shield, leather armour, axe, lance, bow,
  horse; iron: iron shield and armour, sword, pike, crossbow, horse). With no iron mine built or planned, the leather
  rate gains the iron rate; in `ARMY_TYPE` 0 leather is 0 while iron is produced; a blocked unit type gets ratio 0, and
  a blocked partner type in a mixed mode doubles the other's ratio.
- Weapon orders: a smithy or workshop with no outstanding order gets `round(ratio * 8)` of each of its wares, and is
  re-ordered once all its counters reach 0. A `NO_BUILD` hand therefore grows its army only from stored weapons,
  map-placed workshops and scripts.

**Town building (Observable, hands without `NO_BUILD`).** The same plan commands and `checkHousePlan` as the player.

- Plan cap: a new house plan only while houses in progress are at most `ceil(CONSTRUCTORS / 4)` (default 2), so one
  more can slip in.
- Choice: each pass rebuilds an advice list in fixed steps and tries its head; a placed house is taken and the list
  rebuilt, a failed one dropped. Core first: the single most lacking of Store, School, Inn (one per 80 citizens),
  Barracks (after the first weapon exists) and a tower per barracks, so in practice Store, then School, then Inn,
  Barracks and towers. Nothing past Core is built before a School stands. Then Materials (quarry, woodcutters,
  sawmill against fixed wood and stone needs; the pass stops while stone or wood production is below 0.5), Gold (once
  a barracks exists), Food (sausages skipped for an iron army) and Weaponry (the lowest missing link of each needed
  weapon chain); a blocked house brings the house that unlocks it.
- Placement: next to seed houses by type (Remake's seed table in the research), within 32 tiles of a seed; quarries
  next to stone, mines next to ore, woodcutters near trees; anything failing its rule goes next to any house. Fish,
  market, town hall and siege workshop are never built.
- Roads and fields: the road runs from the door to the nearest house over walkable ground and the plan is dropped if
  there is no route or it is longer than 150 tiles; the tile below the door always gets a road. Farms get up to 16 and
  vineyards 10 field plans around the house, nearest rows first. A second Store gets a road block around it.
- Ware flow: each Store refuses timber, stone and gold above 50, and refuses a raw ware once the house that uses it
  exists. Pigs and skins are never refused.
- Later stages: watch towers (once the town is finished, on spots every 7 tiles along defence lines) and road
  shortcuts where serfs and citizens walk. Broken plans are never repaired and houses never closed, as Remake.
- Not researched (`TODO` before the town placement slice): Remake's planner scoring among candidates, its AI plan
  check and `WOOD_BLOCK_RAD`. Until then a candidate is scored by distance to its seeds (open question below).

## Tests

**Scenario vocabulary first ([ADR-0017](../decisions/0017-scenario-expectations.md)).** `players[].ai` makes the hand
an AI hand (replacing the reserved `controller` key) and mirrors `SET_AI_*`: `startPosition`, `armyType`, `noBuild`,
`autoRepair`, `ignoreFog`, `character`, `defence` (`at`, `facing`, `group` `melee|antiHorse|ranged|mounted`,
`radius`, `line` `front|back`), `attacks` (`type` `once|repeat`, `counter`, `total`, `troops`, `takeAll`, `target`
`unit|houseFromGroup|houseFromStart|position`, `position`). Expectations: `{ "hand": n, "aiPosition": i, "held": true }`
(a living group assigned and on its slots), `aiAttacksFired`, and the existing group, house and area checks.

**Critical tests.** Parser of the `SET_AI_*` block (defaults, carry-over after `COPY_AI_ATTACK`, the TPR typo, a
`SET_AI_PLAYER` hand parameter out of range meaning the current hand); determinism and save and load come with each AI
scenario's common checks, and one case saves at T with a non-empty outbox, loads and compares hashes for 50 ticks.
Scenarios: a position fills on the hand's cycle tick and not one tick earlier; positions filled by priority; a new
warrior goes to the first free position, not the closest; the radius boundary of the distance metric; an attack fires
at `COUNTER` and not before, with front line kept; `TAKEALL` overshooting `TOTAL` with whole groups; target kinds 0 to
3; T1 to T5 cases including the one-archer bait at a radius-1 position (one group answers, the rest hold); a responding
group returns to its own position after the attacker leaves the zone; melee not chasing into tower range below
`assaultRatio`; equip gates at 500/1000 ticks and `ARMY_TYPE` 0 resetting both clocks; a hungry idle group gets a feed
order; a once-attack with no known target is consumed; the Mayor on its 108-tick cycle, the plan cap and
nothing past Core before a School.

## Slices

The slice list with goals, files and line estimates is in [ADR-0030](../decisions/0030-enemy-ai.md). S1a and S1b merge
back to back, so campaign AI groups walk to their positions from the start; then response, attacks and army supply,
then the tactics, fog, the Mayor and, last, town building.

## Open questions for the owner

- **Ignore fog in campaigns.** One global setting for all imported TSK and TPR missions, or per mission?
  Recommendation: global, on.
- **Tactics numbers.** Leash, support and response radii and the strength ratios. Recommendation: start values in
  `tactics.json`, tuned by the owner in game after S5.
- **The victim's own group.** Do T1 and T3 also govern the group of a hit warrior, which Remake always sends after the
  attacker? Recommendation, taken: yes; the group still fights in melee contact, its chase goes through T3.
- **Groups without a position (T5).** Should they respond at all? Recommendation: yes, under T1 to T3.
- **Town placement scoring.** Remake's planner scoring among candidate spots is not researched and concerns few
  campaign hands. Recommendation: score by distance to the seed houses, and log it under #10 if the spots differ
  visibly from Remake's.
- **Remake-only settings** `AUTO_ATTACK`, `AUTO_DEFEND`, `UNLIMITED_EQUIP`. Recommendation: not now; with the skirmish
  AI on procedural maps.
- **Attack with no known target.** Settled: counts as fired, as in Remake (a once-attack is consumed). Target metric
  and order also follow Remake (see the attack rules above).
