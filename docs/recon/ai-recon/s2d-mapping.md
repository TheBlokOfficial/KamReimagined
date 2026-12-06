# S2d mapping: reserved-position scenario for a responding AI group

**Question.** Where the S2d scenario goes, what S2c left, and whether the scenario vocabulary already expresses "a
responding holder keeps its position reserved, no other group takes it while it is away, and it walks back to it".

**Answer in short.** S2c's code and state test are in (`f9e8950`), but it also committed an unfinished probe,
`tests/data/scenarios/ai_leash_returns_to_same_position.json` (description `"probe"`, every expectation
`inside: [0, 0, 0, 0]`). It is `slow`, so the quick suite stayed green, and it **fails on `main`** (run below). S2d
replaces that file with a real scenario. No production code and no new scenario keys are needed: `inside`, `distance`,
`attacking`, `orderDone` with `at`/`by`/`during` cover it. The probe's own trajectory shows a setup trap the new
scenario must avoid (below).

## What S2c left

`docs/sessions/2026-12-05-ai-s2-events-e5a.md:15-18`:

```
yet. S2c: `assets_src/ai/tactics.json` (`leashBeyondRadius` = 8 tiles beyond each position's own radius, deviation #10)
is a rules file, so older saves are refused; controller state v3 holds the responding groups' reservations; leash and
far-fight release return the group to its position. The S2c implementer was stopped near the end: its code and state
test are in and the quick suite was green (1257), but the scenario for a reserved position is not written.
```

`git show --stat f9e8950`: `classic_controller.hpp` +15, `classic_controller.cpp` +121/-16,
`tests/ai/classic_controller_test.cpp` +32 (state v3 round trip, `:41-69`), `ai_leash_returns_to_same_position.json`
+91 (the probe).

## Spec rows

`docs/design/enemy-ai.md:55` (T2 row): "a responding group that gets farther than `leashRadius` from its defence point,
or whose target leaves that zone, is ordered back; it returns to the same position, which stays reserved for it".

`docs/design/enemy-ai.md:73-76`:

```
**Leash and reservation (T2).** A melee group in a fight rejects AI orders (`acceptsGroupOrder`), and a pursuer can
pass `leashRadius` between cycles. So the leash of every `Responding` group is checked on each response pass and on
each cycle, and the return order is re-sent until it is accepted. A reserved position is not free for the re-sort
steal or for idle filling, and training demand counts the reserved group's men as present.
```

`docs/recon/enemy-ai-recon/s2-map.md:189` (S2 mapping on the vocabulary): "for the leash a group expectation `inside`
of the position radius after the return (with `during`) pins it. The **reservation** (other group does not take the
empty position) is observable only via `inside` of a second idle group, so a scenario with two idle groups works with
the existing vocabulary."

`assets_src/ai/tactics.json:3`: `"leashBeyondRadius": 8` (zone = `(radius + 8) * 100` in `diagLength100`).
`assets_src/units/combat.json:17-18` (ranged): `"minRange100": 400`, `"maxRange100": 1099`. ADR-0030 `:61` and
`isClassicCycleTick`: the fill/leash cycle of hand `h` runs when `(tick + h) % 27 == 0`, so hand 1 at ticks 26, 53,
80, 107, ... Training demand (last clause of `:73-76`) is S4, not testable now.

## Code excerpts

`src/ai/src/classic_controller.cpp:71-81` (leash runs on a response pass or the cycle):

```cpp
    void ClassicController::update(const sim::PlayerView& view, CommandSink& sink) {
        std::vector<sim::EntityId<sim::Group>> ordered;
        const bool responded = respondToAttacks(view, sink, ordered);
        const bool cycle = isClassicCycleTick(view.tickCount(), sink.hand());
        if (responded || cycle) {
            leashResponders(view, sink, ordered);
        }
        if (cycle) {
            fillDefencePositions(view, sink);
        }
    }
```

`src/ai/src/classic_controller.cpp:121-131` (only a group already in `m_positionGroups` becomes `Responding`):

```cpp
        const auto order = [&](sim::EntityId<sim::Group> id, const sim::Group& group,
                               sim::EntityId<sim::Unit> attacker) {
            ordered.push_back(id);
            if (const auto held = std::ranges::find(m_positionGroups, id); held != m_positionGroups.end()) {
                m_responding[static_cast<std::size_t>(held - m_positionGroups.begin())] = true;
            }
            if (group.order == sim::GroupOrder::AttackUnit && group.targetUnit == attacker) {
                return;
            }
            static_cast<void>(sink.issue(sim::OrderGroupAttackUnit{.group = id, .target = attacker}));
        };
```

`src/ai/src/classic_controller.cpp:197-231` (leash):

