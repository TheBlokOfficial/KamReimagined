# ADR-0030 S2 mapping: attack response

Pinned to `main` at `16548c7`. Read-only mapping; excerpts are verbatim, lines refer to that commit. Remake rows were taken from `docs/research/kam-remake/ai-army-behaviour.md` (cited `:line`), and four Remake source spots were read for rows the research left thin (behaviour only, tagged). Controller and command path: see [s1b3-map.md](s1b3-map.md) sections 2 and 3; only what S2 touches is re-taken here.

## 1. Spec rows

ADR S2 row (`0030-enemy-ai.md:143`): `UnitAttacked` world event and its `PlayerView` filter, threats, response pass on new-threat calls, victim's group and radius retaliation, warrior-only attackers, T2 leash and reservation, release of far fights. T1 (strength ratio), T3, T4, T5, `tactics.json` are S5/S6, so S2 keeps Remake's "all qualifying groups go, no strength check" (`ai-army-behaviour.md:30`).

| Row | Source | Tag |
|---|---|---|
| Trigger: own unit attacked by a warrior (or own house attacked, house part is not S2: ADR names `HouseStruck` as a source but no S2 text uses it); attacker must be a warrior, a recruit in a tower is ignored | `ai-army-behaviour.md:27`; `KM_AI.pas:433-434`, `KM_AIGeneral.pas:729` | Obs |
| Notification instants: melee fight step 1 tells the victim's hand (`KM_UnitActionFight.pas:281`) and, only when the victim is a warrior and the attacker is not ranged, tells the attacker's own AI about its own unit (`:284-285`, script not notified); a shot is notified when the arrow is in the air (`KM_Projectiles.pas:188`) | read in source | Obs |
| Retaliation runs on the tick of the notification, inside the hit, not on the 27-tick cycle | `ai-army-behaviour.md:22` ("event-driven"); ADR `:59-60`, design `enemy-ai.md:23` | Obs |
| Victim's own group: if the victim is a warrior and its group exists, is alive, is **not in a fight** and `CanWalkTo(attacker.Position, FightMaxRange)` then `OrderAttackUnit(attacker)`; otherwise it keeps its mind | `KM_AI.pas:444-456`; `ai-army-behaviour.md:27` | Obs |
| Who else responds: every group holding a defence position, idle or still walking to it (`IsIdleToAI([FlagPoint, Halt, AIGotoDefencePos])`: order None, or walk of AI-goto kind, or within 2 diag of the order tile; not in a fight even citizens; no offenders), whose **current position** (not the defence point, not the victim) is within `Radius` of the attacker (diag metric, `<= Radius`) | `KM_AIGeneral.pas:733-747`, `KM_UnitGroup.pas:1218-1230`; `ai-army-behaviour.md:28-29` | Obs |
| Order: `OrderAttackUnit(attacker)`, no strength or count check; groups without a position do nothing (T5 later) | `ai-army-behaviour.md:30-31` | Obs |
| Pursuit: no leash, melee re-paths to the target until target and its group die | `ai-army-behaviour.md:35-39`, `KM_UnitGroup.pas:1078-1093` | Obs |
| Release of far fights (every cycle, in `UpdateState`): a held group that is in a fight or has an attack order (`goAttackHouse`/`goAttackUnit`) while its position is more than `Radius` from the defence point is dropped from the position, so another group may take it | `KM_AIDefensePos.pas:196-200` (read in source) | Obs |
| Return: no explicit order; the group is idle without a position and `CheckArmy` re-fills it by the closest-free rule | `ai-army-behaviour.md:41-45` | Obs |
| T2 (Here, deviation of #10): a `Responding` group farther than `leashRadius` from its defence point, or whose target leaves that zone, is ordered back to the **same** position, which stays reserved; checked on each response pass and each cycle; the return order is resent until accepted; reserved position is not free for re-sort steal or idle filling; training demand counts its men | ADR `:73-76`, design `enemy-ai.md:55, 73-76` | Obs (deviation) |
| Response pass: on a tick with a new threat for the hand, at most one per hand per tick | ADR `:59-60`; design `enemy-ai.md:88-89` (design text still says "inside the tick", ADR supersedes: controllers after `tick()`) | Int |
| Cycle: fill at `(tick + hand) % 27 == 0`, so the response pass is off-cycle and independent; leash re-check also on cycle tick | ADR `:61`; `classic_controller.hpp:19-21` | Obs |
| Command latency: a command issued after tick T applies at T+1 (step 11), so retaliation acts one tick after the hit | s1b3-map section 3; ADR `:59-60` | Obs |
| Remake `LeashRadius` value does not exist; the number is the owner's to tune (ADR `:68` says start values are TODO, `tactics.json` is created in S5) | ADR `:93`, design `enemy-ai.md:68-69` | Open |

## 2. World events today

Sim emits by `m_events.emplace_back(...)`; `m_events` is **cleared at the start of each `World::tick()`**, never saved, never hashed (`src/sim/include/kr/sim/world.hpp:1519`, `src/sim/src/world.cpp:965-967`):

```cpp
        std::vector<WorldEvent> m_events; // of the current or last tick(); output, never saved or hashed
...
    void World::tick() {
        ++m_tick;
        m_events.clear();
```

Read by `[[nodiscard]] std::span<const WorldEvent> lastEvents() const noexcept` (`world.hpp:708`). Events are reached by the controllers only through `content::controllerSource` (`src/content/src/controller_set.cpp:17-25`), run after `tick()` and `observe` (`command_loop.cpp:19-25`) and once before tick 1 (`startCommandLoop`):

```cpp
        return [controllers = std::move(controllers)](sim::World& world) {
            for (ai::Assignment& assignment : *controllers) {
                const sim::PlayerView view(world, assignment.hand);
                ai::CommandSink sink(assignment.hand, [&world](const sim::IssuedCommand& issued) {
                    world.enqueue(issued.hand, issued.command);
                });
                assignment.controller->update(view, sink);
```

**`PlayerView` has no event read today** (`src/sim/include/kr/sim/player_view.hpp:22-66`; ADR `:40` says "the hand's events of the last tick, filtered", unbuilt). It holds `const World*` and the hand; surface: `tickCount`, fog (`isExplored`, `isVisible`, `knowsUnit`, `knowsHouse`), `isEnemy/isAlly`, `forEachOwnUnit/Group/House`, `forEachKnownEnemyUnit/House`, `groupType`, `leaderTile`, `canGroupWalkTo`. Missing for S2: an event read, and "is this own group in a fight" (the `Group` struct does not carry it; `groupInFight(world, group)` is in `group_combat.hpp:14`, needs `World`), and "group of own unit" (`Unit::group` exists; reachable through `forEachOwnUnit`).

**Existing neighbours (precedents, shape to follow).** `world_event.hpp:242-253` and `:263-268`:

```cpp
    enum class AlertKind : std::uint8_t { Citizens, Town, Troops };
    // `owner`'s unit or house was attacked (ADR-0028, the attack alert; ...): a melee fight's step 1, told to
    // the warrior attacker's hand too when the victim is a warrior; a shot at a unit at launch; a house
    // damaged by a unit. `tile` is the victim's.
    struct HandAttacked {
        std::uint8_t owner = 0;
        AlertKind kind = AlertKind::Citizens;
        TilePos tile;
        friend bool operator==(const HandAttacked&, const HandAttacked&) = default;
    };
    ...
    using WorldEvent =
        std::variant<UnitDied, UnitRemoved, GroupDied, MeleeStrike, RangedAim, HouseDamaged, HouseDestroyed,
                     HouseStruck, TreeFelled, HouseUnstaffed, HouseExhausted, PlanPlaced, PlanRejected,
                     PlanRemoved, WareOrderCompleted, UnitTrained, MarketTraded, GroupSplit, HandWon,
                     HandLost, ProjectileFired, ProjectileNear, HouseWorkSound, WorkerStepSound, HandAttacked,
                     BeastNoise, MissionMessage>;
```

`HandAttacked` is the right instants but names neither unit (ADR `:171`). It is consumed by `src/game/src/alert_tracker.cpp:62`. Events are an unconstrained `std::variant`; `HouseStruck` precedent consumed in `sound_director.cpp:462`. New events append (no save/codec index: events are output only), and the `sound_director`/`alert_tracker` visitors need no change (they `get_if`/`if constexpr`; verify `sound_director.cpp:~440-470` visitor has an `else` branch, not exhaustive).

**The three places `HandAttacked` is raised for units (where to raise `UnitAttacked` next to it).**

1. Melee, `src/sim/src/combat_fight.cpp:241-251` (step 1 of the swing; `id` = attacker, `fight.opponent` = victim):

```cpp
        if (step == 1) {
            // Remake tells the attacker's hand too when it fights a warrior (KM_UnitActionFight.pas:284).
            const bool warrior = isWarrior(*this, *opponent);
            m_events.emplace_back(HandAttacked{.owner = opponent->owner,
                                               .kind = warrior ? AlertKind::Troops : AlertKind::Citizens,
                                               .tile = opponent->logicalTile()});
            if (warrior) {
                m_events.emplace_back(
                    HandAttacked{.owner = unit.owner, .kind = AlertKind::Troops, .tile = unit.next});
            }
        }
```

Note the code tells the attacker's hand for **any** attacker kind, Remake only for a non-ranged attacker (the fight here is melee only: `updateFight` returns into `updateRangedFight` at `:221-223` before step 1). Remake's reciprocal call passes `aNotifyScript = False`, so the event needs a way to tell the reciprocal from the primary (E5b fires scripts only for the primary).

2. Shot at a unit, `src/sim/src/projectile.cpp:244-249` (`shooterId`, `targetId`; `shooter->owner`, `target->owner`):

```cpp
        m_events.emplace_back(firedEvent(shot));
        m_events.emplace_back(
            HandAttacked{.owner = target->owner,
                         .kind = isWarrior(*this, *target) ? AlertKind::Troops : AlertKind::Citizens,
                         .tile = target->logicalTile()});
```

The attacker of a tower shot is a recruit (unit in the tower): so the event must carry the attacker's kind, or `PlayerView`/the controller must read it (`isWarrior(world, unit)` is `unit_kind.hpp:13`, sim-internal). The house overload `projectile.cpp:252` and `house_attack.cpp:130` (`HouseStruck`), `world_houses.cpp:362` are house cases, out of S2.

3. Damage itself: `World::hit(id, amount, hand)` (`src/sim/src/unit_death.cpp:14-27`) has only `hand`, not the attacker id; its two callers are `combat_fight.cpp:265` (melee strike hit) and `projectile.cpp:387` (arrow lands, `projectile.shooterHand`). Raising from `hit` would move the instant (strike step, flight end) away from Remake's, so **raise beside `HandAttacked`** (1 and 2).

Event shape proposed for both consumers (ADR `:57`: `UnitAttacked{victim, victimHand, attacker, attackerHand}`; Remake reads the attacker's type, the victim's type and, for the victim's own group, the victim's identity):

```cpp
    struct UnitAttacked {
        EntityId<Unit> victim;
        EntityId<Unit> attacker;
        std::uint8_t victimHand = 0;
        std::uint8_t attackerHand = 0;
        bool attackerWarrior = false;  // recruit in a tower: false (KM_AI.pas:434)
        bool victimWarrior = false;    // gates the victim's own group answer (KM_AI.pas:445)
        bool reciprocal = false;       // the attacker's own hand told about its unit; E5b ignores it
    };
```

Ranged shot against an animal or unowned unit: `victimHand >= kMaxPlayers` possible; the filter drops it.

**Filter for the `PlayerView` (proposed).** `forEachAttackOnOwn(visit)` over `lastEvents()` giving `UnitAttacked` with `victimHand == hand()`, with `attacker` cleared (empty id) unless `knowsUnit(attacker)` holds (ADR `:58-59`); ignore `attackerHand` an ally (`isEnemy`). The `reciprocal` event has the own hand as `victimHand` too (its victim is the own unit), so it is covered by the same filter. E5b reads `World::lastEvents()` directly in `sim` (no filter).

Not saved/hashed: events are output only, so no save-version bump; the ADR's own argument for controllers after `tick()` (`:169-170`): a save between ticks loses nothing because the call that sees the events runs right after the tick.

## 3. Controller state, group map and orders

`src/ai/src/classic_controller.cpp:14, 58-67`: `kStateVersion = 2`; state is `m_positionGroups` (`std::vector<sim::EntityId<sim::Group>>`, one holder per defence position, size `m_setup.defence.size()`, `classic_controller.hpp:59`); constructor and `update`:

```cpp
    void ClassicController::update(const sim::PlayerView& view, CommandSink& sink) {
        if (!isClassicCycleTick(view.tickCount(), sink.hand())) {
            return;
        }
        fillDefencePositions(view, sink);
    }
```

Today `update` does nothing off-cycle, so S2 adds the response pass **before** this early return. `fillDefencePositions` `:69-108` (holders walk back when `group->idle` = `order == None` and leader off the tile; re-sort steals the later same-type holder when a position is empty `:98-108`; idle groups without a position take one `:110-161`, see s1b3-map section 2). What S2 changes there:

- Release of far fights (Remake `:196-200`): not implemented; add to the holder loop `:81-93`: holder in a fight or with `order` `AttackUnit`/`AttackHouse` and `diagLength100(position tile, leader tile) > radius * 100` frees the slot (`holder = {}`), **unless** the position is `Responding` (T2: stays reserved).
- Reservation: `m_positionGroups[i]` is the holder; add a parallel `m_responding` (one bool per position, saved in state version 3, so `kStateVersion` goes to 3 and `restoreState` must read version 2 or discard; a state of an unknown version is skipped by `restoreController`, ADR `:75-77`). The re-sort loop `:98-108` and the idle-fill loop `:110-161` skip a `Responding` position: re-sort neither empties it nor steals from it (it is non-empty by design), and idle fill already requires the position empty or 1-man below size, so only the re-sort-steal from a `Responding` later position needs a guard (`std::exchange(m_positionGroups[later], {})` at `:104`).
- The `idle` flag (`order == None`) is narrower than Remake's `IsIdleToAI`: Remake also counts a group on an AI-goto walk. `Group::orderKind` (`group.hpp:54`, `GroupOrderKind::Ai`) and `GroupOrder::WalkTo` give it from the `const Group&` the view already hands out; a fight flag is not visible (open decision 2).
- Group type per position, `view.groupType(id)`; radius test helper `isWithinDefenceRadius(position, tile)` (`classic_controller.hpp:25-28`); the distance function `sim::diagLength100`.
- `AiDefencePosition` fields (`x, y, radius, direction, groupType`, line) and `AiSetup` come from `kr/data/ai_setup.hpp` (S1a); nothing in it for a leash.

**Ordering a group onto a unit.** `OrderGroupAttackUnit{group, target}` (`src/sim/include/kr/sim/command.hpp:64-68`); `CommandSink::issue(const sim::Command&)` queues it and passes anything but terrain edits (`src/ai/src/command_sink.cpp:7-15`, s1b3-map section 2); it returns nothing. At apply (`src/sim/src/group_order.cpp:496-501`) with the gate and `orderGroupAttackUnit` (`:254-267`):

```cpp
    void World::apply(std::uint8_t hand, const OrderGroupAttackUnit& command) {
        if (mayOrderGroup(hand, command.group)) {
            static_cast<void>(
                orderGroupAttackUnit(command.group, command.target, orderSourceOf(m_handControllers[hand])));
        }
    }
    bool World::orderGroupAttackUnit(EntityId<Group> id, EntityId<Unit> target, OrderSource source) {
        Group* group = m_groups.get(id);
        const Unit* victim = m_units.get(target);
        if (group == nullptr || !m_groups.isAlive(id) || victim == nullptr || !m_units.isAlive(target) ||
            isDeadOrDying(*victim) || !isEnemy(*this, group->owner, victim->owner) ||
            (source != OrderSource::Mission && !m_fog.knowsUnit(group->owner, *victim))) {
            return false;
        }
        group->offenders.clear();
        group->pushbackCount = 0;
        return issueGroupAttack(*group, target,
                                static_cast<GroupOrderKind>(static_cast<std::uint8_t>(source) + 1), true);
    }
```

So the attack order is accepted only if the attacker is **known** to the hand (`knowsUnit`), and the group's `orderKind` becomes `Ai`. For a ranged group `issueGroupAttack` (`:271-`) can fail (no station) and leaves the order `None`.

**`acceptsGroupOrder` for AI hands** (`src/sim/src/group_order_gate.cpp:5-17`, ctx `group_order_gate.hpp:18-23`; `mayOrderGroup` `group_order.cpp:471-475`): `OrderSource::Ai` returns `context.ranged || !context.inFight`, i.e. a melee group with a member in a fight (`groupInFight`, `group_combat.hpp:14`) refuses AI orders, a ranged group never does. This is also why the T2 return order must be resent until accepted. Both walk (return) and attack use this gate; the command is dropped silently at apply, without feedback to the AI.

Return order: `OrderGroupWalk{group, tile, direction}` as `walkToPosition` (`classic_controller.cpp:34-40`).

## 4. Scenario vocabulary

Existing AI scenarios `tests/data/scenarios/ai_*.json` (7 files; model `ai_defence_walks_to_position.json`, shown in s1b3-map section 5): `players[].ai.defence` (`at`, `facing`, `group`, `radius`, `line`), `ai.character.troups`; `groups[]` (`id`, `type`, `owner`, `at`, `count`, `columns`, `facing`); `orders[]` with `tick`, `group`, `attackUnit` (id of a unit or group, leader as of queueing, README `:179`) and the other order kinds (`README.md:174-186`), plus hand orders (`:188`). Group expectations (`README.md:270-285`): `alive`, `aliveMin/Max`, `orderDone`, `onSlots`, `inside`, `distance` (to tile or house), `canOrderWalk`, `movedSince`, `projectilesMin`, `unitsPerRow`, `foodRequested`; time forms `at`, `by`, `during`; unit expectations `alive`, `onTile`, `inside`. Expectation tick: the controller runs after tick T, the command applies in T+1 (`at: T+1` sees it; `at: T` does not).

What an attack-response scenario needs and what exists:

- An enemy that attacks: a human hand's group with an `attackUnit` order on a unit/group of the AI hand at `tick` t (exists). A tower recruit attacker (the "ignored recruit" row) needs a tower with a recruit: `houses[].recruits` exists only for barracks (`README.md:105`), so **missing** unless a recruit unit can be placed (check `units[].type`).
- A group's attack **target**: `orderDone` false only says some order is in progress. **Missing**: group expectation `attacking` (`"unit": "<id>"` or `"group": "<id>"`: `Group::order == AttackUnit` and `targetUnit` is that unit's/ group's member), or `order: "attackUnit"`. Needed to tell "victim's group retaliates against the attacker" from "walks home". Additionally "does not respond" can be pinned with `orderDone: true` at the check tick.
- Position state `Holding` / `Responding`: the ADR's hand-subject `aiPosition` was judged not needed by the earlier maps; for the leash a group expectation `inside` of the position radius after the return (with `during`) pins it. The **reservation** (other group does not take the empty position) is observable only via `inside` of a second idle group, so a scenario with two idle groups works with the existing vocabulary.
- Group alive counts after a fight come from the combat sim; keep fight length short (few men, 9 men each is 100s of ticks, use `aliveMin`).
- A sim-level test of the event shape (`UnitAttacked` emitted once per melee step 1 and once per shot, the reciprocal flag, the recruit flag) cannot be a scenario (events are not an expectation subject): a small Catch2 case in `tests/sim/` over `World::lastEvents` is the only place; the response itself is scenario-checkable.

## 5. Open decisions (for the orchestrator)

1. `leashRadius` number and where it lives: S5 creates `tactics.json`; S2 needs one value. Options: constant in `data::AiSetup`/controller (`kLeashRadius` as a named constant, to be moved in S5) or start `tactics.json` in S2. Recommendation: `assets_src/ai/tactics.json` with the one key from S2 (data rule in CLAUDE.md: stats live in data files), value tuned by owner (start: position radius + 8 tiles?). The player-visible T2 deviation must be in `deviations.md` and accepted first; check #10 lists it.
2. Fight state for the view: add `PlayerView::groupInFight(id)` (small, exposes the exact input of `acceptsGroupOrder`) or approximate by `Group::offenders` / `order`. Recommendation: add the query (it mirrors the order gate, no fog leak).
3. `UnitAttacked` for the melee reciprocal: Remake raises it only for a non-ranged attacker against a warrior victim; current `HandAttacked` raises it for any victim kind? (no: only when `warrior`). Keep as `HandAttacked`, with `reciprocal = true`.
4. Remake's response set at the time of notification is the group state at **that instant**; with the controller after the tick the groups are one tick later (a group could be in a fight by then). Accepted by the ADR (`:59-60`), no action.
5. Victim's own group answer in S2 is Remake's (no T1/T3 strength gate); the ADR's T1 and T3 govern it only from S5/S6.
