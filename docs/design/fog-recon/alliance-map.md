# Fog alliance sharing: code map

Pinned to commit `433de67bb1b954618919317e8ecd259b08c84e55` (main, clean). Spec: `docs/sessions/2026-12-02-phase5-fog-s2b-s3.md` "Open: alliance fog sharing". Excerpts are verbatim, trimmed where marked `...`.

## 1. Remake reference

`D:\Projekty\kam_remake_ref\src\hands\KM_HandsCollection.pas:1118-1139`

```pascal
procedure TKMHandsCollection.RevealForTeam(aPlayer: TKMHandID; const Pos: TKMPoint; Radius, Amount: Word);
  fHandsList[aPlayer].FogOfWar.RevealCircle(Pos,Radius,Amount);
  for I := 0 to fCount - 1 do
    if (I <> aPlayer) and (fHandsList[aPlayer].Alliances[I] = atAlly) and fHandsList[aPlayer].ShareFOW[I] then
      fHandsList[I].FogOfWar.RevealCircle(Pos, Radius, Amount);

procedure TKMHandsCollection.SyncFogOfWar;   // "Synchronize FOW between players (e.g. when alliances change)"
  for I ... for K ...
  if (I <> K) and (fHandsList[I].Alliances[K] = atAlly) and fHandsList[I].ShareFOW[K] then
    fHandsList[K].FogOfWar.SyncFOW(fHandsList[I].FogOfWar);
```

Direction: `Alliances[X][Y]` is how X sees Y, same as our `World::alliance(X, Y)`. So Y receives X's reveals iff `alliance(X, Y) == Ally`. SyncFOW merges the explored data once on an alliance change.

## 2. Fog state: header

`src/sim/include/kr/sim/fog.hpp:20-30` (source row, `group` is the fog group of the owner)

```cpp
struct FogSource {
    std::uint32_t slot = 0; std::uint32_t generation = 0;
    std::int32_t x = 0; std::int32_t y = 0;
    std::uint8_t group = 0;
    std::uint8_t houseType = 0; // 0 for a unit
    std::uint8_t radius = 0;
    friend bool operator==(const FogSource&, const FogSource&) = default;
};
```

`fog.hpp:39-55` (public API that changes)

```cpp
// Groups from `shares`, per hand the bits of the hands it shares fog with (symmetric): a connected
// set that is a clique is one group, any other set falls apart into one group per hand. ...
void start(FogMode mode, const std::array<std::uint32_t, kMaxPlayers>& shares);
void update(const Pool<Unit>& units, const Pool<House>& houses, const UnitDefinitions& definitions,
            const data::HouseTypeTable& houseTypes);
void rebuildViewers(const data::HouseTypeTable& houseTypes);
[[nodiscard]] std::uint8_t groupOf(std::uint8_t hand) const noexcept;
[[nodiscard]] std::size_t groupCount() const noexcept { return m_explored.size(); }
[[nodiscard]] bool isExplored(std::uint8_t hand, TilePos tile) const noexcept;
[[nodiscard]] bool isVisible(std::uint8_t hand, TilePos tile) const noexcept;
```

`fog.hpp:88-100` (storage)

```cpp
std::array<std::uint8_t, kMaxPlayers> m_handGroup{};
std::vector<std::vector<std::uint8_t>> m_explored; // per group, a bit per tile; empty = none
std::vector<FogSource> m_unitSources;              // by ascending slot
std::vector<FogSource> m_houseSources;             // by ascending slot
// Derived, never saved or hashed.
std::vector<std::vector<std::uint16_t>> m_viewers; // per group, dynamic only; empty = none
```

## 3. Group construction

`src/sim/src/fog.cpp:48-84` (`FogState::start`, clique detection, to be removed)

