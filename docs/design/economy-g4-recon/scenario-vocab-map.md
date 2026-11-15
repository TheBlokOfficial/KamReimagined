Pinned to c518c2b (main).

# Scenario vocabulary map: thought read and condition on typed subjects

## 1. Where expectations are parsed and evaluated

Files: `src/data/include/kr/data/scenario_file.hpp` (structs), `src/data/src/scenario_file.cpp` (parser, `Parser::readExpect` at :922), `src/game/src/scenario.cpp` (translation, resolves keys to ids), `src/game/src/scenario_expect.cpp` (evaluator). No separate vocabulary doc lists the fields (grep of docs/ for `eatingIn` and `conditionMin` found none); the structs in the header are the vocabulary. ADR-0017 has no match for "condition" or "thought".

Subject kinds (`scenario_file.hpp:328`) and the typed-subject struct (`:316-326`), which today has no condition:

```cpp
enum class ScenarioSubjectKind : std::uint8_t { Group, Unit, House, Area, Tile, Units, Groups };

struct ScenarioCountExpect {
    std::string type;        // key of units.json
    std::uint8_t typeId = 0; // filled at load from `type`
    std::optional<std::uint8_t> owner;
    std::optional<ScenarioRect> in;
    std::optional<std::uint32_t> min;
    std::optional<std::uint32_t> max;
};
```

Unit (`id`) subject struct, where `condition` is read (`:213-226`):

```cpp
struct ScenarioUnitExpect {
    std::optional<bool> alive; // false: dead or removed
    // The unit's condition: `condition` is exact (not together with the bounds), min <= max.
    std::optional<std::int32_t> condition;
    std::optional<std::int32_t> conditionMin;
    std::optional<std::int32_t> conditionMax;
    std::optional<ScenarioPoint> onTile;
    ...
    std::optional<std::string> eatingIn;   // id of an inn; the unit occupies a seat of it
    std::optional<std::string> carrying;   // ware key the unit carries, or "none"
    std::uint8_t carryingId = 0xFF;        // filled at load; 0xFF for "none"
};
```

Group subject already has `conditionMin`/`conditionMax` over every living member (`scenario_file.hpp:205-207`) and is evaluated per member (`scenario_expect.cpp:193-200`). That is the existing way to read condition of group members, but only for a group addressed by `id`.

Parser, `readExpect` (`scenario_file.cpp:922-1066`). Per-subject allowed condition keys, a global key whitelist, and an `kAllConditions` array whose size must be bumped (53 now). A new key must be added in FOUR places: the `keys(...)` whitelist (:968-999), `kAllConditions` (:943-954, size template argument), the subject's allowed list (`kCountConditions` is 4 long, :933), and the per-subject reader in the switch.

```cpp
static constexpr std::array<std::string_view, 4> kCountConditions{"owner", "in", "min", "max"};
...
const std::array<std::span<const std::string_view>, 7> conditionsOf{
    kGroupConditions, kUnitConditions,  kHouseConditions, kAreaConditions,
    kTileConditions,  kCountConditions, kCountConditions};   // :1044-1046, indexed like kSubjectKeys
```

Typed subject name handling (`:1021-1028`): `units`/`groups` value is the unit type key, stored in `entry.count.type`.

Unit reader (`:1113-1139`): `optionalInteger(value, "condition", path, u.condition, std::int32_t{0}, std::numeric_limits<std::int32_t>::max())`, same for `conditionMin`/`conditionMax`, then exact-vs-bounds and min<=max checks:

```cpp
if (ok && u.condition && (u.conditionMin || u.conditionMax)) {
    return fail(value.find("condition"), memberPath(path, "condition"),
                "is the exact value; conditionMin and conditionMax cannot go with it");
}
if (ok && u.conditionMin && u.conditionMax && *u.conditionMin > *u.conditionMax) {
    return fail(value.find("conditionMin"), memberPath(path, "conditionMin"),
                "must not exceed conditionMax");
}
```

Typed `units`/`groups` reader (`:1216-1235`). OBSTACLE: the final check `needs min or max` means a count entry that only states a condition is rejected unless that check is relaxed (or the entry also gives `min`):

