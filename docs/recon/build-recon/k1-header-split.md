# K1: narrow the `world.hpp` include graph

Pinned to commit 24cb99ba. Starting point: [build-time.md](build-time.md) (measured at b13394e3).

## Goal and what is reachable

Goal: a change in a main `sim` or `data` header rebuilds a few dozen files, not about 316.

**For `world.hpp` itself this goal is not reachable by header splitting.** `World` has about 200 private member
declarations in the class, and `sim/src` (about 55 files) plus the `sim` tests (about 65) use the full class. Adding
one private method will still rebuild every one of them. Splitting can remove the files that only get `world.hpp`
by accident: estimate **314 to about 210**. Going lower needs the private members declared outside the public class
(a friend struct in a `sim/src` header, no indirection, but a large mechanical rewrite of `sim/src`). That changes
the architecture of `World` and is the owner's decision; it is **not** part of K1.

No pimpl, no runtime change, no new dependency. Module edges stay as in `docs/architecture/overview.md` (all new
headers live in the module that already owns the types).

## Which headers cause rebuilds

Transitive: objects depending on the header, out of 802 (`ninja -t deps`, from build-time.md, not re-measured).
Direct: counted by Grep for the `#include` line over `src`, `tests`, `tools`.

| Header | Transitive | Why so wide |
|---|---|---|
| `data/json.hpp` | 481 | almost every data header includes it, mostly only for `JsonError error;` |
| `data/color.hpp` | 473 | via `ware_types.hpp`; tiny, rarely edited, leave it |
| `data/anim_loop.hpp` | 427 | via `unit_dat`, `unit_types`, `house_dat` |
| `data/unit_dat.hpp`, `ware_types.hpp`, `unit_types.hpp` | 422, 412, 409 | via `sim/house.hpp`, `sim/unit.hpp` |
| `sim/direction.hpp`, `terrain_kind.hpp` | 379, 379 | basic types, leave them |
| `sim/house.hpp`, `terrain.hpp`, `command.hpp` | 351, 348, 345 | real state types used by `World` and by the UI |
| `sim/world.hpp` | 314 | 155 files include it directly: 41 headers and 114 `.cpp` |

Per-TU direct counts were taken only for `world.hpp`.

The two accidental routes to `world.hpp`:

1. `render/terrain_appearance.hpp:10` includes it only for `sim::FieldEntry` (`:151`). `terrain_renderer.hpp`
   includes `terrain_appearance.hpp`, so most of `render`, the camera, `gizmo`, editor code and render tests follow.
2. `content/original_map.hpp:25` includes it only for `World::MemberPlacement` (`:83`), `FieldKind` (`:160`) and
   `World&` (`:341`). It is under `map_document`, `kr_map`, `mapdoc`, `world_assembly`, `match_assembly`,
   `controller_set` and `scenario_file`.

A third route: `content/save_file.hpp` includes `match_assembly.hpp`, `world_assembly.hpp` and `world.hpp`, mainly
for `MissionMode` and `LoadSaveResult::world`; `command_loop`, `controller_set`, `turn_save`, the menu save pages
and autosave all include it.

## What each including header really needs

| Header (includes `world.hpp` or a carrier of it) | Needs |
|---|---|
| `render/terrain_appearance` | `FieldEntry` |
| `content/original_map` | `MemberPlacement`, `FieldKind`, `Alliance`, `class World;` |
| `content/world_assembly` | `class World;` (returns it by value: legal in a declaration), `UnitDefinitions`, `TreeRules`, `FogMode` |
| `content/command_loop` | `class World;` (only `World&`, `:18-46`) |
| `content/save_file` | `class World;` for `appendCommandLog` once `LoadSaveResult` moves out |
| `host/controller_set`, `host/host` | `class World;` (only `const World&` / `const World*`) |
| `game/include`: `goal_text`, `group_attack`, `group_march`, `group_panel`, `house_panel`, `panel_ui`, `pending_view`, `unit_pick`, `unit_sprites` | `class World;` in signatures and pointers (check inline bodies; the compiler will) |
| `game/src`: `build_cursor`, `ground_decals`, `match_gizmo`, `match_pacer`, `minimap`, `seen_view`, `sound_director`, `world_view` | `class World;` |
| `mapdoc/brush`, `sim/build_query` | `class World;` |
| Keep the full include | `match_assembly`, `scenario`, `scenario_expect`, `start_snapshot`, `start_snapshot_wire`, `display_world`, `server_match`, `game_session`, `guest_start` (hold a `World` or `optional<World>` member); `match_screen.hpp` and `game_session.hpp` call it inline; `scenario_internal.hpp`, `content_scenario_driver.hpp` inline calls; `sim/src` private headers |

