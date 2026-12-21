# header-diet

Source main **4638fcc1**. Queue row 14 (`docs/status.md:58` in the mapping checkout), after the other core and terrain cuts. Recheck the include paths and rebaseline after those cuts land. The file names below show the evidence and bound the estimate. The implementation file list is the implementer's decision (`docs/design/core-split.md:52–54`).

## Ordered specification and acceptance

| Order | Spec and integration | Acceptance |
|---:|---|---|
| 1 | Finish the sim and game declaration cleanup together. Start with `build_query.hpp` and the game public headers that use World by reference or pointer. Supply each header's own domain type dependencies and add full World includes directly to implementations and genuine dereferencing callers. | Headers are self-contained. Build-query live/fog behavior, pending command overlays, unit picking, goal text, and sprite extraction continue through the existing entry points. Run focused build/selection/scenario checks and the quick suite through `tools/check.ps1`. |
| 2 | Finish the private game presentation headers where the same rule applies. Resolve any surviving indirect paths using the baseline graph, especially the terrain appearance include consumed by SeenView. Keep the concrete ownership seams and their lifetimes. | Compare World-touch dependency and timing results. If a render header still injects World merely for FieldEntry, measure that path and consider the narrow declaration/type seam before a World abstraction. A cross-module cleanup is separable if it needs its own implementation brief. |
| 3 | Consider a read-only WorldView only if the residual, measured dependency set contains a cluster of TUs that actually calls World reads and can shed all remaining World paths. Start with an existing domain input or snapshot where it covers the same observations. | Demonstrate an additional reduction in rebuilt C++ objects and repeatable wall time over the declaration-only result. Keep the owning/mutating path, visibility policy, command order, and deterministic state within their existing contracts. Close the row after the measurement and green quick suite. |

## Include fan-in and completeness

**Observed compiler dependencies.** Read-only `ninja -C build/debug -t deps` and the matching C++ object edges of `build/debug/build.ninja`; 573 current project C++ objects had valid records, 250 referenced World. Relative and absolute project paths were normalized, and each object counted once. This local build is an observation of the available cache. The pinned source inventory comes from `git grep`; production source and test code are identical at 4638fcc1 and the mapping checkout (the intervening tracked changes are design/status documents). A clean implementation baseline still needs to be measured through the prescribed check path.

| Directly World-including public header | Recorded dependent objects | Seam in the pinned source |
|---|---:|---|
| content `original_map.hpp`, `world_assembly.hpp` | 116, 102 | `MissionGroup` holds the nested `World::MemberPlacement`; declaring World alone cannot make this type visible. `world_assembly.hpp` declares factories returning World by value, which is legal with incomplete World at declaration. Its include of `original_map.hpp` preserves an indirect path. |
| content `match_assembly.hpp`, `save_file.hpp` | 98, 92 | `MatchSetup` holds World by value and `LoadSaveResult` holds `optional<World>`. Completion belongs to the ownership API. Menu `load_page.hpp:3` and `save_catalog.hpp:3` get World through `save_file.hpp`. A split of metadata from owning load results is a possible distinct content seam. |
| content `command_loop.hpp`, `scenario.hpp` | 76, 44 | The callback signature and reference-only declarations can use a forward declaration, with the direct command type headers needed by the declaration. Check the transitive `save_file.hpp` edge. Scenario owns World and preserves the runner's command/observer sequence. |
| render `terrain_appearance.hpp` | 64 | It names `TerrainView` and `span<const FieldEntry>`. The implementation iterates fields at `terrain_appearance.cpp:541–545`. A forward declaration in the header or a narrow field type header can break this edge. The former still leaves that one field-reading implementation dependent on the full type. |
| host `controller_set.hpp`, `host.hpp` | 49, 45 | References and pointers are candidates. Follow their content includes before attributing any removable TUs. |
| game `unit_sprites.hpp`, `unit_pick.hpp`; sim `build_query.hpp` | 22, 21, 17 | First scoped roots to inspect. World is a borrow. Keep complete types for values such as issued commands, optional House results, and entities or views that the header itself instantiates. |
| game `goal_text.hpp`, `panel_ui.hpp`, `pending_view.hpp`, `group_panel.hpp`, `group_march.hpp`, `house_panel.hpp`, `group_attack.hpp` | 14, 12, 11, 10, 9, 4, 3 | Inspect each inline body and template plus the visible argument/member types. `PendingPlans` derives from `BuildQueryInputs`. It also borrows World and has concrete plan storage. |