```cpp
case ScenarioSubjectKind::Units:
case ScenarioSubjectKind::Groups: {
    ScenarioCountExpect& c = entry.count;
    ok = optionalInteger(value, "owner", ...) && optionalInteger(value, "min", ...) && optionalInteger(value, "max", ...);
    if (ok) { if (const JsonValue in = value.find("in"); in.valid()) { ok = rect(in, memberPath(path, "in"), c.in.emplace()); } }
    if (ok && !c.min && !c.max) { return fail(value, path, "needs min or max"); }
    if (ok && c.min && c.max && *c.min > *c.max) { return fail(value.find("min"), memberPath(path, "min"), "must not exceed max"); }
    break;
}
```

Evaluator dispatch (`scenario_expect.cpp:692-731`): `Units`/`Groups` go to `checkCount(world, entry)` before the id lookup (:700-703); `Unit` goes to `checkUnit(world, ids, name, id, entry.unit)`.

Evaluator, typed counts (`scenario_expect.cpp:503-538`). `matches` is the filter (type, owner, in). Groups: the first living member stands for the group. A condition filter or a per-unit condition bound fits into `matches` (units) and into the first-living-member rule (groups):

```cpp
std::string checkCount(const sim::World& world, const data::ScenarioExpect& entry) {
    const data::ScenarioCountExpect& want = entry.count;
    const bool groups = entry.subject == data::ScenarioSubjectKind::Groups;
    const auto type = static_cast<sim::UnitType>(want.typeId);
    const auto matches = [&](const sim::Unit& unit) {
        return unit.type == type && (!want.owner || unit.owner == *want.owner) &&
               (!want.in || inRect(unit.tile, *want.in));
    };
    std::uint32_t held = 0;
    if (groups) {
        world.groups().forEachAlive([&](sim::EntityId<sim::Group>, const sim::Group& group) {
            for (const sim::EntityId<sim::Unit> member : group.members) {
                if (const sim::Unit* unit = livingUnit(world, member)) {
                    held += matches(*unit) ? 1 : 0; // the first living member stands for the group
                    return;
                }
            }
        });
    } else {
        world.units().forEachAlive([&](sim::EntityId<sim::Unit>, const sim::Unit& unit) {
            held += !sim::isDeadOrDying(unit) && matches(unit) ? 1 : 0;
        });
    }
    const std::string subject = std::string(groups ? "groups of " : "units of ") + want.type + " ";
    ...min/max messages
```

Evaluator, `checkUnit` condition and not-alive branch (`scenario_expect.cpp:223-270`): a new `thought` check goes beside the condition check, after the `unit == nullptr` early return (a dead unit gets "is not alive, so it has no X" like :242-244):

```cpp
if (unit == nullptr) {
    ...
    if (want.condition || want.conditionMin || want.conditionMax) {
        add(out, subject + "is not alive, so it has no condition");
    }
    ...
    return out;
}
...
if ((want.condition && unit->condition != *want.condition) ||
    (want.conditionMin && unit->condition < *want.conditionMin) ||
    (want.conditionMax && unit->condition > *want.conditionMax)) {
    ... add(out, subject + "condition = " + std::to_string(unit->condition) + ", expected " + ...);
}
```

Translation in `game` (`scenario.cpp:293-306`), where typed subjects get their `typeId`; a thought name would be mapped to `sim::UnitThought` here or in the evaluator, as `data` does not see `sim` (`scenario_file.hpp:273` comment):

```cpp
if (entry.subject == data::ScenarioSubjectKind::Units || entry.subject == data::ScenarioSubjectKind::Groups) {
    const bool groups = entry.subject == data::ScenarioSubjectKind::Groups;
    const data::UnitTypeDefinition* type = findUnit(sim, entry.count.type);
    ... entry.count.typeId = static_cast<std::uint8_t>(type->id);
    continue;
}
```

Existing enum-name pattern to copy for a thought name: `kExhaustionNames` + `optionalName(value, "exhausted", path, kExhaustionNames, h.exhausted)` (`scenario_file.cpp:965-966, 1155`) with `enum class ScenarioExhaustion` in the header (`:232-241`) mapped to the sim enum in `game`.