```cpp
m_handGroup.fill(kNone);
for (first...) { component = closure over shares[]; clique = every member's shares|self covers component;
    for (hand in component) m_handGroup[hand] = clique ? next : next++; ... }
m_mode = mode;
m_explored.assign(next, {});
m_viewers.assign(next, {});
m_unitSources.clear();
m_houseSources.clear();
```

`src/sim/src/world.cpp:849-871` (feeds `start` with mutual Ally pairs minus `fogShare`; `fogShare` is used by no data, only `tests/sim/fog_test.cpp:113`)

```cpp
void World::startFog(FogMode mode, std::span<const std::pair<std::uint8_t, std::uint8_t>> fogShare) {
    std::array<std::uint32_t, kMaxPlayers> shares{};
    ... if (other != hand && alliance(hand, other) == Ally && alliance(other, hand) == Ally) shares[hand] |= 1U << other;
    for (const auto& [a, b] : fogShare) { ... shares[a] &= ~(1U << b); shares[b] &= ~(1U << a); }
    m_fog.start(mode, shares);
    updateFog();
}
void World::updateFog() { m_fog.update(m_units, m_houses, m_unitDefinitions, m_houseTypes); }
```

`world.hpp:143-147` declares it ("Alliance changes after it do not regroup. State: saved and hashed.") and `fog()`; `world.hpp:1443` `FogState m_fog;`. Callers: `src/content/src/world_assembly.cpp:473` `world.startFog(fog);` (end of `buildWorld`, after `populateWorld`), `tests/sim/fog_test.cpp:80,103,114`, `tests/game/fog_texture_test.cpp:64`. `world.cpp:170` calls `m_fog.rebuildViewers(m_houseTypes)` after a load; `world.cpp:993` runs `updateFog()` (step 10a, after moves and deaths, before commands); `world.cpp:1041` asserts `viewersMatchSources` every `kOccupancyCheckInterval`.

## 4. Reveals applied per group

`fog.cpp:148-179` (`apply`: stamps the source's whole disc into its group's planes)

```cpp
std::vector<std::uint8_t>& explored = m_explored[source.group];
std::vector<std::uint16_t>& viewers = m_viewers[source.group];
if (explored.empty()) explored.assign((tiles + 7) / 8, 0);
if (dynamic && viewers.empty()) viewers.assign(tiles, 0);
... for (const Offset& offset : offsets) { ...
    if (dynamic) viewers[index] = add ? viewers[index] + 1 : viewers[index] - 1;
    if (add) explored[index >> 3U] |= (1U << (index & 7U)); }
```

`fog.cpp:107-116` (reads go through `m_handGroup[hand]`)

```cpp
bool FogState::isVisible(std::uint8_t hand, TilePos tile) const noexcept {
    if (m_mode == FogMode::Classic || hand >= kMaxPlayers) return isExplored(hand, tile);
    ...
    const std::vector<std::uint16_t>& plane = m_viewers[m_handGroup[hand]];
    return !plane.empty() && plane[tileIndex(tile)] > 0;
}
```

`isExplored` (`fog.cpp:95-105`) is the same with `m_explored[m_handGroup[hand]]`.

`fog.cpp:212-252` (`update`: source rows keyed `m_handGroup[unit.owner]` / `m_handGroup[house.owner]`; a house is a source only while an own unit is inside)

```cpp
return FogSource{id.slot, id.generation, tile.x, tile.y, m_handGroup[unit.owner], 0, radiusOf(...sight)};
...
return FogSource{id.slot, id.generation, house.x, house.y, m_handGroup[house.owner], house.type, radius};
```

`diff` (`fog.cpp:183-210`) subtracts rows gone or changed (`apply(..., false)`) and adds new ones; a row equal to `wanted` is kept untouched, so a still source never re-stamps.

`fog.cpp:254-292` `rebuildViewers` refills `m_viewers` from the rows via `apply(..., true)` (this also re-ORs explored); `viewersMatchSources` compares a rebuilt copy per group and requires `rebuilt.m_explored == m_explored` and that every viewed tile is explored.