```cpp
        for (std::size_t index = 0; index < m_positionGroups.size(); ++index) {
            const sim::EntityId<sim::Group> id = m_positionGroups[index];
            if (!m_responding[index] || std::ranges::find(ordered, id) != ordered.end()) {
                continue;
            }
            const auto found = std::ranges::find(
                groups, id, &std::pair<sim::EntityId<sim::Group>, const sim::Group*>::first);
            const std::optional<sim::TilePos> leader = view.leaderTile(id);
            if (found == groups.end() || !leader) {
                continue; // the fill pass frees the position of a dead holder
            }
            const sim::Group& group = *found->second;
            const data::AiDefencePosition& position = m_setup.defence[index];
            const sim::TilePos tile = positionTile(position);
            const std::int32_t zone =
                (std::int32_t{position.radius} + std::int32_t{m_tactics.leashBeyondRadius}) * 100;
            const bool attacking = isAttackOrder(group.order) || view.groupInFight(id);
            bool targetInside = true;
            if (group.order == sim::GroupOrder::AttackUnit) {
                const auto enemy = std::ranges::find(
                    enemyTiles, group.targetUnit, &std::pair<sim::EntityId<sim::Unit>, sim::TilePos>::first);
                targetInside = enemy != enemyTiles.end() && sim::diagLength100(enemy->second, tile) <= zone;
            }
            if (attacking && targetInside && sim::diagLength100(*leader, tile) <= zone) {
                continue;
            }
            if (!attacking && isWithinDefenceRadius(position, *leader)) {
                m_responding[index] = false;
            }
            // Resent every pass until accepted: the AI gate refuses a melee group in a fight.
            const bool walkingBack = group.order == sim::GroupOrder::WalkTo && group.orderTile == tile;
            if (!walkingBack && *leader != tile && view.canGroupWalkTo(id, tile)) {
                walkToPosition(sink, id, position);
            }
        }
```

`src/ai/src/classic_controller.cpp:247-287` (holder loop with far-fight release, and the re-sort steal; both skip a
responding position):

```cpp
        for (std::size_t index = 0; index < count; ++index) {
            sim::EntityId<sim::Group>& holder = m_positionGroups[index];
            const OwnGroup* group = holder.empty() ? nullptr : findGroup(groups, holder);
            if (group == nullptr) {
                holder = {};
                m_responding[index] = false;
                continue;
            }
            if (m_responding[index]) {
                continue; // the leash owns its walk
            }
            const data::AiDefencePosition& position = m_setup.defence[index];
            const sim::TilePos tile = positionTile(position);
            // Release of far fights: a holder fighting on its own, or sent after a target beyond the radius,
            // no longer holds the position.
            const std::optional<sim::TilePos> leader = view.leaderTile(holder);
            if (view.groupInFight(holder) ||
                (group->attacking && leader && !isWithinDefenceRadius(position, *leader))) {
                holder = {};
                continue;
            }
            if (group->idle && view.leaderTile(holder) != tile && view.canGroupWalkTo(holder, tile)) {
                walkToPosition(sink, holder, position);
            }
        }

        // List order is priority: an empty position takes the group of the next later position of its type,
        // which may be empty too, so a gap moves down the list one position per cycle. The group walks on
        // the next cycle, once idle.
        for (std::size_t index = 0; index < count; ++index) {
            if (!m_positionGroups[index].empty()) {
                continue;
            }
            for (std::size_t later = index + 1; later < count; ++later) {
                if (m_setup.defence[later].groupType == m_setup.defence[index].groupType &&
                    !m_responding[later]) {
                    m_positionGroups[index] = std::exchange(m_positionGroups[later], {});
                    break;
                }
            }
        }
```

`src/ai/src/classic_controller.cpp:296-314` (idle fill: first idle group in slot order picks; a responding position
accepts nobody):

```cpp
        for (OwnGroup& group : groups) {
            const std::optional<data::UnitGroupType> type = view.groupType(group.id);
            const std::optional<sim::TilePos> from = view.leaderTile(group.id);
            if (!group.idle || !type || !from ||
                std::ranges::find(m_positionGroups, group.id) != m_positionGroups.end()) {
                continue;
            }
            const data::AiTroopParams& troops = m_setup.troops[static_cast<std::size_t>(*type)];
            std::optional<std::size_t> best;
            std::int32_t bestDistance = 0;
            for (std::size_t index = 0; index < count; ++index) {
                const data::AiDefencePosition& position = m_setup.defence[index];
                // KaM Remake CanAccept: a held position takes only a 1-man group, and only below its size.
                const bool accepts =
                    !m_responding[index] && (m_positionGroups[index].empty() ||
                                             (group.members == 1 && men[index] < troops.groupSize));
                if (!accepts || position.groupType != *type) {
                    continue;
                }
```