## 2. Sim public read of thought and condition

`src/sim/include/kr/sim/unit.hpp`:

```cpp
// :742-752
enum class UnitThought : std::uint8_t {
    None,
    Quest, // "?": homeless (W4)
    Home,  // walking home (W7)
    Build, // G2 build tasks
    Stone,
    Wood,
    Eat,   // never stored: shownThought reads it from the condition (T1)
    Death, // never stored, as Eat
};

// :852 (field of Unit)
UnitThought thought = UnitThought::None;

// :941-953
[[nodiscard]] inline UnitThought shownThought(const Unit& unit, const data::UnitRules& rules) noexcept {
    if (unit.owner == kNatureOwner || isDeadOrDying(unit)) {
        return UnitThought::None;
    }
    if (unit.condition <= rules.deathThoughtAtMost) {
        return UnitThought::Death;
    }
    if (unit.condition < rules.hungryBelow &&
        (unit.thought == UnitThought::None || unit.thought == UnitThought::Quest)) {
        return UnitThought::Eat;
    }
    return unit.thought;
}
```

Condition: public field `unit->condition` (int32), read by the evaluator directly (`scenario_expect.cpp:194, 260`). `shownThought` needs a `data::UnitRules&`: the sim holds it as `m_unitDefinitions.types.rules` (`inn.cpp:130`); the evaluator needs a public accessor on `World` for it. I did not find which one exists; check `world.hpp` for `unitDefinitions()` or similar. The renderer reaches it via `types.rules` (`src/game/src/unit_sprites.cpp:178-179`). Unit tests: `tests/sim/unit_thought_test.cpp`.

## 3. Setup of starting condition, and sending a unit at >= 2430 to the inn

Setup: `units[].condition` and `groups[].condition` / `groups[].conditions` (per member), range 0..type max, translated at `scenario.cpp:483-504` (`map.units[i].condition = *file.units[i].condition;`, group members at :499-504). Header comments `scenario_file.hpp:96-98, 105-108`. Units without condition get the drawn default. Barracks equip gives 1620 with no setup (spec B5). Setup file keys: unit `{"id","type","owner","at","fishCount","condition"}` (`scenario_file.cpp:1309`), group `{"id","type","owner","at","count","columns","facing","condition","conditions"}` (:384).

Inn rule, sim side: the check is `unit.condition >= rules.innServesBelow || inn.wareIn[food] == 0` then skip (`src/sim/src/inn.cpp:138`). Who goes to an inn: only the hungry (spec I2, hungry means below `hungryBelow`, 360 in data, `tests/data/unit_types_test.cpp:35`). No command, order or setup in the scenario vocabulary sends a unit at >= 2430 to an inn, and an idle unit never goes on its own. The within-visit case cannot show the rule cleanly: a unit entering at 300 gets 1380 after bread and 2700 after sausage, and wine/fish are also bounded by the "fewer than 2 foods" rule (I5), so the 2430 skip is not isolated. The only existing test with 2430 is the unit test fixture `tests/sim/inn_test.cpp:78` (rules only).

Minimal vocabulary that would allow it (decision for the implementer or orchestrator; not chosen here):
- A unit setup key (for example `"eatAt": "<inn id>"`) that gives the unit an `EatTask` toward that inn at setup, same walk and entry as a hungry unit; or
- A hand order `sendToInn` (tick, hand, unit id, inn id) that does the same at a given tick. Either needs a sim entry point to start an `EatTask` regardless of hunger (a test or command hook), which does not exist as far as I saw (not searched in `world.cpp`).

A cheaper alternative that tests the same rule: put a hungry serf (condition 300) with a hunger-threshold-crossing food order so it ends a first meal at >= 2430 before the second food, e.g. condition 1500 is not hungry, so this fails. Conclusion: no cheap route; the setup key or order above is needed.

## 4. Spec rows

`docs/design/economy-g4-people.md`:

