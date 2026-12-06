# Review: enemy AI design note

**Target.** [enemy-ai.md](../enemy-ai.md) (phase 5), against deviation [#10](../deviations.md#d10) (direction fixed by
the owner) and [#50](../deviations.md#d50), the research
[ai-mission-settings.md](../../research/kam-remake/ai-mission-settings.md) and
[ai-army-behaviour.md](../../research/kam-remake/ai-army-behaviour.md), the code map
[enemy-ai-recon/code-map.md](../../recon/enemy-ai-recon/code-map.md), [fog-of-war.md](../fog-of-war.md), [sim.md](../../architecture/sim.md),
[overview.md](../../architecture/overview.md) and [game-map.md](../../architecture/game-map.md), and our code only where
the note makes a claim about it. Remake's code was not read. Owner facts not reopened: no difficulty levels; #10's
direction (one AI, posture from mission data, smarter tactics, same unit and group mechanics).

**Verdict: approve with changes.** Running the AI inside the tick is the right call and the state, save, hash and
command path are sound. Four points must change before the ADR. The threat list misses the attack events of 26 of
every 27 ticks (F1). The `ignoreFog` flag does not reach the order rules, so campaign house attacks would become
walks (F2). Remake's retaliation is immediate and also orders the victim's own group, and campaign positions have
radius 1. The note moves the response to the 27-tick cycle and leaves out the victim's group, which is the main way
one archer baits a group in the campaigns (F3, F4). Controllers keyed on "the local hand" break in multiplayer and do
not match the build order in `match_assembly.cpp` (F5). S1 is too big for one slice (F6).

## Verified claims

- `acceptsGroupOrder` rejects AI orders for a melee group in a fight (`src/sim/include/kr/sim/group_order_gate.hpp:25-28`):
  correct, and it matters for the leash (F7).
- `chooseLocalHand` picks among `Human` hands after the world is built (`src/content/src/match_assembly.cpp:100-101`,
  `src/game/src/shell.cpp:589-592`). The note's "every `SET_AI_PLAYER` hand that is not the local hand" needs the local
  hand before the build (F5).
- `sim.md:45-48` says the tick has no AI phase and lists three AI constraints. The note satisfies all three in a
  stronger form: the AI runs at a fixed slot on every peer, its commands go under its hand, and its state is saved and
  hashed. Rewriting `sim.md:45-46` and the event rule at `sim.md:151-153` ("only triggers read events") is needed and
  is announced.
- The outbox is needed, not just a matter of taste. `GameSession::simulateTick` logs `pendingCommands()` before
  `tick()` (code map §1, `game_session.cpp:72`). If AI commands went into `m_pending` at 15c, the log would record
  them and a replay would run them twice.

## Where the AI runs: inside the tick (keep)

| Criterion | Judgement |
|---|---|
| Lockstep | Inside wins. Nothing is sent and no second hash is needed. Beside the tick, every peer would need the same call boundary, and a pause or save between `beforeTick` calls would be a desync risk |
| Replays | Inside wins. The log stays external-only. A replay breaks when AI code changes, but the same holds for any sim change, so nothing new |
| Saves | Inside wins: one archive, and the outbox is saved with `AiState`, so a save between T and T+1 keeps the pending AI orders |
| Testability | Inside wins. Scenarios and real-mission determinism runs exercise the AI with no driver change |
| Modularity | Beside wins on paper (CMake-enforced). The read rule plus a cheap enforcement (F13) closes most of the gap. `overview.md:47` already lists AI under `sim` |
| Cost | Fine. See "Cost on 1024×1024" below |

The `game-map.md` proposal of an `ai` module (`game-map.md:16, 65-76`) is dropped by the ADR. Its reason (sim must not
know the AI) is answered by the read rule.

## Elements

| Element | Kind | Verdict | Pin with a test / note |
|---|---|---|---|
| One AI, no difficulty levels | Observable (owner) | keep | the deviations.md #10 text still says "Siła taktyki zależy od poziomu trudności" (F12) |
| 27-tick staggered cycle `(tick+hand)%27` | Observable | keep for filling, attacks and training; not for the response (F3) | scenario: a position fills on the hand's cycle tick and not one tick earlier |
| Defence fill: list priority, closest free for idle, first free for newly equipped, restock to `TROUP_PARAM` | Observable | keep; complete it (F9) | positions filled by priority; a new warrior goes to the first free position, not the closest |
| Attack firing, pool, whole groups, `TAKEALL`, once/repeat, 1 per pass, 10 passes | Observable | keep | attack fires at `COUNTER` and not before; front line stays; `TAKEALL` overshoot of `TOTAL` with whole groups |
| Targets 0–3, house beats unit, allies never | Observable | keep; fix the order rule under fog (F2) | four target-kind scenarios |
| Training by demand, `ARMY_TYPE` order, equip gates, `MAX_SOLDIER` | Observable | keep; specify the random pick (F8) and the mode-0 shared clock (F9) | gates at 500/1000; `ARMY_TYPE` 0 resets both clocks |
| `NO_BUILD` scope; feeding | Observable | keep; state the Mayor's 108-tick cadence (F9) | hungry idle group gets a feed order |
| T1 proportional response | Observable (#10) | keep; extend to the victim's group (F4) | one-archer bait: one group answers, the rest hold |
| T2 leash and return to the same position | Observable (#10) | keep; specify the fight gate and reservation (F7) | group returns to its own position after the attacker leaves the zone |
| T3 no walking into fire | Observable (#10) | keep | melee does not chase into tower range below `assaultRatio` |
| T4 neighbour support, T5 unpositioned groups | Observable (#10) | open: with radius 1 these widen the response well beyond Remake (F4) | |
| T6 fog-bound targets | Observable (#12) | keep; F2 | |
| Attack waits for a known target | Observable | open (already asked in the note); goes into #10 if accepted | once-attack under fog fires after the target is seen |
| Slot 15c, outbox applied at step 11 of T+1 | Internal | keep | save at T, load, equal hashes for 50 ticks with a non-empty outbox |
| Read rule through `AiView` | Internal | keep; enforce (F13) | |
| Controller from `SET_AI_PLAYER` minus local hand | Internal | replace (F5) | |
| `AiState` block, version bump, saved and hashed | Internal | keep | AI scenarios' common save and load checks |
| Threats from attack events | Internal | replace the ingestion (F1) | |
| `RngDomain::Ai` | Internal | keep; fix the subject (F8) | |
| Parser into `AiSetup` → `AiState`, no runtime mission object | Internal | keep | parser: defaults, `COPY` carry-over, TPR typo, `SET_AI_PLAYER` hand parameter out of range = current hand |
| `tactics.json` with per-type `aiStrength` | Internal | replace the table with a formula (F14) | |

## Findings

**F1 (major). Threats are lost between cycles.** The note fills `threats` "from attack events" "every AI pass"
(note:94) and runs only "the AI hands whose cycle is due" (note:56). Events are cleared every tick (`sim.md:150`), so
an attack seen 1–26 ticks before the hand's cycle tick never reaches the list. Implemented literally, S2 responds only
to hits that land on the cycle tick. *Fix:* split slot 15c into two steps. (a) Every tick, for every AI hand, fold
this tick's attack events against that hand into `AiState.threats` (O(events)). (b) The decision pass runs on the
cycle. Say this in "Where the AI runs" and in S2. *Cost:* a sentence, ~20 lines in S2. *Risk:* none.

**F2 (major). `ignoreFog` does not reach the order rules.** The note says the AI's orders "obey the fog order rules
like a human's (attack only known houses…)" (note:128). Fog turns an attack on an unknown house into a walk
(fog-of-war.md:65). Campaign AIs use `ignoreFog`, but their explored area seldom covers the player's town, so 194 of
265 attacks (`TARGET` 1 and 2, mission-settings Q2) would arrive as walks, not house attacks. That is an observable
change from Remake. *Fix:* one sim query `knowsHouse(hand, house)` / `knowsUnit(hand, unit)` that both `AiView` and
the order rules call, true for an `ignoreFog` hand. Wire it in S7, and in S3 if fog S6 lands first. *Cost:* small.
*Risk:* the fog note's order table gains an exception, so the fog ADR must mention it.

**F3 (major). Response timing changes.** Remake retaliates from the attack event itself (`RetaliateAgainstThreat`,
ai-army-behaviour Q1, "event-driven"). The note decides responses only on the 27-tick cycle, which adds up to 2.7 s
before a defender reacts. That is visible, it is not part of #10's tactics list, and it makes the AI easier to raid.
*Fix:* run the response decision (T1–T5) at 15c on any tick on which the hand got a new threat (F1 step a), and keep
filling, attacks and training on the cycle. The one-tick outbox delay (orders act from T+2) is the same latency a human
gets and can stay. *Cost:* small. Cost per tick is bounded by attack events, not by hands. *Risk:* bursts in big
battles, so cap it at one response pass per hand per tick. Otherwise propose the 27-tick response as a new deviation.

**F4 (major). The victim's group and radius 1 are missing.** In Remake a warrior that is hit also orders its own group
to attack the attacker if that group is not fighting and can reach it (ai-army-behaviour Q1, trigger row). The note
does not list this rule. In 1005 of 1020 campaign `SET_AI_DEFENSE` lines the radius is 1 (mission-settings Q2), so the
radius retaliation that T1–T3 tune rarely fires there. The baiting the owner wants removed runs mostly through the
victim's group and the units' own scans (`AUTO_ATTACK_RANGE`). Meanwhile T4 (`supportRadius`) and T5 turn
near-passive radius-1 lines into active responders, which is a bigger change for the campaign than the note suggests.
*Fix:* add the victim-group rule and "attacker must be a warrior (a recruit in a tower is ignored)" to "Kept from
Remake". Ask the owner whether T1 and T3 also govern the victim's own group. Recommendation: yes. The group still
fights an attacker in melee contact through its own unit scans, but its chase order goes through T3. Then state
whether `supportRadius` is measured from the threatened point independently of the position radius. Pin it with the
one-archer bait at a radius-1 position. *Cost:* a note change plus one question. *Risk:* campaign difficulty shifts.
The owner already plays each mission at phase close (#10).

**F5 (major). Controller keyed on the local hand.** "Every hand with `SET_AI_PLAYER` that is not the local hand"
(note:78) is wrong in two ways. Today's build sets controllers before `chooseLocalHand` runs
(`match_assembly.cpp:100-101`). In multiplayer each peer has a different local hand, so peers would set different
controllers and desync. A replay viewer choosing another hand has the same problem. *Fix:* the match setup carries
the set of human-controlled hands. `WorldBuilder` sets `Ai` on `SET_AI_PLAYER` hands outside that set.
`chooseLocalHand` then picks from that set. Controllers are already saved and hashed (`HandSettings`), so replay and
load need nothing more as long as a replay starts from the built world or records the set. *Cost:* small, in S1b.
*Risk:* none.

**F6 (major). S1 breaks the slice size rule.** S1 covers controller wiring, three parsers, `AiState` with save and
hash, the 15c slot, the outbox, the fill rule, and scenario vocabulary plus an expectation, across `content`, `sim` and
scenario parsing in "~300" lines. The contract allows ≤ ~300 lines in 3–4 files of one subsystem. *Fix:*
- S1a: `sim` AI core (`AiState` positions, save and hash, 15c with F1's two steps, outbox, fill rule) plus scenario
  `players[].ai.defence` and `aiPosition`. It is headless, so it must merge right before S1b.
- S1b: `content` import (`SET_AI_PLAYER` via F5, `SET_AI_DEFENSE`, `TROUP_PARAM`, start position), which makes it
  visible in campaign missions.

Run them back to back in one session, as fog S1–S3 does. Also move "recruits" from S4 to S8 (they are school
training, Mayor side, note:136), and give S4 a way to see it: a mission whose AI barracks hold weapons, since weapon
orders are `TODO`. *Cost:* none. *Risk:* none.

**F7 (medium). T2 leaves the fight gate and reservation unspecified.** A melee group in a fight rejects AI orders
(`group_order_gate.hpp:25-28`), so "ordered back" fails during contact. On a 27-tick cycle a pursuing group can also
overshoot `leashRadius` by several tiles. *Fix:* state that the leash is checked on every response pass (F3) for
`Responding` groups and the order is re-sent until accepted. State that a reserved position is not free for
Remake's re-sort steal (ai-army-behaviour Q1, restock row) or for idle fill. State that training demand counts the
reserved group's men. *Cost:* note text and ~30 lines in S2. *Risk:* low.

**F8 (medium). RNG subject and pick rule.** "Keyed by hand and tick with a salt per decision kind" (note:99) gives
every barracks of a hand the same draw on the same tick, so all of them pick the same type. Remake also draws
`KaMRandom(4)` up to 10 times, so a barracks with demand in only one type skips about 5.6% of cycles ((3/4)^10).
*Fix:* subject = barracks house slot. Keep Remake's 10-try rejection as an observable training pace, with sequential
draws from one stream. Or state "uniform among types with demand" and log it as a small deviation. Recommendation:
keep Remake's rule. *Cost:* a line. *Risk:* none.

**F9 (medium). Some observable Remake details are missing from "Kept".** Add these: the per-cycle re-sort (an empty
slot steals the group of a lower slot of the same type); a position below size accepts only 1-man groups, and larger
ones split-link; `TROUP_PARAM` also sets units per row (sent as `OrderGroupFormation`); in `ARMY_TYPE` 0 both equip
clocks reset together; the Mayor (citizens, repair) runs every 108 ticks; units equipped but still inside the
barracks reduce demand; a position whose group is fighting farther than its radius is released (T2 replaces this
only for `Responding` groups). *Cost:* note text and the matching pins. *Risk:* none.

**F10 (medium). Distance metric is undefined.** Radius, closest-position and closest-target tests use Remake's
diagonal metric (long axis + 0.41 × short axis, ai-army-behaviour Q1). Here it must be integer. *Fix:* name one sim
function, e.g. `max*100 + min*41` compared with `r*100`. Target distance to houses counts by house cells. Pin it with
a scenario at the radius boundary. *Cost:* small. *Risk:* an off-by-one at the boundary if left implicit.

**F11 (minor). An attack event can leak through fog.** An archer shooting from a tile the victim's hand cannot see
creates an event that names the attacker. Folding it into `threats` gives a fog-bound AI a target it has not seen.
*Fix:* record the threat's tile only, and resolve the attacker through `AiView`. If it is not visible, respond with a
walk towards the tile (T5/T3 rules) instead of `OrderGroupAttackUnit`. Or accept the leak, since the player also
"sees" arrows land. Open, for the S7 brief.

**F12 (minor). Documents to amend with the ADR.** The deviations.md #10 text still ties tactic strength to difficulty
levels, which contradicts the owner fact. Remove that clause (owner-facing Polish text; the orchestrator words it).
In `sim.md`, add 15c to the tick table, rewrite lines 45-48, and change the events rule to "triggers and the AI". In
`game-map.md:16, 65-76`, drop the `ai` module.

**F13 (minor). The read rule is a convention only.** *Fix:* compile `src/sim/src/ai/` as an object library whose
sources include only `kr/sim/ai_view.hpp`, `command.hpp` and `ai_state.hpp`. A grep check in `tools/` that rejects
`world.hpp` includes under `src/sim/src/ai/` does the same cheaply. *Cost:* small. *Risk:* none.

**F14 (minor). `aiStrength` as a per-type table.** It duplicates `units.json` stats and drifts with them. *Fix:*
`tactics.json` holds weights and strength is computed from attack, defence and hit points in fixed point. The owner
tunes the weights. *Cost:* none. *Risk:* none.

## Cost on 1024×1024

At most one hand decides per tick, because `(tick+hand)%27` with ≤ 27 hands gives at most one hand per tick. A pass
costs a linear scan of the unit pool for visible enemies (tens of thousands of units: microseconds), closest-target
searches only when an attack fires (groups × candidates), and T1–T3 over positions × threats. That is fine with no
spatial index. F1's ingestion and F3's response passes are bounded by attack events. The unknown is town building
(S9): plan searches through `checkHousePlan` must be bounded (a radius around the start position, a cap on tiles per
pass). Put that in the S9 research brief. Do not run pathfinding (`canGroupWalkTo`) per candidate per pass. Use it
only for the chosen responders, as Remake's "can reach" check does.

## Proposals ranked

| # | Proposal | Impact | Cost | Risk |
|---|---|---|---|---|
| 1 | F1 + F3: per-tick threat ingestion and event-driven response | keeps Remake's reaction speed; makes S2 work at all | low | low |
| 2 | F2: one `knows*` query shared by `AiView` and order rules | campaign house attacks stay attacks | low | low |
| 3 | F4: victim-group rule and the radius-1 question | decides whether #10's goal is met in the campaign | note + owner question | medium (difficulty) |
| 4 | F5: human-hand set in match setup | MP and replay safety | low | none |
| 5 | F6: split S1, move recruits | slice rule compliance | none | none |
| 6 | F7–F10 | correct, pinned details | low | low |
| 7 | F11–F14 | hygiene | low | none |
