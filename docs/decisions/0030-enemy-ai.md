# ADR-0030: Enemy AI

- **Status:** Accepted; to be revised before the AI slices: session 152 moved every AI outside the tick as a player
  (deviation #10, "AI jako gracz"), which replaces the inside-the-tick model, the outbox and the saved and hashed
  `AiState` below
- **Date:** 2026-12-02
- **Decided by:** orchestrator (see [contract](../../.claude/heliotrop/contract.md), section User decisions), after a
  design review (session 141); the player-visible direction (one AI, posture from mission data, smarter tactics, no
  difficulty levels) is the owner's decision in [deviation #10](../design/deviations.md#d10)

## Context
Phase 5 adds the computer player for the TSK and TPR campaigns. Remake's behaviour is in
[ai-mission-settings.md](../research/kam-remake/ai-mission-settings.md),
[ai-army-behaviour.md](../research/kam-remake/ai-army-behaviour.md) and
[ai-town-building.md](../research/kam-remake/ai-town-building.md), our code map in
[ai-recon/code-map.md](../design/ai-recon/code-map.md). The design note [enemy-ai.md](../design/enemy-ai.md) holds the
detail; its review is in [reviews/enemy-ai-review.md](../design/reviews/enemy-ai-review.md). Campaign AI mostly holds
positions, attacks, trains and equips: only 17 of 141 campaign AI hands may build, and the inspected ones have no
houses. This ADR fixes the technical decisions and the slices. It does not repeat the note.

## Decision
**One AI.** Every computer hand runs the same AI; its posture comes from the mission's `SET_AI_*` data. No difficulty
levels. Unit and group mechanics stay as Remake ([#50](../design/deviations.md#d50)); only the orders change.

**Inside the tick.** The AI is a `sim` system at a new slot 15c after triggers. Every tick it folds the tick's attack
events into each AI hand's threats; on a tick with a new threat it runs that hand's response pass (at most one per
hand per tick), keeping Remake's immediate retaliation; on the hand's cycle it runs filling, attacks and equipping
(27 ticks) and the Mayor (108 ticks), staggered by hand. Its commands go to a per-hand outbox applied at step 11 of the
next tick through the normal validation, and are not written to the command log; replays re-run the AI.

**Read rule.** AI code in `src/sim/src/ai/` reads the world only through `AiView` and writes only `AiState` and its
outbox; a check in `tools/` rejects `world.hpp` includes there. `game-map.md`'s proposed `ai` module is dropped.

**Which hands.** The match setup carries the set of human-controlled hands; `WorldBuilder` sets `HandController::Ai` on
`SET_AI_PLAYER` hands outside it, and `chooseLocalHand` picks from it. Every peer builds the same controllers.

**State.** `AiState`, one entry per AI hand (settings, defence positions with assigned group and `Holding` /
`Responding` state, attacks with `fired` flags, equip clocks, threats, outbox), is a save block of its own, saved and
hashed, with a world save version bump. Mission data is parsed by `content` into a per-hand `AiSetup` and copied into
`AiState`; no runtime mission object.

**Determinism.** A new append-only `RngDomain::Ai`; the barracks type pick uses the barracks house slot as subject
and up to 10 sequential draws, as Remake. Distances use one integer function, `max * 100 + min * 41` against
`radius * 100`. Iteration by slot; ties by distance, then position list order, then slot.

**Fog.** One query, `knowsHouse` / `knowsUnit`, serves both `AiView` and the fog order rules, and is true for a hand
with `ignoreFog` (on for imported TSK and TPR missions), so campaign house attacks stay house attacks. Until fog lands
the queries are the always-true stubs.

**Tactics.** T1 to T6 of the note replace Remake's retaliation orders; T1 and T3 also govern the victim's own group.
Their numbers and the weights of the unit strength formula (from attack, defence and hit points in `units.json`) live
in `assets_src/ai/tactics.json`.

**Economy.** Army supply follows Remake exactly (demand from unfilled positions, equip timers, weapon orders, citizens).
Town building keeps Remake's cadence, plan cap and advice order and comes last, in stages.

**Amendments to architecture documents.** Edited when the code lands:
- [sim.md](../architecture/sim.md): slot 15c *AI* in the tick table; the paragraph saying the tick has no AI phase and
  the AI enqueues between ticks is replaced by the inside-the-tick model, its outbox at step 11 and its absence from
  the command log; the events rule becomes "triggers and the AI read events"; `AiState` joins the saved and hashed
  structs; `RngDomain::Ai` is added;
- [game-map.md](../architecture/game-map.md): the `ai` module is removed;
- [fog-of-war.md](../design/fog-of-war.md): the order table gains the `ignoreFog` exception.

**Slices.** Each at most about 300 production lines. S1a is headless and merges right before S1b, in one session.
Slices touching fog depend on [ADR-0029](0029-fog-of-war.md) slices: S7 needs fog S4 (queries and gates), S6
(`seenHouses`) and S7 (order rules); if fog S6 lands before AI S3, S3 wires `knowsHouse` into its targets.

| # | Goal | Files (area) | Lines |
|---|---|---|---|
| S1a | AI core: `AiState` positions, save and hash; slot 15c with threat folding and cycles; outbox at step 11; fill rule with re-sort, 1-man split-link and formation; distance function; `tools/` include check; scenario `players[].ai.defence`, `aiPosition` | `sim` ai, scenario parse, `tools/` | ~300 |
| S1b | Import: human-hand set in match setup, controllers from `SET_AI_PLAYER`, `SET_AI_DEFENSE`, `TROUP_PARAM`, start position; campaign AI groups walk to their positions (first visible slice) | `content` import and match assembly, `game` shell | ~200 |
| S2 | Response: response pass on new-threat ticks, victim's group and radius retaliation, warrior-only attackers, T2 leash and reservation, release of far fights | `sim` ai | ~250 |
| S3 | Attacks: parse `SET_AI_ATTACK`/`COPY`/`CLEAR`, pool, firing, group selection, targets 0 to 3 through `AiView`; scenario `attacks`, `aiAttacksFired` | `content`, `sim` ai, scenario | ~300 |
| S4 | Barracks equipping: rest of `SET_AI_CHARACTER`, demand, 10-draw type pick on `RngDomain::Ai`, equip timers, `ARMY_TYPE`, `MAX_SOLDIER`, peacetime gate, feeding; seen in a mission whose AI barracks hold weapons | `content`, `sim` ai | ~250 |
| S5 | T1, T4, T5: strength formula, proportional response, neighbour support, `tactics.json` | `sim` ai, `data`, `assets_src/ai` | ~200 |
| S6 | T3: tower and ranged danger, ranged-only answer to a lone archer | `sim` ai | ~200 |
| S7 | Fog: shared `knowsHouse`/`knowsUnit` with the order rules, `AiView` on fog queries, `ignoreFog` setting, attack waits for a known target, attack events through fog | `sim` ai and queries, `content` | ~150 |
| S8 | Mayor: 108-tick cycle, citizens, serfs, builders, recruits, gold gate, auto repair | `sim` ai | ~250 |
| S9 | Army demand and weapon orders to smithies and workshops | `sim` ai | ~150 |
| S10 | Town core: build loop, plan cap, Core and Materials advice, School gate, bounded placement by seed houses, road to the nearest house; seen with a scenario run through `--scenario` | `sim` ai | ~300 |
| S11 | Gold, Food and Weaponry advice with unlock prerequisites, farm and vineyard fields, Store ware flow | `sim` ai | ~300 |
| S12 | Watch towers and road shortcuts | `sim` ai | ~200 |

## Alternatives considered
- **AI as a module beside the tick** → every peer needs the same call boundary, AI commands must go into the log and
  the replay must not re-run them, and a second saved and hashed block appears; CMake enforcement is its only gain,
  and the read rule with a `tools/` check covers most of it.
- **AI commands straight into the pending queue** → the session logs pending commands before the tick, so a replay
  would run them twice.
- **Controllers chosen by the local hand** → different on each lockstep peer and for a replay viewer of another hand.
- **Response only on the 27-tick cycle** → up to 2.7 s slower than Remake's retaliation, a visible change.
- **Per-type `aiStrength` table** → duplicates `units.json` and drifts from it.
- **Uniform pick among types with demand** → changes Remake's training pace; the 10-draw rule costs nothing.

## Consequences
We gain one deterministic AI that runs the same on every peer, in replays and after a load, with campaign missions
playing out as in Remake apart from the tactics of #10. We accept that the AI boundary is a convention checked by a
script rather than by CMake, and that town building placement is simpler until Remake's planner scoring is
researched. Open owner questions are in the note; the recommendations are taken until answered. Next: S1a and S1b,
then the slices above; `sim.md`, `game-map.md` and `fog-of-war.md` are edited when the code lands.
