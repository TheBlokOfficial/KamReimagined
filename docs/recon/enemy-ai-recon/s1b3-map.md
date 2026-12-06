# ADR-0030 S1b-3 mapping: defence fill, split-link of a larger group

Pinned to `37f1349`. Read-only mapping; excerpts are verbatim, lines refer to that commit. It replaces the stale excerpts of [s1b-map.md](s1b-map.md) (written before S1b-1 and S1b-2).

## 0. Finding that changes the goal

The brief's goal ("an idle group with more than 1 man splits its last man off and links him to a position below size") is **not what Remake's classic AI does**. Checked against the reference copy (the research row was thin, so a quick read was needed; behaviour only):

- `KM_AIDefensePos.pas:177-189` `CanAccept`: a held position accepts a group only when `aGroup.Count = 1` (comment: "it did not link big groups to filled Positions") and the holder has fewer than `maxUnits` men.
- `KM_AIDefensePos.pas:334-374` `FindPlaceForGroup` therefore hands only 1-man groups to `RestockPositionWith`; in `:377-390`, `Needed = size - holder.Count >= 1` and `aGroup.Count = 1 <= Needed`, so the branch `OrderSplitLinkTo(..., Needed)` (`:386`) is never reached from the classic fill.
- The only other caller of `RestockPositionWith` is `KM_AIGeneral.pas:355`, behind `AI_LINK_IDLE` (False, `:343`).
- Where a split does exist (`OrderSplitLinkTo`, `KM_UnitGroup.pas:1852-1877`) it moves the **last `aCount` members** (`Needed`, not "one man") and calls `OrderHalt` on both groups, not a walk repeat.
- A larger idle group with no free position of its type simply stays where it is (no split, no link); a larger idle group takes only an EMPTY position (`CanAccept` with `CurrentGroup = nil`).

So what S1b-2 already does (whole 1-man group linked to a holder below size, `classic_controller.cpp:129-131, 155-160`) is the complete Remake classic rule. `docs/design/enemy-ai.md:24-25` ("a larger group splitting and linking") and `s1b-map.md` section 1 row 2 repeat the misreading of `:377-390`. The split-link would be a **player-visible deviation** (a surplus group trickles into a position it cannot otherwise join), to be proposed in `deviations.md` and accepted first (CLAUDE.md "Deviations"). See Open decisions.

## 1. Spec rows

`docs/research/kam-remake/ai-army-behaviour.md:19` formation 9 men, 3 per row default, list order = priority (`KM_AIDefensePos.pas:223-224, :485`).

`ai-army-behaviour.md:41-45` (Obs): idle group takes the nearest free position of its type, or a position whose group has fewer than 9 men and accepts only groups of exactly one man (`:177-189, :334-374`).

`ai-army-behaviour.md:47-51` (Int): `AI_LINK_IDLE = False` (`KM_AIGeneral.pas:79`), idle groups are never merged; a trained warrior takes the first free position of its type, "appended to an existing group by link or split (`:377-390`)"; re-sort `:485-494`.

`docs/design/enemy-ai.md:27-32` (the row S1b-3 was written from): "a position is restocked up to its `TROUP_PARAM` size, and a position below that size accepts only 1-man groups, a larger group splitting and linking". The last clause has no support in `CanAccept` (section 0).

`docs/design/enemy-ai.md:255-257` scenarios: fill on the cycle tick and not one earlier; priority by list order; radius boundary.

`ai-mission-settings.md:25` TROUP_PARAM `g n r` (type, size, units per row); default 9, 3.

## 2. Current fill pass (`src/ai/src/classic_controller.cpp`)

State: `m_positionGroups` (one holder group id per defence position, `kStateVersion = 2`, `:14`). Helper structs `:17-54`:

```cpp
        // What the fill pass reads of an own group, taken once per cycle.
        struct OwnGroup {
            sim::EntityId<sim::Group> id;
            std::uint32_t members = 0;
            std::uint8_t unitsPerRow = 1;
            bool idle = false;
        };
...
        void raiseFormation(CommandSink& sink, OwnGroup& group, std::uint32_t members,
                            std::uint16_t unitsPerRow) {
            const std::uint32_t target = std::min<std::uint32_t>({unitsPerRow, members, 255});
            if (target <= group.unitsPerRow) {
                return;
            }
            static_cast<void>(sink.issue(sim::OrderGroupFormation{
                .group = group.id, .rowDelta = static_cast<std::int16_t>(target - group.unitsPerRow)}));
            group.unitsPerRow = static_cast<std::uint8_t>(target);
        }
```