## 5. Save, load, hash

`fog.cpp:296-348` (one `visit` for save, load, hash, schema)

```cpp
ar.marker("fog");
ar.value(self.m_mode);
auto groups = static_cast<std::uint32_t>(self.m_explored.size());
ar.count(groups, kMaxPlayers);
if constexpr (Ar::kLoading) { self.m_explored.assign(groups, {}); self.m_viewers.assign(groups, {}); }
for (auto& group : self.m_handGroup) { ar.value(group); ar.check(group < groups); }
for (auto& plane : self.m_explored) { ar.bytes(plane, kMaxTiles / 8);
    ar.check(plane.empty() || plane.size() == (tiles + 7) / 8); }
visitSources(ar, self.m_unitSources, groups);   // rows: slot, generation, x, y, group, houseType, radius;
visitSources(ar, self.m_houseSources, groups);  // check row.group < groupCount, slots ascending
```

`src/sim/src/world_save.cpp:443-451`: `self.m_fog = FogState(w, h)` on load, then `FogState::visit`, `houseTypesBelow` check. Alliances are saved earlier, `world_save.cpp:167-172`:

```cpp
auto& enemies = self.m_enemies[hand];   // std::array<uint32_t, kMaxPlayers>, bit = "hand sees other as Enemy"
ar.value(enemies);
ar.check((enemies & ~kAllHands) == 0 && ((enemies >> hand) & 1U) == 0);
```

Save version table: `tests/sim/world_save_test.cpp:362` `SaveVersion{81, 0x5A46'8F7B'0053'A5ECULL}, // FogState (ADR-0029 S1)`. The schema fingerprint changes with the layout, so a new entry is needed.

## 6. Alliance representation

`world.hpp:1414` `std::array<std::uint32_t, kMaxPlayers> m_enemies;` (row = hand, bit = other, set = Enemy; default `defaultEnemies()` at `world.cpp:96`). `world.cpp:830-847`:

```cpp
void World::setAlliance(hand, other, Alliance alliance) noexcept { // one direction; ignores hand==other / >= kMaxPlayers
    ... Enemy ? m_enemies[hand] |= bit : m_enemies[hand] &= ~bit; }
Alliance World::alliance(hand, other) const noexcept {
    if (hand >= kMaxPlayers || other >= kMaxPlayers) return Alliance::Ally;
    return ((m_enemies[hand] >> other) & 1U) != 0 ? Alliance::Enemy : Alliance::Ally; }
```

Mission loading: `src/content/src/mission_terrain.cpp:511-520` `addAlliance` (SET_ALLIANCE, one side, `Ally` iff param 1); `src/content/src/original_map.cpp:301-302` `for (alliance : map.alliances) world.setAlliance(alliance.hand, alliance.other, alliance.alliance);` `MissionAlliance` at `original_map.hpp:81-87`. Scenario files: `scenario_file.hpp:90` `allyOf` (one-sided, like SET_ALLIANCE), built at `scenario_build.cpp:168`.

## 7. Where the local fog is read (render, game, expect)

`src/game/src/fog_texture.cpp:9-31` (only uses `isVisible(hand, tile)` and `isExplored(hand, tile)`; builds vertices, `visibleTiles`, `exploredTiles`)

```cpp
if (fog.isVisible(hand, {x, y})) { levels[index] = 255; out.visibleTiles[index] = 1; out.exploredTiles[index] = 1; }
else if (fog.isExplored(hand, {x, y})) { levels[index] = render::kFogGreyLevel; out.exploredTiles[index] = 1; }
```

`src/game/src/game_session.cpp:139-150` (rebuilt when tick or hand changes; the whole map, every tick the tick moves)