These are overlapping object sets, so they cannot be summed as expected savings. The 250 World objects include 46 sim, 36 game, 22 content, 9 render, 8 menu, 7 host, 3 server library objects, one server executable object and 118 test objects. Upstream sim dependencies are wider still, including `direction.hpp` (307), `terrain_kind.hpp` (306), `entity_id.hpp` (292), `house.hpp` (285), `command.hpp` (279), `terrain.hpp` (278), and `unit.hpp` (262). Substituting a domain header still makes dependents sensitive to changes to that domain.

A static reachability pass over the pinned project include graph, resolved by public include path or quoted local path and matched to the same 573 objects, reached 250 World objects. Dropping the direct World edges from the headers in the A sizing table and from `seen_view.hpp` reached 246, before restoring required implementation includes. The ownership headers `game_session.hpp` and `guest_start.hpp` were kept in this simulation. Treat four as a screening estimate, since alternative paths and actual fixups govern the result. Follow the wider content, render and host paths before proposing another signature abstraction.

**Existing visibility patterns.** `world_save.hpp` and `group_combat.hpp` use local `class World;` for references. `player_view.hpp` uses that declaration with a borrowed pointer, declares reads in the header and defines World access in `player_view.cpp`. Its per-hand visibility and AI contract make it a model for dependency shape, with its own distinct use. `WorldBuildInputs` already adapts a World borrow to construction queries and `TerrainView` serves the terrain renderer. `SeenView` owns vectors of seen tiles, vertices and field entries, so verify complete element definitions for its publicly instantiated lifetime. `MinimapRebuildKey` needs the FogMode enumerator from its defining header.

Keep the current CMake DEPS graph (`src/sim/CMakeLists.txt:1–2`, `src/game/CMakeLists.txt:1–2`, `src/render/CMakeLists.txt:1–2`, `src/content/CMakeLists.txt:1–2`). Do not change the World layout, deterministic hashes, save schema, or command/scenario semantics for include hygiene. Resolve real compilation dependencies directly in the owner module or calling implementation. A direct include can still be correct in a TU that manipulates World or instantiates an owning result.

## Measurement and WorldView decision

1. Use the same checkout path and one dedicated, fully built Debug Ninja directory throughout the before/after comparison. From its clean Git tip, use `tools/check.ps1 -Config debug -BuildDir build/header-diet -NoTests`, with default all-target selection. Keep the toolchain, configure/compile/link flags, `KR_JOBS`, data root, host load, and compiler launcher mode fixed. Use `CCACHE_DISABLE=1` for both runs if the launcher is ccache, matching the prior recon. Record the compiler and Ninja versions and preset/cache values. Prepare each revision with an untimed build followed by a no-op check. Only then take samples.
2. Record current World-dependent object keys by intersecting the current Ninja graph with valid `-t deps` records. Exclude stale targets and resolve both relative and absolute dependency paths. Run at least three timestamp-only `world.hpp` touches on each settled revision. For each, change only that file's LastWriteTimeUtc to the current UTC time and run the same `check.ps1` command, then confirm a subsequent no-op before the next sample. Keep other check jobs idle to avoid queue/parallel-load noise. Save raw wall times, medians, affected C++ object counts and build-log results. Use the Ninja log to identify rebuilt objects, excluding linker/generator steps from the object count. Keep their wall cost in the end-to-end timing. A mixed dirty revision or changed compiler flags invalidates the comparison.
3. Use current paired results for the decision. The old 132 s wall, 203 rebuilt objects and 243 dependent TUs are historical observations from `docs/recon/world-split-recon/assessment.md:39–52`. This mapping ran no build and changed no timestamps. Repeat the same measurement for any optional seam against the declaration-only result.
4. Report existing focused and quick test results after formatting with the repo tooling. `tools/check.ps1 -Filter` matches CTest names, so derive a focused regex from the existing Catch case names or registered scenario names. Avoid using tags as name filters. Check scenario execution and skip counts with the same configured data directory. Existing scenarios, including build/order and fog cases, cover preserved simulation behavior. Add no new scenario or golden value for an include-only change.