- T1 (:77, row is one long line; the thresholds): "Death if condition ≤ 120; Eat if condition < 360 and the task thought is None or Quest; else the task thought ... Pins: Eat at 359, not at 360; Death at 120; Home beats Eat."
- C3 (:119): `| C3 | Thresholds | Hungry < 360; Death thought ≤ 120; the inn serves while < 2430; death at ≤ 0 (CD §2). Data (§8 X3) | Observable |`
- B5 (:92): `... a warrior is created inside with condition 1620 (fixed, 0.6 × 2700, no draw), `UnitTrained` (BR §1)`
- I5 (:132): `... run the food checks in order bread, sausage, wine, fish (the inn's input order): eat a food when condition < 2430 and the ware is in stock; bread and sausage once each, wine and fish only while fewer than 2 foods were eaten. Each meal lasts 116 ticks ...`
- B6 (:93, long line; join part): "On the tick he reaches the street tile: he joins the nearest warrior of the same group kind (melee, anti-horse, ranged, mounted) already in a group within radius 5 (tie: smaller distance², then lower group id); else a new 1-man group. ... Only a new 1-man group walks to the rally point, when set and reachable (BR §1)"
- Scenario plan lines (:199-201, partial): "...type spends its wares and one recruit, gives condition 1620, stops at the first failure of a count; join within radius 5 or a new group to the rally point; Eat thought from condition < 360, Death at ≤ 120, death at 0; a unit at 300 eats bread then sausage and leaves at 2700 after 232 ticks without decay; wine then fish gives 2460; ≥ 2430 eats nothing; a 7th ..."
- Note from :191 (slice table): "23 (inn) | house `eaters` (count); unit `thought` (the shown value)" and :192 "26 (feeding) | group order `feed`; unit `carrying`": the spec already names `unit thought` as the planned scenario vocabulary.

`docs/decisions/0020-economy-g4.md`: no row with the numbers beyond the people doc; :38 "**Thoughts** (T1-T6): tasks keep setting `Unit::thought`; Eat and Death are not stored. `shownThought(unit)` is a pure read over condition and the task thought."

Boundary note: the radius is 5 in the spec (B6); the "6 fails" side needs to know whether the distance is Euclidean or tile-based and compared in squares (`dist² <= 25`); the row says "distance²" only for the tie-break. Verify in the barracks code before writing the boundary scenario.

## 5. Pattern scenario reading condition by `id`

`tests/data/scenarios/inn_serf_eats.json` (full file; `expect` lines 38-48 are the pattern):

```json
{
  "format": 1,
  "description": "A hungry serf (condition 300) walks to a finished inn holding one bread and one sausage, ... Measured ticks (slice 30b): seated 56-287, ...",
  "seed": 1,
  "localHand": 0,
  "terrain": {
    "legend": { ".": "grass" },
    "rows": [ "....................", ... 20 rows of 20 dots ... ]
  },
  "players": [ { "hand": 0 } ],
  "houses": [
    { "id": "inn", "type": "inn", "owner": 0, "at": [10, 8], "wares": { "bread": 1, "sausage": 1 } }
  ],
  "units": [
    { "id": "serf", "type": "serf", "owner": 0, "at": [10, 13], "condition": 300 }
  ],
  "expect": [
    { "at": 55, "house": "inn", "eaters": 0 },
    { "during": [56, 287], "house": "inn", "eaters": 1 },
    { "during": [56, 287], "unit": "serf", "eatingIn": "inn" },
    { "at": 288, "house": "inn", "eaters": 0 },
    { "during": [56, 171], "unit": "serf", "condition": 1375 },
    { "during": [172, 289], "unit": "serf", "condition": 2700 },
    { "at": 290, "unit": "serf", "condition": 2699 },
    { "at": 288, "house": "inn", "inputMax": { "bread": 0, "sausage": 0 } },
    { "at": 289, "unit": "serf", "insideHouse": false }
  ]
}
```

Other scenarios reading condition by `id`: `inn_full_seventh_eater.json` (10), `starvation_serf_dies.json` (5), `inn_wine_fish_restore.json` (5), `condition_count_vocabulary.json` (5, a vocabulary scenario: best place to add typed-subject coverage). Group condition by group `id`: `feed_members_below_threshold.json`, `starvation_group_decays.json`.
