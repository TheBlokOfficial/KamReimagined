pinned to commit 0494ba0

# M12 code map: pending command queue in the world save (version 76)

Goal: ADR-0024:75-78. All paths are in `D:\Projekty\KamReimagined`. Verbatim excerpts, cut where marked `...`.

## 1. Where `m_pending` lives, how it is queued and drained

| Fact | Src |
|---|---|
| Member: `std::vector<IssuedCommand> m_pending;` (TickState group in sim.md:81) | src/sim/include/kr/sim/world.hpp:1337 |
| Element `IssuedCommand { std::uint8_t hand = kNoHand; Command command; }`; `kNoHand = 255` (terrain edits) | src/sim/include/kr/sim/command.hpp:272-278 |
| Queue by `enqueue(command)` (hand kNoHand) and `enqueue(hand, command)`; only `push_back`, no validation (World drops what it cannot apply at apply time) | src/sim/src/world.cpp:800-806 |
| Drain: in `tick()` phase 11, after projectiles: `stable_sort` by hand, visit each, `clear()`. Insertion order within a hand is therefore state; across hands the order is canonical (hand, kNoHand last), so cross-hand insertion order does not matter for the outcome, but the raw vector order is what a save must keep byte-exact (the hash covers raw order) | src/sim/src/world.cpp:935-949 |
| `hasPendingCommands()` is the only reader outside tick | world.hpp:123-124 |

```cpp
// world.cpp:935-949
        // Canonical order: by hand, issue order within a hand, kNoHand last, so the outcome does not depend
        // on whose commands reached the queue first.
        std::ranges::stable_sort(m_pending, {}, &IssuedCommand::hand);
        for (const IssuedCommand& issued : m_pending) {
            std::visit(
                [this, &dirty, hand = issued.hand](const auto& c) {
                    if constexpr (kNeedsHand<std::remove_cvref_t<decltype(c)>>) { apply(hand, c); }
                    else { apply(c, dirty); } },
                issued.command);
        }
        m_pending.clear();
```

**Command variant**, 34 alternatives, index is codec-stable ("alternatives are only ever appended", command.hpp:260-261):

```cpp
// command.hpp:262-269
    using Command =
        std::variant<SetVertexHeight, AdjustVertexHeight, SetVertexKind, OrderGroupWalk, OrderGroupHalt,
                     OrderGroupFormation, OrderGroupAttackUnit, OrderGroupAttackHouse, OrderGroupStorm,
                     PlaceHousePlan, RemoveHousePlan, AddFieldPlan, RemoveFieldPlan, SetRepair, DemolishHouse,
                     SetWareOrder, SchoolEnqueue, SetUnitChoice, SchoolRemove, SchoolMove, EquipWarriors,
                     SetRallyPoint, OrderGroupFeed, SetMarketWares, SetMarketAmount, SetDeliveryMode,
                     SetHouseAccept, SetBarracksRecruitAccept, SetWareDistribution, SetClosedForWorker,
                     SetHouseTakeOut, SetWoodcutterMode, OrderGroupSplit, OrderGroupLink>;
```

Fields per alternative (command.hpp, struct line in parentheses; member types as declared): SetVertexHeight(24) i32 x,y; u8 height. AdjustVertexHeight(31) i32 x,y,delta. SetVertexKind(37) i32 x,y; TerrainKind kind. OrderGroupWalk(46) EntityId<Group> group; TilePos tile; optional<Direction> direction. OrderGroupHalt(52) group. OrderGroupFormation(56) group; i8 turnSteps; i16 rowDelta. OrderGroupAttackUnit(63) group; EntityId<Unit> target. OrderGroupAttackHouse(69) group; EntityId<House> house. OrderGroupStorm(75) group. PlaceHousePlan(81) u8 type; i32 x,y. RemoveHousePlan(88) TilePos tile. AddFieldPlan(93) PlanKind kind; TilePos tile. RemoveFieldPlan(98) tile. SetRepair(104) house; bool on. DemolishHouse(111) house. SetWareOrder(118) house; u8 slot; i16 delta. SchoolEnqueue(126) house; u8 unitType,count,moveTo. SetUnitChoice(156) UnitChooser building; UnitType unitType. SchoolRemove(134) house; u8 slot; bool andFollowing. SchoolMove(141) house; u8 from,to. EquipWarriors(163) house; u8 unitType,count. SetRallyPoint(171) house; tile. OrderGroupFeed(178) group. SetMarketWares(187) house; MarketSide side; u8 ware. SetMarketAmount(194) house; i16 delta. SetDeliveryMode(200) house; DeliveryMode mode. SetHouseAccept(208) house; u8 ware; bool accept,all. SetBarracksRecruitAccept(216) house; bool accept. SetWareDistribution(223) u8 ware,house,value. SetClosedForWorker(230) house. SetHouseTakeOut(236) house; u8 ware; bool allow,all. SetWoodcutterMode(245) house; WoodcutterMode mode. OrderGroupSplit(250) group; bool single. OrderGroupLink(255) group, target.