| Approach | Decision |
|---|---|
| Local declarations and direct domain dependencies | First choice. They preserve call semantics and avoid pulling in World through the declaration-only surface. |
| A targeted domain seam at a measured indirect root | Runner-up if overlap leaves the focused change with little gain. The `terrain_appearance.hpp` FieldEntry dependency is the clearest narrow-type route. Changes to content ownership APIs need their own scope if the metrics identify them as blockers. |
| New general read-only WorldView | No qualifying cluster demonstrated at the pin. A game presentation implementation such as `unit_sprites.cpp` uses real World reads, but its header can stop exporting World without changing the signature. A view wins only for implementation TUs whose real World reads and other World paths can all move away, and only if the additional time savings survive repeated samples. One isolated conversion that only replaces a header signature does not establish that win. |

## Read and write size

**Status size 2924/150.** One required implementation cut (A). The optional terrain dependency cut (B) is 407/50; take it only if the residual graph and measurements justify that boundary change. Candidate file paths are for sizing. Each extra read count subtracts the matching pasted lines below, even when its listed span overlaps the excerpt.

The mapping pastes 261 source lines. At 24 tokens per source or written line plus 40k fixed, A is **120.040k** and B is **57.232k** with the whole map loaded each time. Both fit Sonnet 150k. No budget-driven split. A goes first and leaves a complete green tree. B has its own measurement gate and can be landed independently afterward. Fresh compiler diagnostics and any additional discovery within the implementation budget belong to the fixed allowance. CMake/source registration, scenario files, and new test bodies have zero planned write lines in both cuts.


### A. Sim/game header cleanup

| Extra source file | Inclusive spans | Unique lines |
|---|---|---:|
| `src/sim/include/kr/sim/build_query.hpp` | 1–100 | 85 |
| `src/sim/src/build_query.cpp` | 1–32 | 32 |
| `src/game/include/kr/game/goal_text.hpp` | 1–52 | 52 |
| `src/game/src/goal_text.cpp` | 1–32 | 32 |
| `src/game/include/kr/game/group_attack.hpp` | 1–26 | 26 |
| `src/game/src/group_attack.cpp` | 1–32 | 32 |
| `src/game/include/kr/game/group_march.hpp` | 1–123 | 123 |
| `src/game/src/group_march.cpp` | 1–32 | 32 |
| `src/game/include/kr/game/group_panel.hpp` | 1–83 | 83 |
| `src/game/src/group_panel.cpp` | 1–32 | 32 |
| `src/game/include/kr/game/house_panel.hpp` | 1–57 | 57 |
| `src/game/src/house_panel.cpp` | 1–32 | 32 |
| `src/game/include/kr/game/panel_ui.hpp` | 1–803 | 796 |
| `src/game/src/panel_ui.cpp` | 1–32 | 32 |
| `src/game/include/kr/game/pending_view.hpp` | 1–90 | 68 |
| `src/game/src/pending_view.cpp` | 1–32 | 32 |
| `src/game/include/kr/game/unit_pick.hpp` | 1–123 | 123 |
| `src/game/src/unit_pick.cpp` | 1–32 | 32 |
| `src/game/include/kr/game/unit_sprites.hpp` | 1–188 | 167 |
| `src/game/src/unit_sprites.cpp` | 1–32 | 32 |
| `src/game/src/build_cursor.hpp` | 1–64 | 64 |
| `src/game/src/build_cursor.cpp` | 1–32 | 32 |
| `src/game/src/ground_decals.hpp` | 1–28 | 28 |
| `src/game/src/ground_decals.cpp` | 1–32 | 32 |
| `src/game/src/minimap.hpp` | 1–203 | 203 |
| `src/game/src/minimap.cpp` | 1–32 | 32 |
| `src/game/src/sound_director.hpp` | 1–162 | 162 |
| `src/game/src/sound_director.cpp` | 1–32 | 32 |
| `src/game/src/content_scenario_driver.hpp` | 1–38 | 38 |
| `src/game/src/content_scenario_driver.cpp` | 1–32 | 32 |
| `src/game/src/match_pacer.hpp` | 1–96 | 96 |
| `src/game/src/match_pacer.cpp` | 1–32 | 32 |
| `src/game/src/game_session.hpp` | 228–235, 343–349 | 8 |
| `src/game/CMakeLists.txt` | 1–2 | 2 |
| `src/sim/CMakeLists.txt` | 1–2 | 2 |
| `tests/content/scenario_files_test.cpp` | 500–526 | 27 |
| `tests/game/goal_text_test.cpp` | 1–20 | 20 |
| `tests/game/group_attack_test.cpp` | 1–20 | 20 |
| `tests/game/group_march_test.cpp` | 1–20 | 20 |
| `tests/game/group_panel_test.cpp` | 1–20 | 20 |
| `tests/game/minimap_test.cpp` | 1–20 | 20 |
| `tests/game/panel_layout_test.cpp` | 1–20 | 20 |
| `tests/game/pending_view_test.cpp` | 1–20 | 20 |
| `tests/game/unit_pick_test.cpp` | 1–20 | 20 |
| `tests/game/unit_sprites_test.cpp` | 1–20 | 20 |
| `tests/sim/build_query_test.cpp` | 1–22 | 22 |