```cpp
void GameSession::updateFog(std::uint8_t hand) {
    if (m_fogBuilt && m_fogTick == tick && m_fogHand == hand) return;
    buildFogVertices(m_world.fog(), hand, terrain.width, terrain.height, m_fog);
    m_terrainRenderer.setFog(terrain.vertexWidth(), terrain.vertexHeight(), m_fog.vertices);
```

Consumers of `m_fog.visibleTiles/exploredTiles`: `game_session.cpp:159,190,260-278` (ground decals, sprite filter, entrance fog code); `sound_director.cpp:447,477` (fog-gated sounds). Scenario expectations: `src/content/src/scenario_expect_table.cpp:967,971` `c.world.fog().isExplored/isVisible(c.entry.tile.forHand, c.tile)`. No AI or order code queries `FogState` (grep `fog()` in `src`: only the above); `combat_policy.hpp:26` and `build_query.hpp:20` only have comments ("always true until the fog ADR"). Result: the read API `isExplored(hand, tile)` / `isVisible(hand, tile)` stays as is; only its inside changes, so render and game need no change.

## 8. Tests that depend on groups

- `tests/content/mission_fog_alliance_test.cpp:21-81` (`[slow][kam-remake]`): builds every campaign `.map` dynamic, recomputes mutual-Ally cliques and `CHECK((groupOf(a) == groupOf(b)) == together)` at line 73, counts `sharedPairs`, `nonClique`. Must be rewritten: for each ordered pair assert sharing follows `alliance(X,Y)` (for example: a hand X with a source reveals a tile for Y iff `alliance(X,Y)==Ally`), or check the receiver mask equals the Ally matrix.
- `tests/sim/fog_test.cpp:93-118` "Fog groups are cliques of mutual alliances" (uses `groupOf`, `fogShare`): replace with directed sharing cases (one-way Ally shares one way, chain A->B->C does not reach C, enemy does not).
- `tests/sim/fog_test.cpp:140-155` save/load case reads `isVisible/isExplored(0, ...)`: keeps working; add a case with an allied pair.
- `tests/sim/fog_test.cpp:69-72` helper `ally()` sets both directions.
- `tests/game/fog_texture_test.cpp:64-69` uses `startFog(Dynamic)` and `fog()` reads; check only for `groupOf` use (grep found none).
- `tests/sim/world_save_test.cpp:362` save version list.
- Scenarios `tests/data/scenarios/fog_*.json` (5 files): none uses `allyOf` or groups, so none depends on groups. `tests/data/scenarios/README.md:80,373` say "grupa mgły ręki `forHand`"; reword. A new scenario fits for sharing (`allyOf` is one-sided, `forHand` picks the reader).
- Docs to fix: `docs/decisions/0029-fog-of-war.md:20,24-26,64-65,91-92` ("Fog groups", fixed at start, `[kam-remake]` test says no such alliances), `docs/architecture/game-map.md:33`, `docs/architecture/sim.md:84`, fog-of-war.md.

## 9. Design findings

**Model (recommended).** Per hand, two layers with different stickiness.
- `explored`: one bit plane per hand (kMaxPlayers planes, lazily allocated, 128 KB each at 1024x1024, max 1.5 MB). Written at reveal time: `apply(add)` ORs the disc into the owner X and into every Y in `receivers[X]`, where `receivers[X]` = bit mask of `alliance(X,Y)==Ally`, Y != X (`m_enemies` complement, no transitivity). Sticky, so a later break never removes what Y already got.
- `viewers` (dynamic only, derived, uint16 per tile): per owner hand only, counting only X's own sources. `isVisible(Y, t)` = `viewers[Y][t] > 0` OR any X in `receivers^-1[Y]` with `viewers[X][t] > 0`. Visible is not sticky, so a break takes effect at once without touching counters. Classic mode: visible = explored, unchanged.
- Rejected alternative: also stamping `viewers` into each receiver at reveal time. A break would then need to subtract X's sources from Y (a re-walk of the source table), and an alliance made mid-match would need the opposite. The read-time OR needs neither.