## 2. The visit, version and precedents

**A command codec with one description for both directions already exists** (`encodeCommands`/`decodeCommands`, for replays and lockstep). It is the precedent M12 should reuse, not rewrite:

```cpp
// src/sim/src/command_codec.cpp:20-31 (anonymous namespace)
        template <class> constexpr bool kAlwaysFalse = false;
        // The smallest encoded command is OrderGroupHalt: u8 hand, u8 alternative index, and the group id as
        // two u32. A count above remaining / this cannot be satisfied by the input.
        constexpr std::size_t kMinEncodedCommandBytes = 10;
        // One description per alternative for both directions, like the state archives.
        template <class Ar, class C> void visitCommand(Ar& ar, C& command) {
            using T = std::remove_const_t<C>;
            if constexpr (std::is_same_v<T, SetVertexHeight>) {
                ar.value(command.x); ar.value(command.y); ar.value(command.height);
            } else if constexpr (std::is_same_v<T, OrderGroupWalk>) {
                EntityId<Group>::visit(ar, command.group);
                ar.value(command.tile.x);  ar.value(command.tile.y);
                bool hasDirection = command.direction.has_value();
                Direction direction = command.direction.value_or(Direction::N);
                ar.value(hasDirection);  ar.value(direction);
                ar.check(hasDirection || direction == Direction::N);
                if constexpr (Ar::kLoading) { command.direction = hasDirection ? std::optional{direction} : std::nullopt; }
            ...
            } else {
                static_assert(kAlwaysFalse<T>, "visitCommand: a Command alternative without an encoding");
            }
        }
        template <std::size_t... Index>
        bool emplaceAlternative(Command& command, std::size_t index, std::index_sequence<Index...> /*all*/) {
            return ((index == Index ? (command.emplace<Index>(), true) : false) || ...);
        }
```

So the "fails to compile when a new alternative is not serialized" mechanism already exists: the final `else static_assert` (command_codec.cpp:166-168). Per-command encode/decode loop:

```cpp
// command_codec.cpp:178-188, 198-209
        ar.count(static_cast<std::uint32_t>(commands.size()), std::numeric_limits<std::uint32_t>::max());
        for (const IssuedCommand& issued : commands) {
            ar.value(issued.hand);
            ar.value(static_cast<std::uint8_t>(issued.command.index()));
            std::visit([&ar](const auto& command) { visitCommand(ar, command); }, issued.command);
        }
  ...decode...
        for (std::uint32_t i = 0; i < count && ar.ok(); ++i) {
            IssuedCommand issued;
            ar.value(issued.hand);
            std::uint8_t index = 0;
            ar.value(index);
            if (!ar.ok() || !emplaceAlternative(issued.command, index,
                                                std::make_index_sequence<std::variant_size_v<Command>>{})) {
                return std::nullopt;
            }
            std::visit([&ar](auto& command) { visitCommand(ar, command); }, issued.command);
            commands.push_back(std::move(issued));
        }
```

Its tests: tests/sim/command_codec_test.cpp (`sampleCommands()` lines 18-..., one instance per alternative).

**World visit** (one description for save, load, hash, fingerprint): `World::visit<Ar>` (world_save.cpp:370-391) calls `visitFields` (103-368); explicit instantiations for SaveArchive, LoadArchive, HashArchive, SchemaArchive (393-396); `hashState` is `HashArchive` over the same visit (398-401). A new system "adds a self-contained block and bumps the format version" (sim.md:127-129). The last block today is projectiles, the natural append point:

```cpp
// world_save.cpp:358-368
        if (!ar.ok()) { return; }
        Pool<Projectile>::visit(ar, self.m_projectiles);
        if constexpr (Ar::kLoading) {
            // elapsed = tick - fireTick is never negative.
            self.m_projectiles.forEach([&ar, &self](EntityId<Projectile>, const Projectile& projectile) {
                ar.check(projectile.fireTick <= self.m_tick);
            });
        }
    }
```