| Proposed write destination | Lines |
|---|---:|
| `src/sim/include/kr/sim/build_query.hpp` | 6 |
| `src/sim/src/build_query.cpp` | 2 |
| `src/game/include/kr/game/goal_text.hpp` | 4 |
| `src/game/src/goal_text.cpp` | 1 |
| `src/game/include/kr/game/group_attack.hpp` | 5 |
| `src/game/src/group_attack.cpp` | 1 |
| `src/game/include/kr/game/group_march.hpp` | 5 |
| `src/game/src/group_march.cpp` | 1 |
| `src/game/include/kr/game/group_panel.hpp` | 7 |
| `src/game/src/group_panel.cpp` | 1 |
| `src/game/include/kr/game/house_panel.hpp` | 6 |
| `src/game/src/house_panel.cpp` | 1 |
| `src/game/include/kr/game/panel_ui.hpp` | 7 |
| `src/game/src/panel_ui.cpp` | 2 |
| `src/game/include/kr/game/pending_view.hpp` | 8 |
| `src/game/src/pending_view.cpp` | 1 |
| `src/game/include/kr/game/unit_pick.hpp` | 8 |
| `src/game/src/unit_pick.cpp` | 2 |
| `src/game/include/kr/game/unit_sprites.hpp` | 8 |
| `src/game/src/unit_sprites.cpp` | 2 |
| `src/game/src/build_cursor.hpp` | 5 |
| `src/game/src/build_cursor.cpp` | 1 |
| `src/game/src/ground_decals.hpp` | 6 |
| `src/game/src/ground_decals.cpp` | 1 |
| `src/game/src/minimap.hpp` | 7 |
| `src/game/src/minimap.cpp` | 1 |
| `src/game/src/sound_director.hpp` | 7 |
| `src/game/src/sound_director.cpp` | 1 |
| `src/game/src/content_scenario_driver.hpp` | 4 |
| `src/game/src/content_scenario_driver.cpp` | 1 |
| `src/game/src/match_pacer.hpp` | 5 |
| `src/game/src/match_pacer.cpp` | 2 |
| `tests/game/goal_text_test.cpp` | 2 |
| `tests/game/group_attack_test.cpp` | 2 |
| `tests/game/group_march_test.cpp` | 2 |
| `tests/game/group_panel_test.cpp` | 2 |
| `tests/game/minimap_test.cpp` | 2 |
| `tests/game/panel_layout_test.cpp` | 2 |
| `tests/game/pending_view_test.cpp` | 2 |
| `tests/game/unit_pick_test.cpp` | 2 |
| `tests/game/unit_sprites_test.cpp` | 2 |
| `tests/sim/build_query_test.cpp` | 1 |
| `Other compile-error-confirmed callers, allowance` | 12 |


### B. Conditional terrain appearance seam

