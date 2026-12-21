# Scenario terrain orders

**Pin.** `main` at `4638fcc1`. Implement before [golden-hashes](golden-hashes.md) so its edit input is data in a scenario file. This is a local content slice. It leaves the simulation, command variant and wire codec, save version and schema fingerprint unchanged.

## Ordered spec and acceptance

| Order | Spec | Acceptance |
|---|---|---|
| 1 | Add `setVertexHeight`, `adjustVertexHeight` and `setVertexKind` to the scenario order vocabulary. Payloads are objects with `at: [x, y]` and, respectively, `height`, `delta` or `kind`. | Extend `ScenarioOrderKind` at the end and its descriptor table in the same order. Reuse the existing point and integer parsers. Height is 0–255, delta is signed 32-bit and the named kind resolves through `SimData::terrainKinds`. Parser errors use the body/member path. Preserve the simulator's existing no-op rule if a syntactically valid coordinate lies outside the actual map. A real edge vertex is permitted. |
| 2 | Treat them as scenario actions without a player or group. | Centralize the shared issuer classification near the order descriptor, using it in `Parser::readOrder` and `dueOrderCommands`. Preserve the existing scripted kill special handling and match action behavior. Reject both `hand` and `group` on all three edit orders. Keep the existing rules for one order key, ascending ticks, equal-tick file order and walk-only facing. |
| 3 | Emit the existing sim command types, marked `sim::kNoHand`, through the local scenario command loop. | The order handlers use the descriptor's parse/resolve/command callbacks and named-kind resolution uses the existing content load path. A loaded scenario applies the orders at the scheduled pre-step tick through `World::enqueue`. Verify exact post-step values and same-tick order, including set then adjust on the same vertex. Keep AI, host and network ingress rules untouched. |
| 4 | Add `tests/data/scenarios/local/terrain_edits.json` with synthetic terrain and the fixed baseline schedule. | The dedicated content test loads `local/terrain_edits` with the standard loader and drives `ScenarioRun`. Use a clear interior vertex and an edge vertex, take heights away from crop positions, and include a kind switch and deterministic signed adjustment. For example issue two ordered edits at input tick 99, the kind edit at 199 and further edits after tick 2,400. The goldens slice extends this fixture's run to 4,800 and saves at 2,400. |
| 5 | Verify the new local route and existing parser/test behavior. | Focused parser tests cover bad issuer, range and shape, plus an unknown terrain name during load where supported. The dedicated runner test is green before recording any hashes. Run `tools/check.ps1 -Filter '<scenario parser names>|<local terrain edit test>|<existing host rejection test>'` and then `tools/check.ps1`. Verify the pack-dependent local test ran. |

**Fixture placement.** The top-level scenario suite auto-discovers every root-level JSON and checks host transport as well as local and replay paths (`tests/content/scenario_files_test.cpp:59-69,115-156,306-340`). A local-only development command belongs in a dedicated subdirectory, loaded explicitly by the local scenario runner test. This keeps the automatic host suite and its coverage intact. The existing host rejection test `tests/host/scheduler_test.cpp:113-140` must stay green. Document the three keys and their local use in the scenario fixture README. The minimal slice leaves transport and standalone game policy as they are.

**Boundary with golden capture.** Merge this fully checked prerequisite before collecting any hashes. Capture with unchanged sim and save code from the pin and record the actual capture commit and fixture revision. No mission data or imported assets are added. This prerequisite has no fixtures containing precomputed hashes or saves.

## Pinned excerpts


**Order kinds and payload.** `src/content/include/kr/content/scenario_file.hpp:173-222`