**Memory.** Same as today in the worst case (today 12 single-hand groups when no alliances: 12 x (2 MB viewers + 128 KB explored) = ~25 MB). Alliances now use no less (up to 12 hands each with planes), at most ~25 MB at 1024x1024; planes stay empty for hands with no sources. Could shrink `viewers` to uint8 later; not needed.

**Cost.** Reveal: bits per receiver, only when a source row changes (`diff` keeps still rows), so a unit step costs a disc x (1 + receivers) bit writes plus the existing viewers add/subtract. Read: `isVisible` does up to (1 + allies-of-Y) lookups. The fog texture builds the whole map every tick for the local hand: 1M tiles x ~1-4 lookups, fine; build the "feeders of Y" mask once per call (or add `FogState::visibleMask(hand)` helper if profiling asks). Hot loop in `buildFogVertices` calls `isVisible` per tile, so precompute the feeder list outside the loop in FogState (e.g. `m_feeders[hand]` mask refreshed by `update`).

**Determinism.** Receiver order is irrelevant (OR into bits; viewers per owner). `receivers` is derived from `m_enemies`, which is saved and hashed already, so pass it into `FogState::update` (parameter) instead of storing it in the fog save; a mid-match `setAlliance` then takes effect for reveals at the next step 10a. No floats, no hashed containers.

**Mid-match changes (not planned, only allowed).** A new alliance X->Y: still sources of X do not re-stamp, so Y would miss X's explored history; Remake's `SyncFOW` ORs X.explored into Y once. A one-line `FogState::shareExplored(from, to)` called from a future `setAlliance` hook covers it. A break needs nothing (explored sticky, visible recomputed). Decision for the owner/orchestrator: whether to include `shareExplored` now (small, but dead code until alliances change) or leave a note.

**Save format.** Changes: drop `m_handGroup` (12 bytes) and the group count; `m_explored` becomes a fixed `kMaxPlayers` planes (each `bytes`, empty allowed); the source row's `group` field becomes the owner `hand` (check `< kMaxPlayers`); `m_viewers` stays derived. `FogSource::group` rename to `hand`. Needs one new `SaveVersion{82, <new fingerprint>}` entry in `tests/sim/world_save_test.cpp`; old saves are rejected as with every bump so far (no migration). Hash covers explored and rows as before.

**API.** Remove `groupOf`, `groupCount`, the `shares` argument of `start` (becomes `start(mode)`), and `World::startFog`'s `fogShare` parameter (no data uses it). `isExplored/isVisible(hand, tile)` and `fog()` keep their signatures, so `src/game`, `src/render` and the scenario expectations stay untouched. Hand >= kMaxPlayers keeps "true".

**Slices (each <= ~300 production lines).**
1. `sim` model: per-hand planes and viewers, receivers mask param in `update`, `start(mode)`, read-time OR in `isVisible`, `viewersMatchSources` per hand, save layout and `FogSource::hand` (files: `fog.hpp`, `fog.cpp`, `world.hpp`, `world.cpp`; about 150-200 lines changed, mostly deletions of `start`). Plus the save version entry.
2. Tests: rewrite `fog_test.cpp` groups case into directed-sharing cases, a `fog_alliance_*.json` scenario (one-way Ally, chain without transitivity, enemy; with `forHand`), rewrite `mission_fog_alliance_test.cpp` (ordered-pair check against `alliance(X,Y)`), and extend the save/load case with an allied pair; adjust `tests/data/scenarios/README.md`.
3. Optional: `shareExplored(from, to)` hook and the docs (ADR-0029 "Fog groups", game-map.md, sim.md, fog-of-war.md, deviations if the owner wants it logged).

Not verified: whether `docs/design/fog-of-war.md` and ADR-0029 mention `seenHouses`/`seenTiles` that exist in code (the header shows no such fields: ADR lines 20-21 describe more than `FogState` has); no build or tests were run.