| Extra source file | Inclusive spans | Unique lines |
|---|---|---:|
| `src/game/src/seen_view.hpp` | 1–66 | 42 |
| `src/game/src/seen_view.cpp` | 1–32 | 32 |
| `src/render/include/kr/render/terrain_appearance.hpp` | 1–170 | 156 |
| `src/render/src/terrain_appearance.cpp` | 1–32, 539–560 | 45 |
| `src/render/CMakeLists.txt` | 1–2 | 2 |
| `src/sim/include/kr/sim/world.hpp` | 1–72 | 61 |
| `tests/render/tile_overlays_test.cpp` | 1–23 | 23 |
| `tests/render/terrain_view_math_test.cpp` | 1–23 | 23 |
| `tests/game/seen_view_test.cpp` | 1–23 | 23 |

| Proposed write destination | Lines |
|---|---:|
| `src/game/src/seen_view.hpp` | 7 |
| `src/game/src/seen_view.cpp` | 2 |
| `src/render/include/kr/render/terrain_appearance.hpp` | 5 |
| `src/render/src/terrain_appearance.cpp` | 1 |
| `tests/render/tile_overlays_test.cpp` | 2 |
| `tests/render/terrain_view_math_test.cpp` | 2 |
| `tests/game/seen_view_test.cpp` | 2 |
| `Other compile-error-confirmed callers, allowance` | 8 |
| `src/sim/include/kr/sim/field_entry.hpp` | 18 |
| `src/sim/include/kr/sim/world.hpp` | 3 |

B can first try the forward-only rendering API, whose full field-reading implementation still sees World. The estimate includes a narrowly defined field type if the implementer determines it should be shared without the World definition. A candidate definition site is shown in the pinned excerpts. This is a dependency and type-completeness change, with no change to field representation or how the overlays are calculated. A general WorldView is outside these estimates because the mapping does not establish its eligibility.

## Pinned excerpts

`src/sim/include/kr/sim/world.hpp:55–65`

```cpp
    // (row-major), the age (economy-g3-production.md F1; 255 ripe) and whether a cut corn field lies as
    // stubble. The visual stage derives from them (data::fieldStageIndex in its kind's table).
    struct FieldEntry {
        std::uint32_t tile = 0;
        FieldKind kind = FieldKind::Corn;
        std::uint8_t age = 0;
        bool stubble = false;

        friend bool operator==(const FieldEntry&, const FieldEntry&) = default;
    };

```

`src/sim/include/kr/sim/world.hpp:89–98`

```cpp

        // One unit of a group for insertGroup(); members face the group's direction.
        struct MemberPlacement {
            UnitType type{};
            TilePos tile;
            std::int32_t condition = 0;
        };

        // Definitions, not state (neither saved nor hashed): `houseTypes` defines every house type this world
        // can hold, `units` every unit type, `passabilityRules` the terrain kinds and objects behind the
```

`src/sim/include/kr/sim/world_save.hpp:10–29`

```cpp
namespace kr::sim {

    class World;

    // The world save file (ADR-0002 point 10): BinaryWriter's header with these two values, then
    // World::visit through a SaveArchive, nothing after it.
    // "KRWS" in file order: the magic is written little-endian.
    inline constexpr std::uint32_t kWorldSaveMagic = 0x5357'524BU;
    // Bumped whenever the layout World::visit writes changes (worldSchemaFingerprint() differs); the version
    // test in tests/sim/world_save_test.cpp keeps the history.
    inline constexpr std::uint32_t kWorldSaveVersion = 94;

    // Valid at any frame: the commands queued for the next tick() are saved in insertion order.
    [[nodiscard]] std::vector<std::byte> saveWorld(const World& world);

    // Loads what saveWorld() wrote into `world`, keeping its definitions (house types, unit definitions,
    // passability rules, tree rules, house economy, field stages, wares). No migration before the first
    // release: a version other than kWorldSaveVersion is UnsupportedVersion. Bytes after the world are
    // InvalidValue. A failed load leaves `world` unchanged.
    [[nodiscard]] core::ReadError loadWorld(std::span<const std::byte> bytes, World& world);
```

`src/sim/include/kr/sim/player_view.hpp:13–36`