Cycle gate and the group snapshot, `:62-78`:

```cpp
    void ClassicController::update(const sim::PlayerView& view, CommandSink& sink) {
        if (!isClassicCycleTick(view.tickCount(), sink.hand())) {
            return;
        }
        fillDefencePositions(view, sink);
    }
...
        view.forEachOwnGroup([&](sim::EntityId<sim::Group> id, const sim::Group& group) {
            groups.push_back({.id = id,
                              .members = static_cast<std::uint32_t>(group.members.size()),
                              .unitsPerRow = group.unitsPerRow,
                              .idle = group.order == sim::GroupOrder::None});
        });
```

Walk repeat of holders (`:79-93`) and re-sort (`:95-108`) come before the part S1b-3 touches. The idle-group pass, `:110-161` (the hook is marked):

```cpp
        // The men at each position, counting the 1-man groups linked to it in this pass.
        std::vector<std::uint32_t> men(count, 0);
        for (std::size_t index = 0; index < count; ++index) {
            if (const OwnGroup* holder = findGroup(groups, m_positionGroups[index]); holder != nullptr) {
                men[index] = holder->members;
            }
        }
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
                    m_positionGroups[index].empty() || (group.members == 1 && men[index] < troops.groupSize);
                if (!accepts || position.groupType != *type) {
                    continue;
                }
                // Strictly closer only, so a tie keeps the earlier position in the list.
                const std::int32_t distance = sim::diagLength100(*from, positionTile(position));
                if ((!best || distance < bestDistance) &&
                    view.canGroupWalkTo(group.id, positionTile(position))) {
                    best = index;
                    bestDistance = distance;
                }
            }
            if (!best) {
                continue;                       // <-- a larger group with only held, below-size positions ends here
            }
            const sim::EntityId<sim::Group> holderId = m_positionGroups[*best];
            if (holderId.empty()) {
                m_positionGroups[*best] = group.id;
                men[*best] = group.members;
                // The formation repeats the walk just sent, so it applies at the position.
                walkToPosition(sink, group.id, m_setup.defence[*best]);
                raiseFormation(sink, group, group.members, troops.unitsPerRow);
                continue;
            }
            // Restock: the 1-man group joins the holder, whose formation then counts it.
            static_cast<void>(sink.issue(sim::OrderGroupLink{.group = group.id, .target = holderId}));
            men[*best] += 1;                    // <-- hook: the combined command replaces/extends this
            if (OwnGroup* holder = findGroup(groups, holderId); holder != nullptr) {
                raiseFormation(sink, *holder, men[*best], troops.unitsPerRow);
            }
        }
```

Notes for the hook (S1b-3, if accepted): the `accepts` test needs a second branch `group.members > 1 && men[index] < groupSize` (held position only; an empty one is already taken whole); the nearest-position rule then applies to the splitting group's leader tile; on a hit issue the combined command, `men[*best] += 1`, `group.members -= 1`, and keep the group in the pass (it is still idle, may split again in the next cycle; in Remake terms it would split once per cycle). `raiseFormation` for the holder is unchanged (the world clamps unitsPerRow to the members, `group_split.cpp:150-155`). Check: after the move the source (members-1) may be 1 man and a position of its own could then be free; the pass visits each group once per cycle so no loop issue. File is 226 lines; a helper file is not needed for this change.

`CommandSink` (`src/ai/include/kr/ai/command_sink.hpp:14-29`, `src/ai/src/command_sink.cpp:7-15`): `issue(const sim::Command&)` queues `IssuedCommand{hand, command}` through the `Enqueue` functor (World::enqueue(hand, ...) in the game, the scenario/test loops elsewhere); only the three terrain edits are refused, **any other alternative of `Command` passes**, so a new alternative needs no change in `ai`. It returns no result and no group id.

`PlayerView` (`src/sim/include/kr/sim/player_view.hpp:22-58`): `hand`, `tickCount`, `forEachOwnGroup` (id and `const Group&`), `groupType(id)`, `leaderTile(id)`, `canGroupWalkTo(id, tile)`, own units/houses, fog and alliance reads. Enough for the combined command; no addition needed.

