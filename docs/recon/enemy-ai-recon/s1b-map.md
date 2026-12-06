# ADR-0030 S1b mapping: defence fill rule

Pinned to `6795978`. Read-only mapping; excerpts are verbatim, lines refer to that commit.

## 1. Spec rows S1b must implement

`docs/decisions/0030-enemy-ai.md:142`:

> | S1b | Fill rule with re-sort, 1-man split-link and formation; distance function; scenario `players[].ai.defence` and group expectations | `ai`, `content` scenario | ~250 |

`docs/decisions/0030-enemy-ai.md:81-83` (determinism and distance):

> Distances use one integer function, `max * 100 + min * 41` against `radius * 100`. Iteration by slot; ties by distance, then position list order, then slot.

`docs/decisions/0030-enemy-ai.md:129-131` (the fill rule is classic-controller-only, not library):

> what is campaign-only (`SET_AI_*` import, the defence-position fill rule, the attack schedule, Remake-exact timers) stays in the classic controller on top of it.

`docs/design/enemy-ai.md:27-32` (Observable, pinned by scenarios):

> - defence positions: list order is fill priority; an idle group takes the closest free position of its group type, a
>   newly equipped warrior the first free one by list order; each cycle an empty position takes the group of a lower
>   position of the same type (re-sort); a position is restocked up to its `TROUP_PARAM` size, and a position below that
>   size accepts only 1-man groups, a larger group splitting and linking; `TROUP_PARAM` also sets the units per row,
>   sent as `OrderGroupFormation`; a position whose group fights farther away than its radius is released (T2 replaces
>   this for `Responding` groups only);

`docs/design/enemy-ai.md:33-34` (distance):

> - distances: radius, closest-position and closest-target tests use Remake's diagonal metric (long axis plus 0.41 times
>   the short axis); the distance to a house counts to its nearest cell;

`docs/design/enemy-ai.md:72-75` (reservation; T2 is S2, but the fill must leave a hook): "A reserved position is not free for the re-sort steal or for idle filling, and training demand counts the reserved group's men as present."

`docs/design/enemy-ai.md:245-250` (scenario vocabulary):

> `players[].ai` makes the hand an AI hand (replacing the reserved `controller` key) and mirrors `SET_AI_*`: `startPosition`, `armyType`, `noBuild`, `autoRepair`, `ignoreFog`, `character`, `defence` (`at`, `facing`, `group` `melee|antiHorse|ranged|mounted`, `radius`, `line` `front|back`), `attacks` (...). Expectations: `{ "hand": n, "aiPosition": i, "held": true }` (a living group assigned and on its slots), `aiAttacksFired`, and the existing group, house and area checks.

`docs/design/enemy-ai.md:255-257` (scenarios): "a position fills on the hand's cycle tick and not one tick earlier; positions filled by priority; a new warrior goes to the first free position, not the closest; the radius boundary of the distance metric".

Research numbers, `docs/research/kam-remake/ai-army-behaviour.md`:

- `:18-20` formation 9 men, 3 per row default; list order = priority, first defined filled first (`KM_AIDefensePos.pas:223-224, :485`).
- `:41-45` idle group: nearest free position of its type, OR a position whose group has fewer than 9 men and accepts only groups of exactly one man (`:177-189, :334-374`); a group that kept its position gets the walk order repeated each cycle when idle (`:204-207`).
- `:47-51` `AI_LINK_IDLE = False` (idle groups never merged); a trained warrior takes the first free position of its type, not the closest (`AI_FILL_CLOSEST_EQUIPPED = False`), appended to an existing group by link or split (`:377-390`); re-sort: "an empty slot steals the group of a lower slot of the same type (`:485-494`)".
- `ai-mission-settings.md:25` TROUP_PARAM `g n r`: group type, size n, units per row r; default 9, 3. `:52`: 175 x 4 lines, almost all `9 3`, 32 lines differ (10 files, e.g. TPR06).
- `:35-39` a group fighting or attacking whose position is more than `Radius` from the defence point is dropped (`:196-200`): not S1b (T2/S2), but "radius" test uses the metric.

Differs from the S1a simple pass:

