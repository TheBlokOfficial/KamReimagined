# Enemy AI

Design note for phase 5, from [deviation #10](deviations.md#d10) (accepted) and the research
[ai-mission-settings.md](../research/kam-remake/ai-mission-settings.md) and
[ai-army-behaviour.md](../research/kam-remake/ai-army-behaviour.md), the code map
[ai-recon/code-map.md](ai-recon/code-map.md) (pinned to `24fb8e5`) and [fog-of-war.md](fog-of-war.md). Tags:
**Observable** (the player sees it) and **Internal** (how we build it). Remake numbers are r16397 behaviour.

## What the player sees

**One computer player, no difficulty levels (Observable).** Every computer hand runs the same AI. Its posture comes
from mission data: whether it builds a town, how it trains, which defence positions it holds and which attacks it
launches when, with what and on what. TSK and TPR missions get all of it from their `SET_AI_*` commands, so their
course stays as in Remake. There are no difficulty levels and no difficulty-dependent tactics (Remake's levels are a
Remake addition and are dead as shipped in r16397: [campaign-scripts-difficulty.md](../research/kam-remake/campaign-scripts-difficulty.md)).

**Kept from Remake (Observable).** Pinned by scenarios with the research numbers:

- reaction cycle: each AI hand decides once per 27 ticks, staggered by hand (`(tick + hand) % 27 == 0`);
- defence positions: list order is fill priority; an idle group takes the closest free position of its group type, a
  newly equipped warrior the first free one by list order; a position is restocked up to its `TROUP_PARAM` size;
- attacks: firing rule (`tick >= COUNTER`, enough men of the needed types in the pool, enough groups per type), the
  pool (idle groups without position, then back-line groups lowest priority first; front line never attacks), whole
  groups only, `TAKEALL` round-robin, once/repeating, at most one attack per pass and 10 passes per cycle;
- targets: 0 closest enemy unit to the group, 1 closest enemy house to the group, 2 closest enemy house to the start
  position, 3 house or unit at `POSITION`, else a walk there; house beats unit; allies never targeted;
- training: demand per group type from position shortfalls, a random type with demand per barracks, units in
  `ARMY_TYPE` order, `EQUIP_RATE_IRON`/`LEATHER` gates (500/1000 ticks by default), `MAX_SOLDIER` cap; recruits only
  after `RECRUT_COUNT`, up to `RECRUTS` per barracks; school queue up to 2;
- `NO_BUILD`: no house, road or field plans; citizen training, auto repair, army supply and group feeding still run;
- hungry groups not in a fight get a feed order.

**Smarter tactics, deviations of #10 (Observable).** Only the orders change; unit and group mechanics stay as Remake
([#50](deviations.md#d50)). Each item is listed under #10 when the ADR is accepted.

| # | Remake | Here |
|---|---|---|
| T1 Proportional response | every positioned group whose radius holds the attacker attacks it, no strength check | the AI sends the closest positioned groups, in position-priority order, until their strength reaches `responseRatio` times the threat's; the rest hold |
| T2 Leash and return | pursuit has no leash; the group loses its position beyond the radius and later takes any free one | a responding group that gets farther than `leashRadius` from its defence point, or whose target leaves that zone, is ordered back; it returns to the same position, which stays reserved for it |
| T3 No walking into fire | pursuers walk under towers and archers | a melee response is not sent when its route end lies inside the known range of enemy towers or ranged groups unless own strength reaches `assaultRatio` times the threat including them; a lone ranged attacker outside the zone is answered by own ranged groups only, else ignored |
| T4 Neighbour support | none (only `DEFEND_ALLIES` for allied AI) | groups of other positions within `supportRadius` of the threatened point count for T1 |
| T5 Groups without a position | ignore every threat, even adjacent | an idle group without position responds to a threat inside `supportRadius` of itself, under T1 to T3 |
| T6 Fog | targets searched over the whole map | targets come from what the hand knows (see Fog), unless the mission lets the AI ignore fog |

So one archer can no longer bait a whole defence line: the threat is weak (T1), the zone is small (T2), and a lone
archer gets ranged answers or none (T3). The tactics numbers live in `assets_src/ai/tactics.json` (game data, not
code); their start values are a `TODO` for the first T-slice, tuned by the owner in game. Strength of a group is the
sum over living members of a per-unit-type `aiStrength` value in the same file (`TODO`: derive from attack, defence
and hit points of `units.json`).

**Attack with no known target (Observable, only when fog binds the AI).** Remake counts the attack as fired and sends
nobody. Here the attack does not fire until a target is known, so a once-attack is not lost to fog.

## Where the AI runs

**Inside the tick, as a sim system (Internal).** A new slot 15c *AI* after triggers runs the decisions of the AI hands
whose cycle is due, on the settled state of tick T. Its commands go to a per-hand outbox in `AiState` and apply at step
11 of tick T+1, after that hand's external commands, through the same validation as a human's. Everything the AI does
is a `sim::Command`; it calls no system internals.

| Concern | Inside the tick (chosen) | Module beside the tick (rejected) |
|---|---|---|
| Lockstep | every peer runs the same sim, so AI output is identical with nothing sent | every peer must run the AI at the same boundary; a second hash to compare |
| Replay | the log holds external commands only; the replay re-runs the AI | the log must hold AI commands, and the replay must not run the AI, or commands double |
| Save | one world archive and one hash with the `AiState` block | a second saved block beside the world, its own versioning and hash combination |
| Tests | scenarios run the AI with no driver change | the scenario driver and `GameSession` must both call it |
| Boundary | not enforced by CMake; enforced by the read rule below | enforced by CMake deps |

The tick time cost is bounded by the stagger: one hand's full pass per tick on average over 27 hands. The ADR amends
[sim.md](../architecture/sim.md): the tick gains an AI phase (15c), the AI reads the tick's events like triggers do
(the list is complete at 15c), and AI commands bypass the command log; `game-map.md`'s proposed `ai` module is
dropped.

**Read rule (Internal).** AI code lives in `src/sim/src/ai/` with headers `kr/sim/ai_*.hpp`, and reads the world only
through `AiView`: own hand state unrestricted, other hands through the fog queries (see Fog). It writes only `AiState`
and its outbox. This keeps a later move to a separate library possible.

**Which hands (Internal).** `content` sets `HandController::Ai` on every hand with `SET_AI_PLAYER` that is not the
local hand (`chooseLocalHand` already picks only `Human`). A hand without either stays passive. The existing AI hooks
apply then: `passingByRange100` gives AI melee units the passer-by attack of `AUTO_ATTACK_RANGE`, and
`acceptsGroupOrder` takes AI orders.

## State, save and hash

**`AiState` (Internal), owned by the AI system, one entry per AI hand**, a self-contained save block with a world
save version bump, saved and hashed:

| Part | Content | Changes |
|---|---|---|
| settings | start position, army type, flags (`noBuild`, `autoRepair`, `defendAllies`, `ignoreFog`), character (recruits, constructors, worker factor, recruit delay, equip rates, max soldiers, auto attack range, troop params per group type) | set once by `WorldBuilder` |
| defence positions | tile, direction, group type, radius, front/back, in list order; per position the assigned group (`EntityId`, generation-safe) and state `Holding` / `Responding` | every AI pass |
| attacks | the mission's attack records in order, each with a `fired` flag | on firing |
| supply | last iron and last leather equip tick | on equip |
| threats | known enemy attackers: unit id, tile, last tick seen, from attack events and visible enemies; dropped when dead or unseen for `threatMemoryTicks` | every AI pass |
| outbox | commands of the hand for the next tick | filled at 15c, emptied at step 11 |

Nothing is read from an earlier tick's events, so a load (which brings no events) changes no decision.

**Randomness (Internal).** A new append-only `RngDomain::Ai`, keyed by hand and tick with a salt per decision kind
(barracks type pick), as `sim.md` requires. Iteration over groups, units and houses by slot; ties by distance, then
position list order, then slot.

## Mission data

**Parsed by `content` (Internal)** into a per-hand `AiSetup` in `OriginalMap`, handed to `WorldBuilder`, then held in
`AiState` (part of the save, no runtime mission object). Tile coordinates follow the same 0-based convention as
`SET_GROUP`.

| Command | Handling |
|---|---|
| `SET_AI_PLAYER` | controller `Ai` (unless the local hand) |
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
wait for fog. Orders the AI sends obey the fog order rules like a human's (attack only known houses, walks into the
unknown accepted).

## Economy

**Army supply and citizens (Observable, all AI hands).** Barracks equip as in "Kept from Remake"; school training of
house workers for existing houses first, then serfs up to `serfsPerHouse * (houses + builders / 2)` with
`serfsPerHouse = 10 / WORKER_FACTOR`, builders up to `CONSTRUCTORS`, recruits after `RECRUT_COUNT` up to
`RECRUTS` per barracks; auto repair; feed orders. Weapon ware orders for army demand: `TODO`, Remake's Mayor army
demand is not researched.

**Town building (Observable, hands without `NO_BUILD`).** About 17 AI hands in TSK and TPR build (141 AI hands, 124
`NO_BUILD` lines). Remake's house count, ware flow and road rules (`CheckHouseCount`, `CheckWareFlow`,
`CheckRoadsCount`) are not researched: `TODO`, a research slice before the town-building slices. It uses the same
plan commands and `checkHousePlan` as the player.

## Tests

**Scenario vocabulary first ([ADR-0017](../decisions/0017-scenario-expectations.md)).** `players[].ai` makes the hand
an AI hand (replacing the reserved `controller` key) and mirrors `SET_AI_*`: `startPosition`, `armyType`, `noBuild`,
`autoRepair`, `ignoreFog`, `character`, `defence` (`at`, `facing`, `group` `melee|antiHorse|ranged|mounted`,
`radius`, `line` `front|back`), `attacks` (`type` `once|repeat`, `counter`, `total`, `troops`, `takeAll`, `target`
`unit|houseFromGroup|houseFromStart|position`, `position`). Expectations: `{ "hand": n, "aiPosition": i, "held": true }`
(a living group assigned and on its slots), `aiAttacksFired`, and the existing group, house and area checks.

**Critical tests.** Parser of the `SET_AI_*` block (defaults, carry-over after `COPY_AI_ATTACK`, the TPR typo);
determinism and save and load come with each AI scenario's common checks. Scenarios: positions filled by priority; an
attack fires at `COUNTER` and not before, with front line kept; target kinds 0 to 3; T1 to T5 cases including the
one-archer bait; equip gates at 500/1000 ticks.

## Slices

| # | Goal | Files (area) | Lines |
|---|---|---|---|
| S1 | AI hand holds its positions: controller from `SET_AI_PLAYER`, parse `SET_AI_DEFENSE`, `TROUP_PARAM`, start position; `AiState` with positions, save and hash; slot 15c, 27-tick stagger, outbox at step 11; fill rule; scenario `players[].ai.defence`, `aiPosition` | `content` import, `sim` ai, scenario parse | ~300 |
| S2 | Defence response with T2 leash and return to the same position; threats from attack events | `sim` ai | ~200 |
| S3 | Attacks: parse `SET_AI_ATTACK`/`COPY`/`CLEAR`, pool, firing, group selection, targets 0 to 3 through `AiView` (stubs); scenario `attacks`, `aiAttacksFired` | `content`, `sim` ai, scenario | ~300 |
| S4 | Army supply: rest of `SET_AI_CHARACTER`, barracks equip by demand, equip gates, army type, max soldiers, `RngDomain::Ai`, recruits, feeding | `content`, `sim` ai | ~250 |
| S5 | T1 and T4, T5: strength, proportional response, neighbour support, `tactics.json` | `sim` ai, `data`, `assets_src/ai` | ~200 |
| S6 | T3: tower and ranged danger, ranged-only answer to a lone archer | `sim` ai | ~200 |
| S7 | Fog: `AiView` on the fog queries, `ignoreFog` from mission data, attack waits for a known target | `sim` ai, `content` | ~150 |
| S8 | `NO_BUILD` economy: citizens, serfs, builders, auto repair (weapon orders after research) | `sim` ai | ~250 |
| S9+ | Town building, after its research | `sim` ai | `TODO` |

S1 is visible at once: campaign AI groups walk to their positions. S2 and S3 make them fight back and attack; S4
keeps them supplied. S7 follows fog slice S5 (`seenHouses`).

## Open questions for the owner

- **Ignore fog in campaigns.** One global setting for all imported TSK and TPR missions, or per mission?
  Recommendation: global, on.
- **Tactics numbers.** Leash, support and response radii and the strength ratios. Recommendation: start values in
  `tactics.json`, tuned by the owner in game after S5.
- **Groups without a position (T5).** Should they respond at all? Recommendation: yes, under T1 to T3.
- **Remake-only settings** `AUTO_ATTACK`, `AUTO_DEFEND`, `UNLIMITED_EQUIP`. Recommendation: not now; with the skirmish
  AI on procedural maps.
- **Attack with no known target.** Wait (here) or count as fired (Remake)? Recommendation: wait.
