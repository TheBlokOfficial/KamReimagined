# Unit kind map

Pinned to 5c7e6e9 (main, taken from the session git status; this slice had no shell to run `git rev-parse`).

## kNatureOwner comparisons in src/

`kNatureOwner = 255` is defined at `src/sim/include/kr/sim/unit.hpp:34`. No house or tile is nature-owned: every use is a
unit owner or an owner id. "Animal" means the unit is an animal; "owner id" means a bare owner value, not a unit.

| Site | Expression | Meaning | Action |
|---|---|---|---|
| sim/include/kr/sim/unit.hpp:943 | `unit.owner == kNatureOwner \|\| isDeadOrDying(unit)` (shownThought) | animal | helper |
| sim/src/citizen_home.cpp:29 | `unit.owner == kNatureOwner \|\| !unit.group.empty() \|\| ...` | animal | helper |
| sim/src/citizen_home.cpp:130 | same prefix (leaveClosedHome) | animal | helper |
| sim/src/combat_policy.cpp:30 | `unit.owner == kNatureOwner \|\| isDeadOrDying(unit)` (projectileCannotHit) | animal | helper |
| sim/src/combat_policy.cpp:15 | `owner == kNatureOwner \|\| other == kNatureOwner` (isEnemy, two owner ids) | owner id | keep |
| sim/src/house_work.cpp:257 | `unit->owner != kNatureOwner && unit->isBusy()` | animal | helper |
| sim/src/inn.cpp:34 | `unit.owner != kNatureOwner && unit.group.empty() && ...` (eatsAtInn) | animal | helper |
| sim/src/unit_death.cpp:52 | `unit->owner == kNatureOwner` (animals vanish, no corpse) | animal | helper |
| sim/src/unit_interaction.cpp:80 | `!unit.isStepping() && unit.owner != kNatureOwner` | animal | helper |
| sim/src/unit_interaction.cpp:284 | `context.opponent->owner == kNatureOwner ? Wait : Pass` | animal | helper |
| sim/src/unit_interaction.cpp:358 | `unit.owner == kNatureOwner \|\| theirs->routeIndex >= ...` | animal | helper |
| sim/src/unit_interaction.cpp:404 | `!checkFreq(...) \|\| unit.owner == kNatureOwner` | animal | helper |
| sim/src/unit_interaction.cpp:422 | `other->owner == kNatureOwner \|\| ...` | animal | helper |
| sim/src/unit_walk.cpp:230 | `(unit.owner == kNatureOwner) == animals` (people-then-animals pass) | animal | helper |
| sim/src/unit_walk.cpp:245 | `unit.owner != kNatureOwner && !isDeadOrDying(unit) && starve(...)` | animal | helper |
| sim/src/unit_walk.cpp:283 | `unit.owner == kNatureOwner && holds_alternative<NoTask>` | animal | helper |
| sim/src/unit_walk.cpp:307 | `unit.owner != kNatureOwner && unit.condition == 0 && ...` | animal | helper |
| sim/src/unit_walk.cpp:319 | `unit.group.empty() && unit.owner != kNatureOwner && stay != nullptr ...` | animal | helper |
| sim/src/world.cpp:671 | `unit.owner != kNatureOwner && unit.group.empty() && deliveryHold == 0` (isFreeCarrier) | animal | helper |
| sim/src/world.cpp:745 | `unit.owner != kNatureOwner && unit.group.empty()` (isFreeBuilder) | animal | helper |
| sim/src/world.cpp:188 | `owner == kNatureOwner ? animal.initialStay : 0` (createUnit, owner parameter, unit not built yet) | owner id | keep |
| sim/src/world_internal.hpp:57 | `owner < kMaxPlayers \|\| owner == kNatureOwner` (isUnitOwner, validity) | owner id | keep |
| sim/src/world_save.cpp:291 | `unit.owner == kNatureOwner && steer->stuckFor <= ...` (load check) | animal | helper |
| game/src/unit_pick.cpp:44 | `unit->owner != sim::kNatureOwner && !isDeadOrDying` (isPickableUnit) | animal | helper |
| game/src/unit_sprites.cpp:259 | `unit.owner == kNatureOwner ? kNoTeam : unit.owner + 1` | animal | helper |
| game/src/unit_sprites.cpp:530 | `addUnits(sim::kNatureOwner)` (draw pass over the nature owner) | owner id | keep |
| content/src/mission_units.cpp:215 | `animal ? sim::kNatureOwner : *hand` (assigns the owner from the type's kind) | owner id | keep |

Comment-only mentions: content/original_map.hpp:52, game/unit_sprites.hpp:88, sim/combat_policy.hpp:22, unit.hpp:822,
world.hpp:531. Tests use the constant to build animals and stay as they are.

That makes 22 "animal" sites to replace and 5 owner-id sites to keep (the 22 do not count the tests).

**Owner is the truth for "animal", not the type's kind.** Tests build animals as `insertUnit(kSerf, kNatureOwner, ...)`
(tests/sim/unit_test.cpp:103, 153; tests/game/unit_sprites_test.cpp:229, 278, 733), so a kind lookup would disagree with
the owner there. The importer derives the owner from the kind (mission_units.cpp:200, 215), so the two agree in
production data only by construction.

## Where kinds are defined, and existing helpers

| What | Where |
|---|---|
| `enum class UnitKind { Citizen, Warrior, Animal }` | data/include/kr/data/unit_types.hpp:53 |
| `UnitTypeDefinition::kind`, `groupType` (optional, warriors only), `equip` (warriors only) | unit_types.hpp:72-84 |
| Values per type | data file `assets_src/units/units.json` (36 `"kind"` keys, one per type) |
| Load-time consistency (group type iff Warrior, equip only for Warrior, animal checks) | data/src/unit_types.cpp:117, 127, 375 |
| House data checks worker is Citizen, soldier is Warrior | data/src/house_types.cpp:611-621 (`kindOf` lambda) |
| `isRangedUnit(world, unit)` (groupType == Ranged) | sim/combat_policy.hpp:49, combat_policy.cpp:41 |
| `isRangedGroup(world, group)` | sim/group_combat.hpp:18 |
| private `isWarrior(world, unit)` (kind == Warrior) | sim/src/group_combat.cpp:22, anonymous namespace |
| `isDeadOrDying(unit)` | unit.hpp:936 |
| `isBarracks(...)`, `isStore(...)` (house side) | sim/src/ware_slot.hpp:82 |

So the categories are already in a data file and not in code tables; there is no `isCitizen` or `isAnimal` anywhere, and
no hand-written unit-type id ranges (the Grep for `.type ==` finds only serf/builder identity and house types).

## Hand-written kind checks a helper would replace

All are `types[index].kind == data::UnitKind::X` after a bounds check on the type index.

| Site | Expression | Helper |
|---|---|---|
| sim/src/group_combat.cpp:22-26 | private `isWarrior` definition | becomes the shared one |
| sim/src/combat_detect.cpp:147-148 | `index < types.size() && types[index].kind == Warrior` (sorts targets into warriors/civilians) | `isWarrior` |
| sim/src/combat_fight.cpp:100-102 | same, for the victim of a house-attack member | `isWarrior` |
| sim/src/deliver.cpp:170-171 | `types[warrior.type].kind == Warrior` (food to a warrior) | `isWarrior` |
| game/src/unit_pick.cpp:64-66 | `types[type].kind == Citizen` (isSelectableCitizen) | `isCitizen` |
| sim/src/snapshot.cpp:35-38 | `kind != Citizen` (kind passed in as a parameter) | keep, takes a kind |

Not replaced, because they test a type definition and not a unit: content/mission_units.cpp:176, 200, 233, 274, 279, 288,
content/scenario_build.cpp:189, 216, content/scenario_resolve.cpp:73, data/*. barracks.cpp:168, 188 and
combat_fight.cpp:248 compare `groupType`, which is a different question and stays.

## group.empty() used as a civilian test

`Unit::group` empty means "not a member of a group" (world_check.cpp:170 ties it to the group member lists, and a data
check at unit_types.cpp:127 makes only warriors group members). Sites in src:

| Site | Context | Reads as |
|---|---|---|
| sim/src/citizen_home.cpp:29 | updateGoHome: `owner==nature \|\| !group.empty() \|\| dying \|\| none_of(economy worker/resident == type)` then return | civilian, but the type test already excludes warriors |
| sim/src/citizen_home.cpp:130 | leaveClosedHome: same prefix, then `home.empty()` | same, and a warrior has no home |
| sim/src/inn.cpp:34 | eatsAtInn: `!nature && group.empty() && !dying && (type == serf \|\| builder \|\| worker/resident)`, comment "never a warrior" | civilian, type test excludes warriors |
| sim/src/world.cpp:671 | isFreeCarrier: `type == serf && NoTask && ... && group.empty() && deliveryHold == 0` | redundant with the type |
| sim/src/world.cpp:745 | isFreeBuilder: `type == builder && NoTask && ... && group.empty()` | redundant with the type |
| sim/src/unit_walk.cpp:319 | `insideHouse && home.empty() && NoTask && group.empty() && !nature && stay ...` then `leaveHouse(id)` | no type test: any free unit inside a foreign house walks out |
| sim/src/barracks.cpp:130 | joinGroupOnExit: `!unit.group.empty() \|\| dying` return | "already a member", not a civilian test |
| sim/src/barracks.cpp:186 | nearestJoinableGroup: `other->group.empty()` skips non-members | "not a member" |
| sim/src/unit_walk.cpp:398 | checkForEnemy: `unit.group.empty() \|\| insideHouse ...` return false (W9: only a member searches) | "not a member" |
| sim/src/unit_death.cpp:40 | `!group.empty()` then leaveGroup | "is a member" |
| game/src/unit_pick.cpp:54 | selectionFor: `hit.group.empty()` means nothing to select | "not a member" |
| sim/src/world_check.cpp:170-173 | invariants incl. `group.empty() \|\| !joinsGroupOnExit` | invariant |

Only the first five are a civilian test by implication, and in all five the type test next to it already decides, so
`group.empty()` never changes the result there. A helper `isCitizen` would make them explicit and let the `group.empty()`
term go (it is a safe removal: warriors are the only group members, and the type tests are not warriors).

## joinsGroupOnExit lifecycle

| Step | Site |
|---|---|
| Field and doc: group-less equipped warrior, becomes a one-man group on the street tile his exit reaches | unit.hpp:857-859 |
| Initial value false | world.cpp:212 |
| Set true, together with `equippedIn`, in the same call that spawns him inside the barracks | barracks.cpp:60-61 (EquipWarriors) |
| Cleared (and `equippedIn` taken) first thing in joinGroupOnExit | barracks.cpp:127-129 |
| joinGroupOnExit called at the end of an exit | world_houses.cpp:293 (leaveHouse arrival) and unit_walk.cpp:304 (AbandonWalk arrival) |
| Joins the nearest group (radius 5, same hand and group type) or makes a new one-man group; bails if already a member or dying; with a full group pool he stays group-less | barracks.cpp:130-150 |
| Serialised, loaded with the check `joinsGroupOnExit \|\| equippedIn.empty()` | unit.hpp:923-925 |
| Invariant: a member never carries the flag | world_check.cpp:173 |

So between EquipWarriors and his exit the warrior is group-less and flagged, inside the barracks, `home` empty,
NoTask. The flag is meant to be true exactly in that window.

## Verdict on the joinsGroupOnExit question

Not a bug today. In that window, which checks see him:

- citizen_home 29, 130, inn 34, isFreeCarrier, isFreeBuilder: all also test the unit type (worker, resident, serf,
  builder) and a warrior matches none, so `group.empty()` is not what decides.
- unit_walk.cpp:319: it does catch him, and that is wanted, since this is the path that walks him out of the barracks
  (his exit then triggers joinGroupOnExit). The comment there says a free unit inside a house that is not its home
  steps out.
- barracks.cpp:186 (nearestJoinableGroup) skips him as a candidate, correct since he is not a group yet.
- unit_walk.cpp:398: he does not auto-search for enemies until a member, matching W9.

A wrong catch would need a site that treats group.empty() as the whole civilian test with no type test. None exists now.
The risk appears if the refactor replaces a `group.empty()` guard by `isCitizen`-style kind logic in a site that today
relies on group.empty() alone (unit_walk.cpp:319 is the one): `isCitizen` there would stop the flagged warrior from
leaving the barracks, and he would sit inside forever. The scenario that would show it: equip one warrior in a built
barracks with a free street tile at the door, run ticks, expect a one-man group on the street (UnitTrained event, then
group count 1, flag cleared). Keep unit_walk.cpp:319 as `!isAnimal(unit)` plus `group.empty()`.

## Proposal

**Home and signatures.** Two headers, both in module sim:

- `src/sim/include/kr/sim/unit.hpp`, next to `isDeadOrDying` (needs no World, since owner is the truth for animals):
  `[[nodiscard]] inline bool isAnimal(const Unit& unit) noexcept { return unit.owner == kNatureOwner; }`
- new `src/sim/include/kr/sim/unit_kind.hpp` with `src/sim/src/unit_kind.cpp` (kind needs the type table):
  `data::UnitKind kindOf(const World&, const Unit&) noexcept` (bounds-checked, as the private code is),
  `bool isWarrior(const World&, const Unit&) noexcept`, `bool isCitizen(const World&, const Unit&) noexcept`.
  Declared with the other combat predicates is also fine; unit_kind.hpp keeps it findable. The same naming pattern as
  `isRangedUnit(world, unit)`, so no `isCivilian` (a second name for Citizen).

**Sites that change.** 22 animal sites (table above, "helper"), 4 kind sites (combat_detect, combat_fight, deliver,
group_combat definition moves out) and unit_pick:66 (game, 1 site). Optional follow-up: drop the redundant
`group.empty()` from isFreeCarrier, isFreeBuilder and the inn and citizen_home guards (a behaviour-neutral cleanup, do it
only with the scenario above passing).

**Estimated production line delta.** About +12: +10 for the new header and source (3 functions, one inline), -5 for the
removed private `isWarrior`, -8 for the four inlined bounds-check kind lookups, and the 22 animal replacements are
line-neutral. Net roughly +10 to +15 lines in src.

**Kept as is.** The five owner-id sites, content/data type-definition checks, groupType comparisons.

**Open point for the orchestrator.** Whether `isAnimal` should also assert agreement with `UnitKind::Animal` in
`World::check` (a consistency check at load), since the two sources could diverge in tests that build animals from a
serf type.