1. Position radius/size aware: a position holds up to `troops[type].groupSize` men, not "one group per position".
2. A position below size accepts a 1-man group (split off, link into the position's group).
3. Re-sort each cycle: empty position steals the group of a LATER (lower-priority) position of the same type.
4. Formation: `OrderGroupFormation` to `troops[type].unitsPerRow` for a group that takes a position.
5. Radius boundary of the distance metric tested in scenarios.
6. Scenario `players[].ai.defence` and group expectations.

Not in S1b (no spec): "newly equipped warrior takes the first free position by list order" needs the barracks (S4); T2 reservation (S2); front/back line matters only for attacks (S3), so S1b only carries `backLine`.

## 2. Excerpts

### 2.1 Current controller: state and fill pass

`src/ai/include/kr/ai/classic_controller.hpp:38-49` (members; the whole header is 56 lines):

```cpp
        // The group holding each defence position, by setup().defence index; empty for a free one.
        [[nodiscard]] const std::vector<sim::EntityId<sim::Group>>& positionGroups() const noexcept {
            return m_positionGroups;
        }

    private:
        // ADR-0030 S1a: frees the positions of dead groups, then sends every idle group without one to the
        // closest free position of its type it can walk to (ties by list order). S1b brings the fill rule.
        void fillDefencePositions(const sim::PlayerView& view, CommandSink& sink);

        data::AiSetup m_setup;
        std::vector<sim::EntityId<sim::Group>> m_positionGroups;
```

`src/ai/src/classic_controller.cpp:11-74` (fill pass; state v2):

```cpp
        // Version 2: the group holding each defence position (S1a-3); version 1 had no state.
        constexpr std::uint32_t kStateVersion = 2;
        constexpr std::size_t kIdBytes = 8;
...
    void ClassicController::update(const sim::PlayerView& view, CommandSink& sink) {
        if (!isClassicCycleTick(view.tickCount(), sink.hand())) {
            return;
        }
        fillDefencePositions(view, sink);
    }

    void ClassicController::fillDefencePositions(const sim::PlayerView& view, CommandSink& sink) {
        std::vector<sim::EntityId<sim::Group>> living;
        std::vector<sim::EntityId<sim::Group>> idle;
        view.forEachOwnGroup([&](sim::EntityId<sim::Group> id, const sim::Group& group) {
            living.push_back(id);
            if (group.order == sim::GroupOrder::None) {
                idle.push_back(id);
            }
        });
        for (sim::EntityId<sim::Group>& holder : m_positionGroups) {
            if (!holder.empty() && std::ranges::find(living, holder) == living.end()) {
                holder = {};
            }
        }
        for (const sim::EntityId<sim::Group> group : idle) {
            const std::optional<data::UnitGroupType> type = view.groupType(group);
            const std::optional<sim::TilePos> from = view.leaderTile(group);
            if (!type || !from || std::ranges::find(m_positionGroups, group) != m_positionGroups.end()) {
                continue;
            }
            std::optional<std::size_t> best;
            std::int32_t bestDistance = 0;
            for (std::size_t index = 0; index < m_setup.defence.size(); ++index) {
                const data::AiDefencePosition& position = m_setup.defence[index];
                const sim::TilePos tile{position.x, position.y};
                if (!m_positionGroups[index].empty() || position.groupType != *type) {
                    continue;
                }
                // Strictly closer only, so a tie keeps the earlier position in the list.
                const std::int32_t distance = sim::diagLength100(*from, tile);
                if ((!best || distance < bestDistance) && view.canGroupWalkTo(group, tile)) {
                    best = index;
                    bestDistance = distance;
                }
            }
            if (best) {
                const data::AiDefencePosition& position = m_setup.defence[*best];
                m_positionGroups[*best] = group;
                static_cast<void>(sink.issue(
                    sim::OrderGroupWalk{.group = group,
                                        .tile = {position.x, position.y},
                                        .direction = static_cast<sim::Direction>(position.direction)}));
            }
        }
    }
```

Save of the state (`:92-123`): `u32 count`, then per position `u32 slot, u32 generation`; restore refuses a different count, a malformed empty id, or a group on two positions. Note: S1a holds a position by its group, and sends the walk once (no repeat of the walk for an idle holder whose group stopped, which Remake's `:204-207` does).

### 2.2 Setup data

`src/data/include/kr/data/ai_setup.hpp:16-43` (all fields S1b needs exist; `radius` and `backLine` unused so far):

```cpp
    struct AiDefencePosition {
        std::uint16_t x = 0;
        std::uint16_t y = 0;
        std::uint8_t direction = 0; // 0..7, N then clockwise to NW, as the script writes it
        UnitGroupType groupType = UnitGroupType::Melee;
        std::uint16_t radius = 0;
        bool backLine = false; // type 1 (back) rather than 0 (front)
    };
    struct AiTroopParams {
        std::uint16_t groupSize = 9;
        std::uint16_t unitsPerRow = 3;
    };
    struct AiSetup {
        std::uint16_t startX = 1; // SET_AI_START_POSITION, 0-based
        std::uint16_t startY = 1;
        std::array<AiTroopParams, kUnitGroupTypeCount> troops{}; // by UnitGroupType
        std::vector<AiDefencePosition> defence;                  // list order is fill priority
    };
```

`TROUP_PARAM` is already imported: `src/content/src/mission_ai.cpp:70-75`.

### 2.3 Group order API

`src/sim/include/kr/sim/command.hpp:46-62` (walk and formation) and `:251-260` (split and link):

```cpp
    struct OrderGroupWalk {
        EntityId<Group> group;
        TilePos tile;                       // a vertex of the map
        std::optional<Direction> direction; // none: keep the group's direction
    };
    struct OrderGroupFormation {
        EntityId<Group> group;
        std::int8_t turnSteps = 0; // x 45 degrees clockwise
        std::int16_t rowDelta = 0; // change of units per row
    };
    // ui-gaps.md section 1: the group splits in two at once; `single` splits off its last member alone.
    struct OrderGroupSplit {
        EntityId<Group> group;
        bool single = false;
    };
    // ui-gaps.md section 1: `group` joins `target` at once, its members at the end of the target's list.
    struct OrderGroupLink {
        EntityId<Group> group;
        EntityId<Group> target;
    };
```

Semantics read in `sim` (facts, not excerpts):

- Split (`src/sim/src/group_split.cpp:18-95`): needs >= 2 members; `single` moves the LAST member alone; the new group id is returned only to `World::orderGroupSplit`, the command gives no reply. The controller sees it next cycle as a new idle group (event `GroupSplit{source, created, owner, single}` exists in `World` events but `PlayerView` passes no events yet). Split is refused while the leader storms. The created group copies the source's order via `copyOrderFrom`, so a split of an idle group gives an idle group; a split of a walking group gives a walking group.
- Link (`group_link.cpp:14-47`): silently refused unless both groups are alive, the same owner (`mayOrderGroup`), same `groupType` of the first member, `source != target`. Source members are appended to the target; the source group dies (`GroupDied`); the target repeats its order, so members walk to the target's formation. Applies when the command applies (step 11 of the next tick), not at once.
- Formation (`src/sim/src/group_order.cpp:232-252`): `unitsPerRow` = clamp(current + rowDelta, 1, min(members, 255)); sets `manualFormation = true`; and reissues a walk to `orderTile` (kind `Halt` for a standing group), i.e. a standing group becomes ordered and not idle for a moment. So the AI must send the formation as `rowDelta = want - group.unitsPerRow` (the `Group` is readable through `forEachOwnGroup`), and the clamp by member count means a 1-man group stays at 1 per row.
- Gate: all three are in `world.cpp:42-43` (the non-terrain "player command" list) and run through `mayOrderGroup(hand, group)`; an `Ai` hand's group order is also gated by `acceptsGroupOrder` (fighting melee refuses AI orders).

### 2.4 `PlayerView` and `CommandSink`

`src/sim/include/kr/sim/player_view.hpp:44-58`:

```cpp
        void forEachOwnUnit(const Visitor<Unit>& visit) const;
        void forEachOwnGroup(const Visitor<Group>& visit) const;
        void forEachOwnHouse(const Visitor<House>& visit) const;
        ...
        [[nodiscard]] std::optional<data::UnitGroupType> groupType(EntityId<Group> id) const noexcept;
        [[nodiscard]] std::optional<TilePos> leaderTile(EntityId<Group> id) const noexcept;
        [[nodiscard]] bool canGroupWalkTo(EntityId<Group> id, TilePos tile) const noexcept;
```

`forEachOwnGroup` gives `const Group&`, so `members.size()`, `unitsPerRow`, `order`, `orderTile`, `offenders` are all readable. `src/ai/include/kr/ai/command_sink.hpp:14-29`: `bool issue(const sim::Command&)` (refuses only terrain edits; no result of the apply) and `hand()`. Missing for S1b: a way to read a group's member count by id without the visitor (not needed; the pass already visits all), and group-created events (not needed if the controller re-reads state each cycle).

`src/sim/include/kr/sim/direction.hpp:51-57`: `diagLength100(TilePos a, TilePos b)` = `100 * max + 41 * min`. Radius test: `diagLength100(...) <= radius * 100` (ADR: "against `radius * 100`").

### 2.5 Scenario harness

`ScenarioPlayer` (`src/content/include/kr/content/scenario_file.hpp:88-94`): `hand`, `allyOf`, `houseLock`, `unlockRule`, `goals`; no AI.

Parser (`src/content/src/scenario_parse_world.cpp:87-119`): the `controller` key is rejected by name as unsupported, the allowed keys are `hand, allyOf, houseLock, unlockRule, goals`:

```cpp
        if (!isObject(value, path) || !unsupported(value, path, {"controller"}) ||
            !keys(value, path, {"hand", "allyOf", "houseLock", "unlockRule", "goals"}) ||
```

Build (`src/content/src/scenario_build.cpp:137-190`, `:331-340`, `:400`): loops over `file.players` for hand range, allies, locks, rules. Nothing sets `HandController::Ai` there (only `src/content/src/world_assembly.cpp:473` does, from `OriginalMap::aiSetups`, `original_map.hpp:185`). `Scenario` (`scenario.hpp:33-47`) has no `aiSetups`.

Run (`scenario.hpp:88-111`, `scenario_run.cpp:45-62`): `ScenarioRun(Scenario&, CommandSource controllers = {}, log*)`; `start()` runs controllers once before the first tick; `advance()` -> `runCommandTick` runs them after every tick. Builders: `controllerSource(ControllerSet)` and `makeControllers(const MissionAiSetups&)` (`src/content/include/kr/content/controller_set.hpp:16-24`, `controller_set.cpp:12-37`); `MissionAiSetups = std::array<std::optional<data::AiSetup>, kMaxPlayers>` (`original_map.hpp:40`).

Test harness (empty today), `tests/content/scenario_files_test.cpp:78-83` and `:118`:

```cpp
    // The controllers of a loaded save. Scenario files declare no AI yet (ADR-0030 S1a), so the parts, and
    // the set, are empty and the run keeps no controller source.
    ControllerSet restoredControllers(const std::vector<SavedController>& parts) {
        return std::make_shared<std::vector<kr::ai::Assignment>>(
            restoreControllers(parts, kr::ai::ControllerFactory{}));
    }
...
        const ControllerSet controllers = std::make_shared<std::vector<kr::ai::Assignment>>();
```

Uses: `runRecorded` (`:65-76`, new run with `controllerSource(controllers)`, `start()`), the save/load check (`:193`, `:209-225`: `restoredControllers(savedControllers)`, no `start()`), and the replay check in `tests/content/scenario_support.hpp:91-104` (`.controllers = {}`, by design). The factory passed is an empty `ai::ControllerFactory{}`, so a save part is dropped; S1b must pass `ai::makeController`, as `src/game/src/shell.cpp:765` does.

### 2.6 Expectation table (ADR-0017)

`ScenarioGroupExpect` (`scenario_file.hpp:290-310`): `alive`, `aliveMin`, `aliveMax`, `orderDone`, `onSlots`, `inside`, `distance`, `movedSince`, `projectilesMin`, `conditionMin/Max`, `foodRequested`, `canOrderWalk`. Table rows are in `src/content/src/scenario_expect_table.cpp:822-860` (`{"name", kGroup, parseFn, checkFn}`; `inside` and `distance` check every living member). Parse `src/content/src/scenario_parse_expect.cpp:195` (subject kinds `group, unit, house, area, tile, units, groups, hand`), `:294` (group conditions). `groupOnSlots` is at `scenario_expect_table.cpp:~493` and uses `c.group->unitsPerRow`. Missing for S1b: a `unitsPerRow` group condition (to pin formation) and a hand-subject `aiPosition` row; `alive`/`inside`/`onSlots` already pin a held position.

Existing AI tests: `tests/ai/classic_controller_test.cpp` (factory round trip, cycle tick); no scenario file has `ai` yet.

## 3. Findings

**Placement.**

- Fill rule goes in `ClassicController` (`ai`), next to `fillDefencePositions`; the distance and `groupSize` come from `AiSetup`, no new data fields. Split `fillDefencePositions` into helpers (free by dead groups, re-sort, fill idle) in a new `src/ai/src/defence_fill.cpp` if `classic_controller.cpp` passes ~250 lines.
- Scenario `players[].ai`: `ScenarioPlayer` gets an `std::optional<data::AiSetup>`; the parser maps `defence`, `character.troups`, `startPosition`; the build puts it into `Scenario` (new `aiSetups` array of the `MissionAiSetups` type) and sets `HandController::Ai`; the test harness builds `makeControllers(scenario.aiSetups)`. Reuse `MissionAiSetups`, `makeControllers`, `controllerSource`.

**Reuse.** `diagLength100`, `OrderGroupSplit/Link/Formation` (no new command), `ScenarioGroupExpect::inside/alive/onSlots`, state v2 map. No new `World`, `House` or `Unit` field.

**Risks.**

1. No command feedback: split and link apply next tick; the controller must plan across cycles (cycle 1 split, cycle 2 sees the new idle 1-man group and links it). Remake does both at once, so the timing is visible: a scenario should pin the tick; this is a decision (below).
2. `OrderGroupFormation` reissues a walk, so the group is not idle for a cycle step; send it together with the walk (same pass) and do not count a `Halt`-kind order group as unassigned.
3. Re-sort and a group with a walk order: the S1a pass takes only `GroupOrder::None` groups; a group walking to its position is not idle, so re-sort must act on position holders (walking or standing), not on idle groups only.
4. State v2 holds one group per position. With "a position holds up to N men", the held group is still one (extra men join it by link), so v2 stays valid; if "linked group" ids change (the source dies in a link), the position id is the target and stays.
5. Save: the 1-man split makes a pending command in the world queue; the existing save check covers pending commands in the world blob.
6. Scenario hand with `HandController::Ai` changes `acceptsGroupOrder` for its groups (fighting melee refuses), only visible in fights.
7. Re-reading `canGroupWalkTo` each cycle for re-sort costs a pathfinder query per candidate; position lists are small (<= ~30), fine.

**Proposed split.**

- S1b-1 (~150 lines, scenario harness): `players[].ai` parse (`defence`, `character` troups, `startPosition`), build to `Scenario::aiSetups` and `HandController::Ai`, harness builds controllers (`makeController` factory in the save check), a group expectation `unitsPerRow`; files `scenario_file.hpp`, `scenario_parse_world.cpp`, `scenario_build.cpp`, `scenario.hpp`, `scenario_expect_table.cpp`, `tests/content/scenario_files_test.cpp`. Visible: an S1a scenario (a group walks to its position on cycle tick 27) runs with all common checks.
- S1b-2 (~200 lines, `ai`): radius metric helper, re-sort of empty positions by later same-type positions, formation order on taking a position, size-aware position (a group of `groupSize` men is "full"); files `classic_controller.{hpp,cpp}`, a helper file. Visible: scenarios for priority, re-sort, radius boundary.
- S1b-3 (~200 lines, `ai`): 1-man split-link (idle group > 1 man splits its last man to a position below size, then links), state unchanged or v3 if a "pending link" is kept; scenarios for the 9-man cap and the 1-man link.

**Suggested scenario files** (`tests/data/scenarios/`, numbers from the research):

- `ai_defence_fills_on_cycle_tick.json`: hand 1 AI with one melee position `radius 1`, an idle melee group; walks at tick 27 `(tick + hand) % 27 == 0` (hand 1: tick 26), not one earlier; `orderDone` at the end and `inside` the radius.
- `ai_defence_fill_priority.json`: three melee positions, groups of 9, the first listed is filled first; with two groups, the nearer position by `diagLength100` wins for an idle group (the tie goes to list order).
- `ai_defence_distance_metric.json`: two positions at `(dx 10, dy 0)` = 1000 and `(dx 8, dy 8)` = 1128 so the first wins although Chebyshev ties (pins `100 * max + 41 * min`).
- `ai_defence_resort_takes_lower_group.json`: position 1 empty (its group killed or left) and position 3 held: after one cycle position 1 holds the group of position 3 (research `:485-494`).
- `ai_defence_one_man_split_link.json`: position of size `TROUP_PARAM 4 2` held by a 3-man group and an idle 1-man group: the 1-man group joins it (alive 4, `unitsPerRow` 2, `onSlots`); a 2-man idle group does not join it (it takes another position or none).
- `ai_defence_troup_param_row.json`: `TROUP_PARAM 0 9 3` default and a 5-man group takes a position: `unitsPerRow` 3 after the walk.

## Open decisions

1. Timing of split-link: Remake splits and links in one tick (no queue delay); with the one-tick command delay, split and link take two cycles (54 ticks) unless the controller issues split then link in one pass (impossible without the new group's id). Options: accept two cycles (recommended; the fill is already visible only at cycle ticks), or add a result of `GroupSplit` to `PlayerView`.
2. Whether S1b takes the re-sort into the position-to-group map only (recommended) or also moves groups already standing (Remake sends the walk order to the stolen group at once; recommended: same).
3. Whether scenario `character` is limited to `troups` in S1b (recommended; the rest of `character` comes with S4).