```cpp
namespace kr::sim {

    class World;
    struct Group;
    struct House;
    struct Unit;
    struct UnitAttacked;

    // What one hand may read of the world (ADR-0030 "Same interface as a human"): its own units, groups and
    // houses, and everything else only through the fog queries the order rules use. A controller gets this
    // and a command sink, never a World; the header does not include world.hpp, so the `ai` module cannot
    // reach World through it. Non-owning: the world must outlive the view.
    class PlayerView {
    public:
        template <class T> using Visitor = std::function<void(EntityId<T>, const T&)>;

        PlayerView(const World& world, std::uint8_t hand) noexcept : m_world(&world), m_hand(hand) {}

        [[nodiscard]] std::uint8_t hand() const noexcept { return m_hand; }
        [[nodiscard]] std::uint32_t tickCount() const noexcept;

        // FogState::isExplored and isVisible for this hand.
        [[nodiscard]] bool isExplored(TilePos tile) const noexcept;
        [[nodiscard]] bool isVisible(TilePos tile) const noexcept;
```

`src/sim/include/kr/sim/build_query.hpp:38–52`

```cpp
    // The inputs of `world` today: its plans (World::plansAt), its fog, where a plan needs a tile the hand
    // has explored, visible or not (ADR-0029 S7), and the hand's view of the ground unless `live`, which
    // only opening a site wants (its builder stands there). Valid while `world` lives.
    class WorldBuildInputs : public BuildQueryInputs {
    public:
        explicit WorldBuildInputs(const World& world, bool live = false) noexcept
            : m_world(&world), m_live(live) {}

        [[nodiscard]] std::span<const PlanOnTile> plansAt(TilePos tile) const noexcept override;
        [[nodiscard]] bool revealed(std::uint8_t hand, TilePos tile) const noexcept override;
        [[nodiscard]] bool live() const noexcept override { return m_live; }

    private:
        const World* m_world;
        bool m_live;
```

`src/game/include/kr/game/unit_sprites.hpp:38–52`

```cpp
        // Sight sources); empty: none.
        std::optional<std::uint8_t> ownHand;
        // The viewing player's last-seen records of other hands' houses (sim::FogState::seenHouses), drawn
        // where no vertex of the view extent (data::forEachViewVertex) is lit; a lit one draws the live
        // house.
        std::span<const sim::SeenHouse> seenHouses{};
    };

    // The group whose flag draws with team colour index `team` (render::selectedFlagTeam) instead of its
    // owner's; the empty id selects nothing.
    struct SelectedFlag {
        sim::EntityId<sim::Group> group;
        std::uint8_t team = 0;
    };

```

`src/game/include/kr/game/unit_sprites.hpp:99–104`

```cpp
    // empty loops and empty sprites draw nothing, and so does what `filter` leaves out. The flag of
    // `selected.group` takes team colour `selected.team`.
    void buildWorldDrawList(const sim::World& world, const data::UnitDatFile& unitDat,
                            const UnitSpriteArchive& archive, core::Fixed alpha,
                            const WorldDrawFilter& filter, WorldDrawList& out,
                            const SelectedFlag& selected = {});
```

`src/game/include/kr/game/pending_view.hpp:29–34`

```cpp
    // needs its exchange.
    //
    // Empty when `id` is not a living house.
    [[nodiscard]] std::optional<sim::House> pendingHouse(const sim::World& world,
                                                         std::span<const sim::IssuedCommand> queue,
                                                         sim::EntityId<sim::House> id);
```

`src/game/include/kr/game/pending_view.hpp:49–57`

```cpp
    // ghost. The ghosts (houses, field changes) are what the ground decals draw. Valid while `world` lives
    // and its queue is unchanged.
    class PendingPlans final : public sim::BuildQueryInputs {
    public:
        PendingPlans(const sim::World& world, std::span<const sim::IssuedCommand> queue);

        [[nodiscard]] std::span<const sim::PlanOnTile> plansAt(sim::TilePos tile) const noexcept override;
        // The world's own (sim::WorldBuildInputs), as the queue reveals nothing.
        [[nodiscard]] bool revealed(std::uint8_t hand, sim::TilePos tile) const noexcept override;
```

`src/game/include/kr/game/pending_view.hpp:72–78`

```cpp
        [[nodiscard]] std::vector<sim::TilePos> footprint(const sim::HousePlan& plan) const;

        const sim::World* m_world;
        std::map<std::pair<std::int32_t, std::int32_t>, std::vector<sim::PlanOnTile>> m_tiles;
        std::vector<sim::HousePlan> m_added;
        std::vector<sim::HousePlan> m_removed;
        std::vector<FieldPlanChange> m_fields;
```