## Proposed split

New headers. No member has to become out-of-line.

`sim/include/kr/sim/field.hpp`: move from `world.hpp:53-69`, comments included (self-contained, no ADR numbers):

```cpp
enum class FieldKind : std::uint8_t { Corn, Wine };
struct FieldEntry { std::uint32_t tile = 0; FieldKind kind = FieldKind::Corn; std::uint8_t age = 0;
                    bool stubble = false; friend bool operator==(const FieldEntry&, const FieldEntry&) = default; };
inline constexpr std::uint32_t kFieldGrowthPeriod = 200;
```

`sim/include/kr/sim/member_placement.hpp` (includes `direction.hpp`; `UnitType` as the opaque
`enum class UnitType : std::uint8_t;`, as `command.hpp:149` does):

```cpp
struct MemberPlacement { UnitType type{}; TilePos tile; std::int32_t condition = 0; };
```

In `World` (`world.hpp:91-96`) keep `using MemberPlacement = sim::MemberPlacement;`, so no call site changes.

`content/include/kr/content/mission_mode.hpp`: move `enum class MissionMode : std::uint8_t { Build, Fight };` from
`match_assembly.hpp:19`; `match_assembly.hpp` includes it.

`content/include/kr/content/load_save.hpp` (includes `save_file.hpp`, `world.hpp`): move `LoadSaveResult` and
`loadSave` from `save_file.hpp:228-238`:

```cpp
struct LoadSaveResult { SaveStatus status = SaveStatus::Unreadable; std::optional<SaveFile> save;
                        std::optional<sim::World> world; };
[[nodiscard]] LoadSaveResult loadSave(const std::filesystem::path& path, const SimData& data,
                                      std::uint64_t fingerprint);
```

`save_file.hpp` then: forward `namespace kr::sim { class World; }` and `struct SimData;` if still named; include
`mission_mode.hpp`, `sim/group.hpp`, `sim/house.hpp`, `sim/direction.hpp`, `sim/world_save.hpp`,
`data/color.hpp`, `data/saved_terrain_look.hpp`; write `sim::kMaxPlayers` instead of `content::kMaxPlayers`
(the latter comes from `original_map.hpp`).

`data/include/kr/data/json_error.hpp` (step 4): move `JsonPosition` and `JsonError` from `json.hpp:23-39`
(includes `<cstddef>`, `<string>`); `json.hpp` includes it. `JsonError::toString` stays defined where it is.

Explicit includes to add in headers that lose `world.hpp`:

- `original_map.hpp`: `sim/field.hpp`, `sim/member_placement.hpp`, `sim/combat_policy.hpp` (`Alliance`),
  `sim/group.hpp`; `std::vector<sim::MemberPlacement> members;`.
- `world_assembly.hpp`: `sim/fog.hpp`, `sim/tree_growth.hpp`, `data/ware_distribution.hpp`.
- Game headers: whichever of `command.hpp`, `house.hpp`, `unit.hpp`, `group.hpp`, `entity_id.hpp` their
  signatures name by value.

## Call sites

Rule, for every step: build all targets; each file that now fails with "incomplete type" or "not declared" gets the
direct include of what it uses (`kr/sim/world.hpp`, `kr/content/load_save.hpp`, `kr/content/world_assembly.hpp`).
Never add it back to a header. Keep the include order of `.clang-format`.

- `render/terrain_appearance.hpp:10`: replace `world.hpp` with `field.hpp`.
- `original_map.hpp:25,83`; `world_assembly.hpp:24`; `command_loop.hpp:4`; `save_file.hpp:3,4,7,228-238`;
  `controller_set.hpp:9`; `host.hpp:8`.
- Menu pages `lobby_setup_panel.hpp`, `map_editor_page.hpp`, `single_map_page.hpp` include `match_assembly.hpp` but
  name none of its types: replace with `world_assembly.hpp`; their `.cpp` adds `match_assembly.hpp` if it calls
  `defaultPlayerColors`. This frees `menu.hpp`.