## The committed probe and what its run shows

`tests/data/scenarios/ai_leash_returns_to_same_position.json:29-34` (setup; `:35-90` are 54 placeholder entries):

```json
  "players": [ { "hand": 0 }, { "hand": 1, "ai": { "defence": [ { "at": [8, 8], "facing": "E", "group": "melee", "radius": 3 } ] } } ],
  "groups": [
    { "id": "archer", "type": "bowman", "owner": 0, "at": [17, 8], "count": 1, "columns": 1, "facing": "W" },
    { "id": "holder", "type": "sword_fighter", "owner": 1, "at": [8, 8], "count": 3, "columns": 3, "facing": "E" }
  ],
  "orders": [ { "tick": 40, "group": "archer", "attackUnit": "holder" }, { "tick": 75, "group": "archer", "walk": [46, 8], "facing": "E" } ],
```

Run on 2026-12-06 (`build/debug/tests/kr_content_tests.exe "slow scenario ai_leash_returns_to_same_position"`,
`KR_KAM_REMAKE_DIR` from the cache): **fails**, every `inside` entry; every `attacking: "archer"` entry passes. Holder
leader by tick: 40 (10,7), 80 (14,7), 120 (18,7), 200 (26,7), 300 (36,7); archer 80 (17,8), 120 (21,8), 300 (39,8).
So the holder chases 28 tiles, far past the 11-tile zone, and never walks back.

Likely cause (not verified by a second run, which needs a scenario file in the tree): the archer starts 9 tiles from
the holder, inside bowman range (`maxRange100` 1099), and shoots on its own before hand 1's first cycle (tick 26). The
holder already moves east by tick ~20, so it answers as the **victim's group** while not yet in `m_positionGroups`;
`order` (`:124-126`) sets no `Responding` flag, the fill pass never assigns a non-idle group, and the leash
(`:199`) never looks at it. That is T2 as written (only a position's group is leashed), so the probe's setup, not the
code, is wrong. If the corrected setup below still shows no return, it is an S2c code defect for a fix session, not a
reason to loosen the scenario.

## Vocabulary

Sufficient; nothing to add first. Relevant rows of `tests/data/scenarios/README.md`: `:249-251` (`at`, `by`,
`during`), `:276` `orderDone`, `:278` `inside`, `:279` `distance`, `:284` `attacking`; `players[].ai.defence` at
`:98`; orders `attackUnit` and `walk` as in the probe. Model file:
`tests/data/scenarios/ai_attack_holder_within_radius_answers.json` (40 lines, S2b, measured-tick style).

## Proposed scenario (implementer measures the ticks)

One file replacing the probe (same name or `ai_leash_reserves_position.json`; remove the probe either way), not
`slow` if it stays under ~1 s:

- Hand 1: one `melee` position, e.g. at (8, 8), radius 3 (zone 11 tiles). Group `holder` (sword_fighter, 3 men) on
  the position, listed **first** (idle fill takes groups in slot order, `:296`). Group `spare` (sword_fighter, 3 men)
  idle outside the radius, e.g. at (3, 14); a held position refuses a group of more than 1 man (`:309-311`), so before
  the attack it stays put.
- Hand 0: `archer` (bowman, 1 man) starting beyond 11 tiles from the holder (e.g. (30, 8)), so it cannot shoot before
  tick 26; `attackUnit: "holder"` after tick 26 (e.g. 40), then a `walk` east once the holder chases, so the target
  leaves the zone (or let the holder catch it and kill it, leaving it idle outside the radius; both reach the leash
  branch).
- Expectations: `holder` `attacking: "archer"` shortly after the first shot (measured tick, `at`/`during`); `holder`
  outside the radius at some measured tick (pins that it actually left; `distance` or `inside` of a rectangle away from
  the position); `spare` `during` [attack tick, end] `inside` its start rectangle (the reservation: without it the
  far-fight release at `:263-266` frees the position on the next cycle and `spare` walks there); `holder` `by` a
  measured tick `inside` the radius rectangle [5, 5, 11, 11] with `orderDone: true`.
- Optional second file for the re-sort steal (`:282`): two melee positions, holder of position 0 dies while holder of
  position 1 responds; position 1's group is not moved up. Only if the orchestrator wants it; the brief's goal is the
  idle-fill case.

## Size

Beyond the excerpts the implementer reads: README scenario format and `groups`/`orders` key tables (~100 lines), the
S2b model file (40), the probe (91, to replace), `isClassicCycleTick` and `isWithinDefenceRadius` in
`src/ai/include/kr/ai/classic_controller.hpp` (~20): about **250 lines**. Writes: one scenario JSON of ~45 lines and
deletes the probe (91); no C++. Tick measurement is iterative (a few test runs). Proposed size **250/45**, no split.