`src/game/include/kr/game/panel_ui.hpp:264–270`

```cpp
    // (`showAI`) keeps the other hands out unless the local hand won; a fighting mission has only Army.
    struct ResultsCharts {
        const sim::World* world = nullptr;
        std::uint8_t localHand = 0;
        bool fight = false;
        bool showAI = false;
        std::array<data::Rgb8, sim::kMaxPlayers> colors{};
```

`src/game/src/game_session.hpp:343–349`

```cpp
        // is static between ticks.
        float m_alpha = 0.0F;
        int m_missedTicks = 0; // consecutive frames whose due tick could not run (waitingForPeers())
        std::optional<net::DesyncNotice> m_desync; // set: the match is frozen
        sim::World m_world;
        // Not world state: what a save carries so the match replays (ADR-0024), kept in memory for the
        // autosave and saves (m13-map D5).
```

`src/game/src/guest_start.hpp:27–34`

```cpp

    // What a guest's load of a network start gives its match: the world loaded from the host's snapshot
    // (deterministic state, at the snapshot's tick), the inbox of sealed turns and the screen setup.
    struct GuestMatch {
        sim::World world;
        host::TurnInbox inbox;
        data::SavedTerrainLook look;
        std::array<data::Rgb8, content::kMaxPlayers> playerColors{}; // the host's, from the snapshot
```

`src/game/src/seen_view.hpp:40–63`

```cpp
        Change update(const sim::World& world, std::uint8_t hand);
        // Takes the live state of the tiles `dirty` covers (and a tile around), under the entries.
        void syncDirty(const sim::World& world, const sim::TerrainDirty& dirty);
        // Takes the live state of the tiles of `rect` under the entries.
        void syncRect(const sim::World& world, render::TileRect rect);

        [[nodiscard]] sim::TerrainView view(const sim::World& world) const;
        // The field registry as the hand sees it, by ascending tile.
        [[nodiscard]] std::span<const sim::FieldEntry> fields(const sim::World& world) const;

    private:
        void rebuildFields(const sim::World& world);
        void syncVertices(const sim::World& world, const sim::VertexRect& rect);

        bool m_active = false;
        std::vector<sim::SeenTile> m_entries; // the memory the planes are patched with
        std::vector<sim::SeenVertex> m_vertexEntries;
        std::vector<std::uint8_t> m_heights;
        std::vector<std::uint8_t> m_kinds;
        std::vector<std::uint8_t> m_objects;
        std::vector<std::uint8_t> m_overlays;
        std::vector<std::uint8_t> m_locks;
        std::vector<std::uint8_t> m_deposits;
        std::vector<sim::FieldEntry> m_fields;
```

`src/render/include/kr/render/terrain_appearance.hpp:8–11`

```cpp
#include <kr/data/tile_look.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/world.hpp>

```

`src/render/include/kr/render/terrain_appearance.hpp:146–155`

```cpp

        friend constexpr bool operator==(const FieldGround&, const FieldGround&) = default;
    };

    // The ground of every field whose stage its kind's table has, in `fields`' order (ascending tile).
    [[nodiscard]] std::vector<FieldGround> fieldGrounds(std::span<const sim::FieldEntry> fields,
                                                        const data::FieldStages& stages);

    // Overwrites out[] for every field tile in `rect` (clipped to the map) with its stage's tile, rotation 0
    // and no transition layers, as KaM Remake's SetField lays it. Precondition: `fields` ascends by tile,
```

`src/render/src/terrain_appearance.cpp:541–549`

```cpp
    std::vector<FieldGround> fieldGrounds(std::span<const sim::FieldEntry> fields,
                                          const data::FieldStages& stages) {
        std::vector<FieldGround> grounds;
        grounds.reserve(fields.size());
        for (const sim::FieldEntry& field : fields) {
            const std::vector<data::FieldStage>& table =
                field.kind == sim::FieldKind::Corn ? stages.corn : stages.wine;
            if (const auto stage = data::fieldStageIndex(table, field.age, field.stubble)) {
                grounds.push_back({.tile = field.tile, .baseTile = table[*stage].tile});
```

`src/content/include/kr/content/original_map.hpp:76–83`