## 3. Sim command path: split and link

**Queue and apply.** `World::enqueue(hand, command)` pushes `IssuedCommand{hand, command}` into `m_pending` (`src/sim/src/world.cpp:816-818`). `tick()` runs all phases, then the commands last (`world.cpp:994-1008`):

```cpp
        std::ranges::stable_sort(m_pending, {}, &IssuedCommand::hand);
        for (const IssuedCommand& issued : m_pending) {
            std::visit(
                [this, &dirty, hand = issued.hand](const auto& c) {
                    if constexpr (kNeedsHand<std::remove_cvref_t<decltype(c)>>) {
                        apply(hand, c);
                    } else {
                        apply(c, dirty);
                    }
                },
                issued.command);
        }
        m_pending.clear();
```

So a command issued by the controller after tick T (cycle tick) is applied in the command phase of tick T+1 and its effect shows in the state after tick T+1; scenario expectations `at: T+1` see it (`ai_defence_walks_to_position.json`: `orderDone` true at 26, false at 27 for hand 1).

**Command structs** (`src/sim/include/kr/sim/command.hpp:251-271`):

```cpp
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

    // The alternative index is part of the command codec (command_codec.hpp), so alternatives are only ever
    // appended.
    using Command =
        std::variant<SetVertexHeight, ... SetHouseTakeOut, SetWoodcutterMode, OrderGroupSplit, OrderGroupLink>;
```

**`orderGroupSplit`** (`src/sim/src/group_split.cpp:18-95`), the checks and the creation:

```cpp
    EntityId<Group> World::orderGroupSplit(EntityId<Group> id, bool single) {
        const Group* group = m_groups.get(id);
        if (group == nullptr || !m_groups.isAlive(id) || group->members.size() < 2 ||
            m_groups.capacityLeft() == 0) {
            return {};
        }
        ...
        // KaM Remake: a storming leader may not split, which would make withdrawing too easy.
        if (std::holds_alternative<StormAction>(m_units.get(members.front())->action)) {
            return {};
        }
        ...
        if (single) {
            moves[leaderIndex] = true;           // leaderIndex = count - 1: the last member alone
        } else if (differing == 0) { ... last half ... } else { ... first unlike type ... }
        ...
        const EntityId<Group> createdId = createGroupFrom(*group, moved);
        ...
        old.members = std::move(kept);
        old.offenders.clear();
        clampUnitsPerRow(old);
        clampUnitsPerRow(created);
        ...
        orderRepeat(old, false);
        copyOrderFrom(created, old, walkTarget.has_value());
        m_events.emplace_back(
            GroupSplit{.source = id, .created = createdId, .owner = old.owner, .single = single});
        return createdId;
    }

    void World::apply(std::uint8_t hand, const OrderGroupSplit& command) {
        if (mayOrderGroup(hand, command.group)) {
            static_cast<void>(orderGroupSplit(command.group, command.single));
        }
    }
```

`createGroupFrom(like, members)` (`group_split.cpp:102-130`) creates the group in `m_groups` with the owner, direction, unitsPerRow of `like`, `order = None`, then `moveMemberTo(group, id, member)` for each (`:97-100`, appends to `members`, sets `unit.group`). Member order: kept members keep their order; `moved` starts with the new leader, then the other moved ones in list order. `World::orderGroupSplit` is public and returns the new id, but a command cannot return it to the AI, hence the combined command.

**`apply(OrderGroupLink)`** (`src/sim/src/group_link.cpp:14-47`), whole function (the body to share):

```cpp
    void World::apply(std::uint8_t hand, const OrderGroupLink& command) {
        if (command.group == command.target || !mayOrderGroup(hand, command.group) ||
            !m_groups.isAlive(command.target)) {
            return;
        }
        Group& source = *m_groups.get(command.group);
        Group& target = *m_groups.get(command.target);
        const auto& types = m_unitDefinitions.types.types;
        const auto groupTypeOf = [&](const Group& group) {
            return types[static_cast<std::size_t>(m_units.get(group.members.front())->type)].groupType;
        };
        const std::optional<data::UnitGroupType> groupType = groupTypeOf(source);
        if (target.owner != hand || !groupType || groupTypeOf(target) != groupType ||
            source.members.size() + target.members.size() > Group::kMaxMembers) {
            return;
        }
        const std::vector<EntityId<Unit>> moved = std::move(source.members);
        source.members.clear();
        target.members.reserve(target.members.size() + moved.size());
        for (const EntityId<Unit> id : moved) {
            moveMemberTo(target, command.target, id);
            // KaM Remake faces each newcomer as the target's order; ...
            if (auto* order = std::get_if<MemberOrderTask>(&m_units.get(id)->task)) {
                order->faceDir = target.direction;
                order->faceAny = !target.orderFacing;
            }
        }
        clampUnitsPerRow(target);
        // The emptied group goes as the death of its last member removes it.
        m_events.emplace_back(GroupDied{.group = command.group, .owner = source.owner});
        static_cast<void>(m_groups.kill(command.group));
        orderRepeat(target, false);
    }
```