```cpp
    // The first seven, Split and Link are group orders (`group`), Kill, HandLeft and HandAbsent are the
    // scenario's own actions (neither `group` nor `hand`), the rest hand orders (`hand`).
    enum class ScenarioOrderKind : std::uint8_t {
        Walk,
        Halt,
        Formation,
        AttackUnit,
        AttackHouse,
        Storm,
        Feed,
        PlaceHousePlan,
        AddFieldPlan,
        RemoveHousePlan,
        RemoveFieldPlan,
        Repair,
        Demolish,
        SchoolEnqueue,
        SchoolRemove,
        SchoolMove,
        EquipWarriors,
        RallyPoint,
        SetMarketWares,
        SetMarketAmount,
        SetDeliveryMode,
        SetHouseAccept,
        SetRecruitAccept,
        SetWareDistribution,
        SetClosedForWorker,
        SetHouseTakeOut,
        SetWoodcutterMode,
        Split,
        Link,
        Kill,
        HandLeft,
        Surrender,
        HandAbsent
    };

    // Names in sim::PlanKind order after House.
    enum class ScenarioFieldKind : std::uint8_t { Road, Corn, Wine };

    // One order; only the fields of its kind are meaningful, the others keep their defaults.
    struct ScenarioOrder {
        std::uint32_t tick = 0;
        std::string group; // id of a group; empty for a hand order
        std::optional<std::uint8_t>
            hand; // the issuing hand of a hand order (checked against players in game)
        ScenarioOrderKind kind = ScenarioOrderKind::Halt;
        ScenarioPoint at; // plan orders: PlaceHousePlan: house position (as houses[].at); others: the tile
                          // (RallyPoint too)
```

**Scenario descriptor.** `src/content/src/scenario_order_table.hpp:13-30`

```cpp
    struct OrderDescriptor {
        std::string_view key;
        ScenarioOrderKind kind;
        bool handOnly; // a hand order (plan, house, market...), given with `hand`; otherwise with `group`
        // Reads the keyword's body into `order`; false with the parser's error set.
        bool (*parse)(scenario_parse::Parser& parser, const data::JsonValue& body, const std::string& path,
                      ScenarioOrder& order);
        // The command, or nothing when the group or target is gone. `group` is invalid for a hand order.
        std::optional<sim::Command> (*command)(const sim::World& world, const ScenarioOrder& order,
                                               sim::EntityId<sim::Group> group, const ScenarioIds& ids);
        // Names to ids on the load copy of the order (i is its index, for the failure), or nothing.
        std::optional<Failure> (*resolve)(const content::SimData& sim, const std::string& source,
                                          std::size_t i, ScenarioOrder& order) = nullptr;
        // A second command for the same order, issued after command (SetMarketWares: the To side).
        std::optional<sim::Command> (*second)(const sim::World& world, const ScenarioOrder& order,
                                              sim::EntityId<sim::Group> group,
                                              const ScenarioIds& ids) = nullptr;
    };
```

**Coordinate parser.** `src/content/src/scenario_order_table.cpp:39-42`

```cpp
        bool requiredPoint(Parser& p, const JsonValue& body, const std::string& path, ScenarioPoint& out) {
            JsonValue member;
            return p.required(body, "at", path, member) && p.point(member, memberPath(path, "at"), out);
        }
```

**Descriptor order and coverage.** `src/content/src/scenario_order_table.cpp:663-685`

```cpp
            {"split", Kind::Split, false, parseSplit, splitCommand},
            {"link", Kind::Link, false, parseLink, linkCommand},
            {"kill", Kind::Kill, false, parseKill, killCommand},
            {"handLeft", Kind::HandLeft, false, parseHandLeft, handLeftCommand},
            {"surrender", Kind::Surrender, true, parseFlag, surrenderCommand},
            {"handAbsent", Kind::HandAbsent, false, parseHandLeft, handAbsentCommand},
        }};

        constexpr bool kindsAreIndices() {
            for (std::size_t i = 0; i < kOrders.size(); ++i) {
                if (static_cast<std::size_t>(kOrders[i].kind) != i) {
                    return false;
                }
            }
            return true;
        }

        static_assert(kindsAreIndices() && kOrders.size() == static_cast<std::size_t>(Kind::HandAbsent) + 1);

    }

    std::span<const OrderDescriptor> orderTable() {
        return kOrders;
```

**Issuer validation.** `src/content/src/scenario_parse_orders.cpp:27-45`