```cpp
    // A warrior group a mission placed, for sim::World::insertGroup; members[0] carries the flag.
    struct MissionGroup {
        std::uint32_t command = 0; // as MissionUnit::command
        std::uint8_t owner = 0;
        sim::Direction direction = sim::Direction::S;
        std::uint8_t unitsPerRow = 1; // the script's value clamped to 1..members
        std::vector<sim::World::MemberPlacement> members;
    };
```

`src/content/include/kr/content/world_assembly.hpp:106–116`

```cpp
    // A world with the rules of `data` on a 1 x 1 terrain and nothing in it: the template sim::loadWorld()
    // fills, since it keeps the template's rules and reads terrain, seed and entities from the save.
    [[nodiscard]] sim::World makeRulesWorld(const SimData& data, std::uint64_t seed = 0);

    // Houses first, then units and groups in mission order (ADR-0008 point 4). The mission import already
    // checked every place, so anything populateWorld() cannot insert is a bug and is reported on `log`, as
    // are goals and events the world rejects. Takes the map's terrain. `ids`, if given, receives the entities
    // as populateWorld() reports them. Ends with sim::World::startFog(`fog`), so fog sharing follows the
    // mission's alliances.
    [[nodiscard]] sim::World buildWorld(OriginalMap& map, const SimData& data, std::uint64_t matchSeed,
                                        core::Logger& log, PopulatedIds* ids = nullptr,
```

`src/content/include/kr/content/command_loop.hpp:16–27`

```cpp
    // Something that queues commands into the world (World::enqueue): the scenario script, the player, a
    // controller. An empty one queues nothing.
    using CommandSource = std::function<void(sim::World&)>;

    // The sources around one tick; every member may be empty.
    struct CommandTick {
        // Queues the tick's commands before the log takes them: scripted orders, the player, the editor.
        CommandSource preTick;
        // Gets the entry of the tick (appendCommandLog()); null keeps no log.
        std::vector<CommandLogEntry>* log = nullptr;
        // Reads the world right after World::tick(), before the controllers queue anything (the evaluator,
        // the state hash the replay compares).
```

`src/content/include/kr/content/match_assembly.hpp:20–26`

```cpp

    // A match ready to hand to the game session.
    struct MatchSetup {
        sim::World world;
        data::SavedTerrainLook look;
        std::array<data::Rgb8, kMaxPlayers> playerColors{};
        std::uint8_t localHand = 0;
```

`src/content/include/kr/content/save_file.hpp:228–236`

```cpp
    struct LoadSaveResult {
        SaveStatus status = SaveStatus::Unreadable;
        std::optional<SaveFile> save;    // with Ok only
        std::optional<sim::World> world; // makeRulesWorld(data) filled from save->world, with Ok only
    };

    // readSave(), then sim::loadWorld() into makeRulesWorld(data); a world that does not load, a command log
    // with an entry at or past the world's tick, or a turn sealed ahead for a tick outside the ones after the
    // world's tick that SavedTurns::sealedAhead covers, is Corrupt.
```

`src/content/include/kr/content/scenario.hpp:32–39`

```cpp
    using ScenarioIds = std::map<std::string, ScenarioEntity, std::less<>>;

    struct Scenario {
        std::string description;
        sim::World world;
        data::SavedTerrainLook look; // the terrain's saved look, for drawing
        std::uint64_t seed = 0;
        std::uint8_t localHand = 0;
```

`src/content/include/kr/content/start_snapshot.hpp:55–62`

```cpp
    struct LoadStartSnapshotResult {
        StartSnapshotStatus status = StartSnapshotStatus::Corrupt;
        std::optional<sim::World> world; // makeRulesWorld(data) filled from the snapshot, with Ok only
        // The inflated sim::saveWorld() bytes, the replay's start; with Ok only.
        std::vector<std::byte> worldBytes;

        [[nodiscard]] bool ok() const noexcept { return status == StartSnapshotStatus::Ok; }
    };
```

`src/server/include/kr/server/server_match.hpp:142–147`

```cpp
        };

        core::Logger& m_log;
        sim::World m_world;
        net::LoopbackPair m_link; // first: the Host's end; second: the server's own receive-only peer
        host::Host m_host;
```