After a link the target keeps its leader, direction and `unitsPerRow` (only clamped to its new member count: `clampUnitsPerRow`, `group_split.cpp:150-155`, bounds `1..members`); newcomers are appended at the end and the target repeats its order (`orderRepeat(target, false)`). `mayOrderGroup` (`group_order.cpp:471-475`): living, owned by the hand, `acceptsGroupOrder` for the hand's controller source (AI hands: a fighting melee group refuses). `Group::kMaxMembers` bounds the merged size.

**Declarations** `world.hpp:622` (`orderGroupSplit`), `:747` (`apply(hand, OrderGroupSplit)`), `:763` (`apply(hand, OrderGroupLink)`), `:865` (`mayOrderGroup`); `GroupSplit` event `world_event.hpp:171-177`. Link emits `GroupDied` for the emptied source, split emits `GroupSplit`.

**Serialisation.** One description per alternative in `src/sim/src/command_visit.hpp:146-151` is shared by the replay codec (`command_codec.cpp:31,46`), the world save of `m_pending` (`world_save.cpp:510-521`) and mission-event actions (`event_state.cpp:33`):

```cpp
        } else if constexpr (std::is_same_v<T, OrderGroupSplit>) {
            EntityId<Group>::visit(ar, command.group);
            ar.value(command.single);
        } else if constexpr (std::is_same_v<T, OrderGroupLink>) {
            EntityId<Group>::visit(ar, command.group);
            EntityId<Group>::visit(ar, command.target);
        } else {
            static_assert(command_visit_detail::kAlwaysFalse<T>,
                          "visitCommand: a Command alternative without an encoding");
```

Wire layout: `u8 hand, u8 alternative index, fields` (`command_visit.hpp:164-183`); load of an unknown index fails (`emplaceAlternative`, `:158-162`).

## 4. Where a new command kind must be registered

Compile-enforced (a miss fails the build or a test):
1. `src/sim/include/kr/sim/command.hpp:264-271`: the struct and **a new LAST alternative** of `Command` (indices are the wire format; appending only).
2. `src/sim/src/command_visit.hpp:146-155`: a `visitCommand` branch (the `static_assert` fails otherwise); this one place covers replay codec, save of `m_pending`, schema fingerprint and event actions.
3. `src/sim/src/world.cpp:26-43`: add to `kNeedsHand` (else `apply(c, dirty)` has no overload and the build fails).
4. `src/sim/include/kr/sim/world.hpp:~745-763`: declare `void apply(std::uint8_t hand, const <Cmd>& command)`; implement next to `group_link.cpp` / `group_split.cpp` (a shared helper for "append members to a target group" would be extracted from `apply(OrderGroupLink)`, `group_link.cpp:30-46`, to avoid copying the member move, faceDir and clamp sequence).
5. `src/sim/include/kr/sim/world_save.hpp:20`: `kWorldSaveVersion = 87` -> 88, because `worldSchemaFingerprint` hashes every `Command` alternative (`world_save.cpp:76-83, 136`); and append the row `SaveVersion{88, <new fingerprint>}` to `tests/sim/world_save_test.cpp:275-380` (rows append-only; the test "The world save layout matches its version", `:1400-1409`, prints the new fingerprint). `save_file.cpp:286` folds the version into the rules fingerprint, so older saves stop loading (same as every earlier bump).
6. `tests/sim/command_codec_test.cpp:122-127, 210-214`: round trip of every alternative (the two latest rows are Split and Link, `.hand = 29` / `30`); add one with `.hand = 31`.