- `mapdoc/map_file.hpp:4` includes `match_assembly.hpp`: replace with what it names (not read in full; verify).
- `.cpp` files needing a new direct include: about 30-60 (estimate: 208 files mention `World`, part of them already
  include it directly).

## Steps

Each leaves `main` green and fits one agent. Lines are estimates of read / written.

| # | Content | Read / write | Expected objects after touching `world.hpp` |
|---|---|---|---|
| 0 | Baseline measurement (below); no code change | 200 / 20 | 314 |
| 1 | `field.hpp`, `member_placement.hpp`, `terrain_appearance` and `original_map` + `world_assembly` headers; fix includes | 2500 / 150 | about 270 |
| 2 | `mission_mode.hpp`, `load_save.hpp`, forward declarations in `command_loop`, `save_file`, `controller_set`, `host`; menu and `mapdoc/map_file` includes; fix includes | 2500 / 180 | about 250 |
| 3 | Forward declarations in the `game`, `mapdoc/brush`, `sim/build_query` headers of the table; fix includes | 2800 / 180 | about 210 |
| 4 | `json_error.hpp`; data headers that only hold `JsonError` include it instead of `json.hpp` (grep `JsonError` under `data/include`, about 25 headers); fix includes in loaders | 2000 / 120 | `json.hpp`: 481 to about 80 |
| 5 | PCH measurement only (below) | 300 / 30 | unchanged |

The middle figures for steps 1 and 2 are the least certain: a TU stays dependent while any one route remains.

Step 4 is independent of 1-3 and can run beside them in another slot. Its value is low unless `json.hpp` is edited;
drop it first. `mission_events.hpp` names `JsonValue` in a declaration (`:158`): forward `class JsonValue;`.
`json_fields.hpp` keeps `json.hpp`.

No new tests: compilation is the check. Run the full quick suite in each step (public headers of several modules
change). No save, network or data format changes.

Not split in K1: `unit_types.hpp`, `house_types.hpp`, `work_plans.hpp`, `house.hpp`, `unit.hpp`, `command.hpp`.
`World` holds or returns their types by value, so their dependents do not fall much without the `World` change
above. This was not examined declaration by declaration.

## Precompiled headers

A PCH does not reduce the number of objects rebuilt and cannot help when a project header in it changes. Only
stable headers are candidates (standard library, Catch2). Step 5: on the five slowest objects (build-time.md, "To
repeat", item 3) compare `-ftime-report` front-end with back-end time. Stop if the front end is under about 30%.
Otherwise try `target_precompile_headers` in a probe folder; ccache needs
`sloppiness = pch_defines,time_macros`, and a PCH can hide a missing include. Report the numbers; adopting it is a
separate slice.

## How to measure (before step 1 and after each step)

In one slot, no other build running, tree already built. For each of `sim/include/kr/sim/world.hpp`,
`house.hpp`, `terrain.hpp`, `command.hpp`, `data/include/kr/data/json.hpp`:

- Count without building (objects that depend on the header):

```powershell
. tools/env.ps1
ninja -C build/debug -t deps | Out-File $env:TEMP\deps.txt
$obj = $null; $hit = @{}
foreach ($l in Get-Content $env:TEMP\deps.txt) {
    if ($l -match '^(\S.*): #deps') { $obj = $Matches[1] } elseif ($l -match 'kr[/\\]sim[/\\]world\.hpp$') { $hit[$obj] = 1 }
}
$hit.Count
```

- Wall time, only for `world.hpp`: append `namespace kr::sim { inline constexpr int kProbe = 1; }`,
  `Measure-Command { tools/kr.ps1 build }`, restore with `git checkout -- <file>`, rebuild. Change the number
  between runs so ccache misses.

## Done when

- `render`, `ui`, `menu` headers and `content/original_map`, `world_assembly`, `command_loop`, `save_file`,
  `host/host`, `controller_set` no longer include `world.hpp`, directly or transitively.
- Objects depending on `world.hpp`: at most about 220 (from 314), with before and after counts and wall times
  reported.
- Warning-free build of all targets, formatted, full quick suite green.

## Main risk

The gain is modest (about one third of `world.hpp` rebuilds) against edits in many files, and a single forgotten
route keeps a large group of files dependent. After step 1, check the count with `ninja -t deps` before going on;
if the fall is much smaller than estimated, find the remaining route or stop.