```cpp
        if (kindCount != 1) {
            return fail(value, path,
                        "needs exactly one of " + kindKeys + " (found " + std::to_string(kindCount) + ")");
        }
        const OrderDescriptor& descriptor = table[kindIndex];
        const JsonValue groupValue = value.find("group");
        const JsonValue handValue = value.find("hand");
        // A scripted kill, a departure and an absence are the scenario's own actions, given to no group and
        // no hand.
        const bool scripted = descriptor.kind == ScenarioOrderKind::Kill ||
                              descriptor.kind == ScenarioOrderKind::HandLeft ||
                              descriptor.kind == ScenarioOrderKind::HandAbsent;
        if (scripted ? (groupValue.valid() || handValue.valid()) : groupValue.valid() == handValue.valid()) {
            return fail(value, path,
                        scripted ? "a " + std::string(descriptor.key) +
                                       " order is given with neither group nor hand"
                                 : std::string("needs exactly one of group, hand (found ") +
                                       (groupValue.valid() ? "both" : "neither") + ")");
        }
```

**Issuer selection.** `src/content/src/scenario_run.cpp:23-42`

```cpp
    std::vector<sim::IssuedCommand> dueOrderCommands(const sim::World& world,
                                                     std::span<const ScenarioOrder> orders,
                                                     const ScenarioIds& ids, std::size_t& cursor) {
        std::vector<sim::IssuedCommand> due;
        for (; cursor < orders.size() && orders[cursor].tick <= world.tickCount(); ++cursor) {
            const ScenarioOrder& order = orders[cursor];
            if (order.tick < world.tickCount() || order.kind == ScenarioOrderKind::Kill) {
                continue; // a kill is applied by applyScriptedKills
            }
            // A departure or an absence has no issuing hand: the match host issues it with none.
            const bool left =
                order.kind == ScenarioOrderKind::HandLeft || order.kind == ScenarioOrderKind::HandAbsent;
            if (order.hand || left) {
                for (const auto& command : commandsFor(world, order, {}, ids)) {
                    if (command) {
                        due.push_back({.hand = left ? sim::kNoHand : *order.hand, .command = *command});
                    }
                }
                continue;
            }
```

**Resolution and dispatch.** `src/content/src/scenario_orders.cpp:13-47`

```cpp
                                         const content::SimData& sim, std::vector<ScenarioOrder>& orders) {
        for (std::size_t i = 0; i < orders.size(); ++i) {
            ScenarioOrder& order = orders[i];
            if (order.hand) {
                if (*order.hand >= content::kMaxPlayers) {
                    return fail(source, indexed("orders", i, "hand"),
                                "the hand must be below " + std::to_string(content::kMaxPlayers));
                }
                const bool known = std::ranges::any_of(
                    file.players, [&](const ScenarioPlayer& p) { return p.hand == *order.hand; });
                if (!known) {
                    return fail(source, indexed("orders", i, "hand"),
                                "no player has the hand " + std::to_string(*order.hand));
                }
            }
            const auto resolve = orderTable()[static_cast<std::size_t>(order.kind)].resolve;
            if (resolve != nullptr) {
                if (auto failure = resolve(sim, source, i, order)) {
                    return failure;
                }
            }
        }
        return std::nullopt;
    }

    // The commands for one order, none when its group or target is gone (or is of the wrong kind).
    std::array<std::optional<sim::Command>, 2> commandsFor(const sim::World& world,
                                                           const ScenarioOrder& order,
                                                           sim::EntityId<sim::Group> group,
                                                           const ScenarioIds& ids) {
        const OrderDescriptor& row = orderTable()[static_cast<std::size_t>(order.kind)];
        return {row.command(world, order, group, ids),
                row.second != nullptr ? row.second(world, order, group, ids) : std::nullopt};
    }

```

**Existing kind lookup.** `src/content/src/scenario_resolve.cpp:31-38`

```cpp
            ScenarioExpect& entry = expect[i];
            if (entry.subject == ScenarioSubjectKind::Tile && entry.tile.kind) {
                const auto kind = sim.terrainKinds.findByName(*entry.tile.kind);
                if (!kind) {
                    return fail(source, indexed("expect", i, "kind"),
                                "unknown terrain kind '" + *entry.tile.kind + "'");
                }
                entry.tile.kindId = *kind;
```