Not compile-enforced, decide per place:
7. `src/game/src/sound_director.cpp:284-317` `speechOf`: `else` returns `nullopt`, so an AI-only command makes no speech; leave it (an AI hand's order must not speak anyway).
8. `src/ai/src/command_sink.cpp:7-12`: nothing to change (only terrain edits are refused).
9. `src/content/src/scenario_order_table.cpp:497-506, 620-621` plus `scenario_file.hpp:220` (`ScenarioOrder::single`) and `tests/data/scenarios/README.md:183-184`: a scenario order kind for the new command is **optional**; the AI scenarios need none (the controller issues it). Add only if a hand-issued scenario test of the sim rule is wanted.
10. `docs/architecture/` lists no command (grep for `OrderGroupLink` in `docs/architecture` and `docs/decisions`: no match); `docs/decisions/0030-enemy-ai.md` S1b row and `docs/design/enemy-ai.md:24-25` change only if the deviation is accepted.
11. Hashing: commands are not part of `stateHash` except the queued `m_pending` through the same `visitIssuedCommand`; no extra place. `tests/content/mission_determinism_test.cpp:152-154` scripts split and link by hand; no change.

## 5. Scenario vocabulary for the suggested scenarios

Available (README `tests/data/scenarios/README.md`, lines as cited): `players[].ai.defence` (`at`, `facing`, `group`, `radius`, `line`, `:98`), `ai.character.troups` (`groupSize`, `unitsPerRow`, `:97`), `groups[]` with `id`, `type`, `owner`, `at`, `count`, `columns`, `facing` (`:57, :120`), group expectations `alive`, `aliveMin/aliveMax` (`:274-275`), `orderDone`, `onSlots`, `inside`, `unitsPerRow` (`:283`), `during` ranges (`:240`), subject `"groups": "<type>"` with `min`/`max` (living groups of a unit type, `:343`), existing `split` and `link` orders (`:183-184`). Example of use, `ai_defence_walks_to_position.json:28-42` (hand 1 AI, one melee position, 9-man group; `at` 26 `orderDone` true, `at` 27 `orderDone` false, `at` 400 `alive`, `onSlots`, `inside`).

**Gaps for the suggested scenarios:**
- A split-off group has no scenario id, so only the SOURCE (id kept, `alive` N-1) and the TARGET (`alive` +1, `unitsPerRow`) can be pinned directly; the `"groups": "sword_fighter"` count pins that no third group exists. This is enough for `ai_defence_one_man_split_link.json`; **nothing misses** there.
- The cycle tick: hand 1 cycles at tick 26 (`(tick + hand) % 27 == 0`, `classic_controller.hpp:19-21`), the command applies in tick 27: expect `alive` unchanged `at: 26`, changed `at: 27` (this is the check that pins "one tick like Remake, not two cycles"; a two-cycle version would show at 80).
- Scenario for the 1-man rule that S1b-2 already built (a 1-man group joins a held position below size; a 2-man group does not): needs no vocabulary and is currently untested by a scenario file (only `ai_defence_walks_to_position.json` exists); the fill-rule scenarios of `s1b-map.md` section 3 (priority, distance metric, re-sort, TROUP_PARAM row) need only the vocabulary above (`unitsPerRow` expectation exists, the hand-subject `aiPosition` row of the ADR is not needed: `alive`/`inside`/`onSlots` pin a held position).
- Expectation tick of a walking holder: use `orderDone` plus `inside` as in the existing file; no new row.

## Open decisions

1. **Whether S1b-3 exists.** Remake never splits a larger idle group in the classic fill (section 0), so the S1b-3 split-link is a deviation; the faithful S1b-3 is "no sim change, scenarios only" (see split below). Recommendation: do the faithful scenarios first; propose the split-link in `deviations.md` only if the owner wants surplus groups to be absorbed.
2. If accepted: command shape. Remake's `OrderSplitLinkTo(target, count)` moves the last `Needed` members, not one; a command `OrderGroupMoveMembers{group, target, count}` (u8 count) covers both the brief's "one member" (count 1) and Remake's `Needed`. Recommendation: `count`, controller sends `1` only if the owner insists on "one man", else `groupSize - holder.members` clamped to `members - 1`.
3. Remake halts both groups (`OrderHalt`) after a split-link instead of repeating orders; the existing `apply(OrderGroupLink)` repeats the target's order. Recommendation: reuse link's behaviour (the holder stands on its position, so a repeat is a halt in effect).