Container idiom (world_save.cpp:166-181): `ar.marker("trees"); auto n = ...; ar.count(n, maxCount); if constexpr (Ar::kLoading) { if (ar.ok()) self.m_x.resize(n); } for (...; ar.ok(); ...) {...}`. Shared id-list helper `visitIds` (entity_id.hpp:30-39: count, resize on load, `Id::visit` each). Archive rules: archive.hpp:19-35 (count, resize under kLoading, return once `!ar.ok()` before using a loaded value). `count(n, maxCount)` fails a load whose count exceeds maxCount (archive.hpp:153).

**Version**: world_save.hpp:20 `inline constexpr std::uint32_t kWorldSaveVersion = 75;` (comment 18-19: bump whenever the layout `World::visit` writes changes). Test history: tests/sim/world_save_test.cpp:238-336 `kSaveVersions`, "Append-only: one row per kWorldSaveVersion, never edited" (243); last row `SaveVersion{75, 0x4AAD'DC3B'CE8A'40E7ULL}, // No MemberOrderTask traded ...` (335). The fingerprint test (1170-1182) prints the new fingerprint on mismatch, requires `kSaveVersions.size() == kWorldSaveVersion` and `back().fingerprint == worldSchemaFingerprint(schemaWorld())`; so M12: bump to 76, append row 76 with the printed value. `schemaWorld()` is at world_save_test.cpp:142. loadWorld rejects any version but the current (world_save.cpp:33-37; test 1055).

**Fingerprint gap**: `worldSchemaFingerprint` (world_save.cpp:82-101) visits `schemaWorld()` (queue empty -> only a count tag) and then adds fixed-state layouts of every Unit action/task alternative through `visitAlternatives` (54-72, 88-90). Command alternatives would not be covered unless the same trick is added for `Command`.

Other precedent of command serialization: none besides the codec (grep `variant` over src: command.hpp, unit.hpp, world_event.hpp, scenario.hpp, ui_draw_list.hpp). Scenario orders are scenario data, "not world state, so it is not saved" (src/content/include/kr/content/scenario.hpp:79-80).

## 3. The empty-queue rule today

```cpp
// src/sim/include/kr/sim/world_save.hpp:22-24
    // Precondition: no queued commands (World::hasPendingCommands() false). The queue is not saved, so a
    // caller ticks first or waits; debug builds assert it.
    [[nodiscard]] std::vector<std::byte> saveWorld(const World& world);
// src/sim/src/world_save.cpp:23
        assert(!world.hasPendingCommands() && "saveWorld: queued commands would be lost; tick first");
// src/sim/include/kr/sim/world.hpp:123-124
        // Whether commands wait for the next tick(); saveWorld() needs none.
        [[nodiscard]] bool hasPendingCommands() const noexcept { return !m_pending.empty(); }
```

Remove: the assert (and `#include <cassert>` at world_save.cpp:14 if no other use; not checked), the header comment, the world.hpp:123 comment (the function itself has no other caller in src or tests; grep found only these). The file header comment world_save.hpp:14-15 ("World::visit through a SaveArchive") stays true.

**Docs: `docs/architecture/sim.md` already states the new rule at HEAD** (lines 133-136 "The pending command queue is saved and hashed ... version 76 ... A save is valid at any frame" and 184-185 "`saveWorld` saves the pending queue in insertion order ... so it has no empty-queue precondition"). No old empty-queue line remains there; M12 only needs to confirm that nothing else in sim.md says otherwise. Other mention to update: `docs/architecture/game-map.md:48` ("the `m_pending` command queue must be flushed or saved, roadmap audit note"). Orchestrator note: the sim.md edit seems to have landed with the ADR commit.

## 4. Tests that cover round trip and hash

- tests/sim/world_save_test.cpp: helpers `makeWorld`, `fixtureWorld`, `stateHash(world)`; the pattern at 362-366 and 426-433:

```cpp
    const World original = fixtureWorld();
    const auto bytes = kr::sim::saveWorld(original);
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(bytes, loaded) == ReadError::None);
    CHECK(stateHash(loaded) == stateHash(original));
    CHECK(kr::sim::saveWorld(loaded) == bytes);
```

  A hand-built queued-command test is a one-liner there: `original.enqueue(0, kr::sim::OrderGroupHalt{...});` before `saveWorld`; then tick both and compare hashes. Many other round-trip tests use `loadWorld(saveWorld(w), loaded)` (delivery_test, site_supply_test, projectile_test:237-279, ...).