**Existing simulation payloads.** `src/sim/include/kr/sim/command.hpp:20-41`

```cpp
    // Terrain-edit commands (ADR-0002, point 3: the only way to change sim state from outside). Coordinates
    // are vertex coordinates. A command with a vertex outside the map or a value outside its range is
    // ignored.

    struct SetVertexHeight {
        std::int32_t x = 0;
        std::int32_t y = 0;
        std::uint8_t height = 0; // 0..Terrain::kMaxHeight
    };

    // The result is clamped to 0..Terrain::kMaxHeight.
    struct AdjustVertexHeight {
        std::int32_t x = 0;
        std::int32_t y = 0;
        std::int32_t delta = 0;
    };

    struct SetVertexKind {
        std::int32_t x = 0;
        std::int32_t y = 0;
        TerrainKind kind = TerrainKind::Grass;
    };
```

**Discovery of network-checked fixtures.** `tests/content/scenario_files_test.cpp:59-69`

```cpp
    std::vector<fs::path> scenarioFiles() {
        const fs::path dir = KR_TEST_SCENARIOS_DIR;
        std::vector<fs::path> files;
        for (const fs::directory_entry& entry : fs::directory_iterator(dir)) {
            if (entry.is_regular_file() && entry.path().extension() == ".json") {
                files.push_back(entry.path());
            }
        }
        std::ranges::sort(files);
        return files;
    }
```

## Read and write estimate

| Source | Additional ranges | Unique lines |
|---|---|---|
| `src/content/include/kr/content/scenario_file.hpp` | 45-58, 223-275, 597-616 | 87 |
| `src/content/src/scenario_order_table.cpp` | 1-38, 43-55, 200-228, 521-550, 621-662 | 152 |
| `src/content/src/scenario_parse_internal.hpp` | 78-112, 136-147 | 47 |
| `src/content/src/scenario_parse.cpp` | 21-33, 238-267 | 43 |
| `src/content/src/scenario_parse_orders.cpp` | 1-26, 46-87 | 68 |
| `src/content/src/scenario_run.cpp` | 1-22, 43-95 | 75 |
| `src/content/src/scenario_build.cpp` | 399-420, 467-481 | 37 |
| `src/sim/src/world_commands.cpp` | 269-309 | 41 |
| `src/sim/include/kr/sim/terrain_kind.hpp` | 8-49 | 42 |
| `src/sim/include/kr/sim/command.hpp` | 288-303 | 16 |
| `tests/content/scenario_support.hpp` | 30-91 | 62 |
| `tests/content/scenario_file_test.cpp` | 1-72, 745-811 | 139 |
| `tests/content/scenario_run_test.cpp` | 1-31, 106-156 | 82 |
| `tests/content/scenario_files_test.cpp` | 115-156, 477-526 | 92 |
| `tests/host/scheduler_test.cpp` | 113-140 | 28 |
| `tests/data/scenarios/field_wine_growth.json` | 1-42 | 42 |
| `tools/check.ps1` | 11-37, 81-115 | 62 |
| **Total** | | **1115** |

Write estimates include the three parsers, command callbacks and descriptor rows in `src/content/src/scenario_order_table.cpp` (50), shared issuer predicate in `src/content/src/scenario_order_table.hpp` (9), parse issuer use in `src/content/src/scenario_parse_orders.cpp` (7), dispatch issuer use in `src/content/src/scenario_run.cpp` (9), public enum and order payload in `src/content/include/kr/content/scenario_file.hpp` (12), parser tests in `tests/content/scenario_file_test.cpp` (30), local loader and runner test in `tests/content/scenario_run_test.cpp` (40), JSON fixture (32) and its syntax in `tests/data/scenarios/README.md` (12). **Total 201 lines.**

Proposed queue size **`1115/201`**, excluding the 210 excerpt lines from the read column. At 25 tokens per source or written line plus ~40k fixed overhead, the slice uses about 79k of the 150k sonnet context. This cut leaves the new scenario route independently tested and the golden capture based on an unchanged simulator.