- tests/sim/command_codec_test.cpp: codec round trip for all alternatives.
- Scenario level (ADR-0017 files in tests/data/scenarios/): tests/content/scenario_files_test.cpp:61-130 `checkFile` does, for every scenario file, a save at `saveTick` through `runObserved` (line 82: `lastOrderTick > 0 ? lastOrderTick / 2 : end / 2`), a replay hash check, and a loaded-run hash check. The observer runs after `World::tick()` (the queue is empty then), so **no scenario can today express a save with a queued command**. `ScenarioRun::advance` = `issueDue` then `tick` (scenario.hpp:84-95); a test can call `run.issueDue(world)` (queues the orders due at this tick), then `saveToMemory(world)` and `loadFromMemory(bytes, scenario)` (tests/content/scenario_support.hpp:78-86), the mid-tick state, then resume with a new `ScenarioRun` (cursor from `firstDueOrder(orders, tickCount)`, scenario.hpp:79-82: orders with tick >= tickCount, so the saved order due at this tick is not issued twice, because it is in the queue). Existing save tests in that style: tests/content/feed_hold_save_test.cpp:35-40, hungry_walk_save_test.cpp:39-44, mission_determinism_test.cpp:125-195 (own `ScheduledCommand`, line 42).
- Vocabulary gap: the file format has no "save here" key; scenario `orders` exist and fire at a tick. Cheapest: a generic extension of `checkFile` (second save point right after `issueDue` on the first order tick) rather than new JSON vocabulary; to be decided (D5).

## 5. Open decisions and recommendations

- **D1 Shared description.** Move `visitCommand`, `emplaceAlternative` and a new `visitIssuedCommand(ar, IssuedCommand&)` (hand, u8 index, fields) out of `command_codec.cpp` into a private header `src/sim/src/command_visit.hpp` (like `ware_slot.hpp`, `world_internal.hpp` in `src/sim/src`); codec and `World::visitFields` both use it. Recommend: yes, so one list of alternatives exists, and the existing `static_assert` is the compile-time guard. The save then also serialises exactly the replay wire layout.
- **D2 Variant tag.** u8 index tag, as the codec does (alternatives only appended, command.hpp:260). On load, an index >= `variant_size` fails (`emplaceAlternative` false -> `ar.check(false)`).
- **D3 Load-side `ar.check`s in the codec reject commands the world would only drop.** Examples: `SchoolEnqueue moveTo <= 2`, `SetMarketWares ware < kWareCount || kNoWare`, `SetHouseAccept ware < kWareCount`, `SchoolMove to < from` (command_codec.cpp:94,103,108,124,137,147,155,159). `enqueue` does not validate, so a legitimately queued but invalid command (a stale UI value) would make the save unloadable. codec header says "Values are not judged" (command_codec.hpp:14-15), which is not true of these checks today. Recommend: keep the checks that guard type safety (enum range for values the codec stores as enums, and those apply code relies on) and drop or loosen the ones World::apply already tolerates; or move the range checks out of the shared visit and keep only enum-range checks. Needs a decision before M12 (or the save fails after a bad click while the queue is not empty).
- **D4 Where and bound.** New block at the end of `visitFields` after projectiles: `ar.marker("commands")`, `ar.count(n, kMaxPendingCommands)`, resize, per element `visitIssuedCommand`. Needs a `maxCount`: the codec uses u32 max with the reserve bounded by remaining bytes (`kMinEncodedCommandBytes = 10`, command_codec.cpp:26,197). Recommend a named constant (e.g. 65536) in world.hpp or the visit, or the same bytes-bound trick; on load do not `resize(count)` blindly, use `reserve(min(count, remaining/10))` and `push_back` (the Reader is not reachable from the archive generically, so a constant cap is simpler). Loaded commands need no cross-check (World drops stale ids).
- **D5 Fingerprint and test.** Add to `worldSchemaFingerprint` a visit of every `Command` alternative (as `visitAlternatives` does for `Unit::action`/`task`), so a field change in a command alternative changes the fingerprint and forces a version bump. Then bump `kWorldSaveVersion` to 76, append row 76 to `kSaveVersions`. Tests: one case in world_save_test.cpp (queue commands of two hands in interleaved order, save, load, equal hash and bytes, then tick both and compare) and a scenario-style check (the mid-tick save in `checkFile` or a dedicated test with `issueDue` then save) per ADR-0017 preference.
- **D6 Docs.** sim.md already updated (see section 3); update world_save.hpp comments (22-24), world.hpp:123, game-map.md:48.
