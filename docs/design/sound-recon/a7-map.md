# A7m: combat events and sounds

Pinned to commit `1748e89` (main). Line numbers below are of that commit; the main working tree already carries A6
edits in `sound_director.cpp`, so re-read it before A7. Sources: ADR-0028 (`docs/decisions/0028-sound.md`), design
`docs/design/sound.md` (D), research `docs/research/kam-remake/sound.md` (R), and for undefined triggers a short read of
Remake (r16397 behaviour; checkout `D:\Projekty\kam_remake_ref`).

## 1. Spec for A7

**ADR-0028 slice row (:71).** "A7m, A7 | Combat events and sounds | `sim` events, `SoundDirector` | mapping, 250 | A5".
D:154: "A7 | Combat: projectile launch and hit, battle cry | `sim` events, `SoundDirector` | 250 | mapping, A5".

**D:12-15 (catalogue).** "melee hit and miss (uniform pick of 15 or 9 sounds), battle cry (1 in 20 strikes), archery
(draw, shoot, hit), unit death voice (gain 4), house destroyed". **D:20:** "Battle sounds start only on a fully
revealed tile (rule lives in `SoundDirector`)." **D:42:** "Unit death and battle cry are positional with gain 4; animals
have no death voice." Citizens have only `select` and `death`, borrowed warrior voices (table in
`assets_src/sound/voices.json`, A6). **D:80-81:** "Picks (melee variant, voice number, battle cry roll) are a stateless
hash of (tick, entity id, event kind)". **D:87-88:** "New events (... projectile launch and hit ...) carry the tile and
are appended to the variant in the slice that plays them, after a mapping slice that fixes the list." ADR:34: "New sim
events carry the tile and are added by the slice that plays them." Slot, 3/4, 1/2, 32-tile cut: already in A4/A5.

**R catalogue rows (R:73-77).**

| Event | Sound | Rule | Source |
|---|---|---|---|
| Melee strike | 15 hit or 9 miss sounds (Melee34-57), uniform pick | at unit position, on fight step | `KM_UnitActionFight.pas:52-60, 183` |
| Battle cry | `spBattleCry`, 1 in 20 per strike (sim RNG) | at unit position | `KM_UnitActionFight.pas:168, 175` |
| Archers | draw `sfxBowDraw` / `sfxCrossbowDraw` while aiming, launch `sfxBowShoot` / `sfxCrossbowShoot`, hit `sfxArrowHit`; rogue `sfxSlingerShoot`; stone `sfxRockThrow` | projectile start and target | `KM_Projectiles.pas:68-69, 274, 300` |
| Unit death | citizen or warrior `death` voice | attenuated, gain 4 | `KM_UnitTaskDie.pas:92-94` |
| House destroyed | `sfxHouseDestroy` | attenuated | `KM_Houses.pas:748` |

R:46: "warrior and citizen voices with a position (death, battle cry) get gain 4". R:47: battle sounds only when the
fighter's tile is fully revealed. There is exactly one house-destroy sound and no separate house-hit sound: the spec
has no "house hit/destroy variants". House struck by a melee warrior already plays a strike hit (A4); a projectile
striking a house plays only the arrow hit sound (below).

**Trigger details the spec left open, read in Remake (behaviour only).**
- `KM_UnitActionFight.pas:162-187` `MakeSound(IsHit)`: the 1-in-20 roll is drawn on every call, then fog gate
  (`CheckTileRevelation(unit tile) < 255` exits), then battle cry `PlayWarrior(type, spBattleCry, PositionF)`, then
  `case type`: Crossbowman `sfxCrossbowDraw`, Bowman `sfxBowDraw`, Rogue `sfxSlingerShoot`, else melee hit/miss.
- `:255-256`: for ranged units `MakeSound(False)` runs at step `AimSoundDelay` (our `RangedAim`, `aimSoundStep`), so the
  battle cry roll also happens for archers (1 in 20 per aim sound). `:304` melee: on the strike step.
- `KM_Projectiles.pas:68-69`: launch table `(BowShoot, CrossbowShoot, none, RockThrow)` and hit table `(ArrowHit,
  ArrowHit, ArrowHit, none)` over `(Arrow, Bolt, SlingRock, TowerRock)`. So a slinger's launch is silent (its sound is
  the aim sound) and a slung stone still plays `ArrowHit`.
- `:273-274`: launch sound at the shooter position, only if that tile is fully revealed (not gated by distance beyond the
  usual cut).
- `:283, 296-300`: `H_TICKS = 6`; the hit sound plays once, 6 ticks before the shot lands, at the target point, if that
  point is fully revealed, whether or not the shot will hit.
- `KM_UnitTaskDie.pas:80-96`: death voice at phase 1 (start of the die animation), only if the unit is not an animal and
  the tile is fully revealed; `PlayWarrior` for warriors, `PlayCitizen` otherwise.
- House destroy (`docs/research/kam-remake/combat-house-attack.md:158`): played when the build state is above
  `NoGlyph`, not silent, tile fully revealed.

**Effect ordinals** (TKMSoundEffectOriginal counted from `KM_ResSound.pas:12-68`, `sfxNone` = 0; checked against the
existing 28 TreeDown, 71 HouseDestroy and Melee 34-57): BowDraw 58, ArrowHit 59, CrossbowShoot 60, CrossbowDraw 61,
BowShoot 62, RockThrow 70, SlingerShoot 73. Gains: all 1 (the file has none for these); only voices get 4.

## 2. Code on main

**Event enum (`src/sim/include/kr/sim/world_event.hpp`).** Alternatives only appended:
```
:190  using WorldEvent = std::variant<UnitDied, UnitRemoved, GroupDied, MeleeStrike, RangedAim, HouseDamaged,
:191      HouseDestroyed, HouseStruck, TreeFelled, HouseUnstaffed, HouseExhausted,
:192      PlanPlaced, PlanRejected, PlanRemoved, WareOrderCompleted, UnitTrained,
:193      MarketTraded, GroupSplit, HandWon, HandLost>;
```
Existing structs: `UnitDied {unit, type, owner, killerHand, tile}` (:21-29; tile "the one its corpse holds"),
`MeleeStrike {attacker, hit, tile}` (:48), `RangedAim {unit, type}` (:56, ids only, no tile),
`HouseStruck {attacker, house, tile}` (:83), `HouseDestroyed {house, type, owner, byHand, tiles}` (:73).

**Raise sites.**
```
combat_fight.cpp:251  const bool hit = damage >= draw(combat, melee.hitRoll);
:252  m_events.emplace_back(MeleeStrike{.attacker = id, .hit = hit, .tile = unit.next});
:275  if (step == rules->aimSoundStep) {
:276      m_events.emplace_back(RangedAim{.unit = id, .type = unit.type});
:278  if (step == rules->firingStep) {
:280      static_cast<void>(fireProjectile(id, fight.opponent, rules->projectile));
house_attack.cpp:194-195 / 208-209  RangedAim at phase 1 (aimSoundStep == 0) or phase 3 (slinger split)
house_attack.cpp:215  static_cast<void>(fireProjectile(id, order.targetHouse, rules->projectile));
unit_death.cpp:34     m_events.emplace_back(UnitDied{ .unit = id, .type = unit->type, .owner = unit->owner,
:35                        .killerHand = hand, .tile = unit->next});    // World::kill, then startDying (:59, same tick)
world_houses.cpp:332  UnitDied{... .killerHand = kNoHand ...}; removeUnit   // evicted worker with no place: no death animation
world_houses.cpp:572  m_events.emplace_back(HouseDestroyed{ .house = id, .type = destroyed.type, ...
```
`kNoHand = 255` (`command.hpp:272`). `World::tick()` does `++m_tick; m_events.clear();` (`world.cpp:935-937`), so an event's
tick is `world.tickCount()` right after `tick()`.

**Projectile (`projectile.cpp`).** `fireProjectile` (:172-236, both unit and house overloads, house at :238) returns an
id or `{}` when it cannot fly; it builds `Projectile{type, shooter, shooterHand, from, target (landing), speed, fireTick =
m_tick, ...}` and `startFlight` sets `flightTicks`. Landing:
```
:297  // Phase 7 ...: a shot lands in tick fireTick + flightTicks - 1 ...
:300  void World::updateProjectiles() {
:301      m_projectiles.forEachAlive([this](EntityId<Projectile> id, const Projectile& projectile) {
:302          if (std::uint64_t{projectile.fireTick} + projectile.flightTicks <= std::uint64_t{m_tick} + 1) {
:303              landProjectile(id, projectile);
:304              m_projectiles.kill(id);
```
`data::ProjectileKind { Arrow, Bolt, SlingRock }` (`combat_rules.hpp:42`; no TowerRock, so `RockThrow` has no source
today). `RangedUnitRules` has `firingStep`, `aimSoundStep`, `projectile` (`combat_rules.hpp:50-51`; defaults bowman and
crossbowman `aimSoundStep 0`, rogue `aimSoundStep 2, firingStep 15`, combat.md:513). No sim code draws a battle-cry roll
(grep "battle" in `src/sim` finds nothing), so no sim RNG is consumed for it.

**Frame events (`src/game/src/game_session.cpp`).**
```
:47   m_frameEvents.clear();
:48   for (int i = 0; i < steps.ticks && !m_outcomeHeld; ++i) {
:49       heightChanged = simulateTick(beforeTick, afterTick) || heightChanged;
:77   const std::span<const sim::WorldEvent> events = m_world.lastEvents();
:78   m_frameEvents.insert(m_frameEvents.end(), events.begin(), events.end());
```
`game_session.hpp:127` `frameEvents()`; `match_screen.cpp:266-269`: `m_sound->onFrame(m_session.world().tickCount(),
m_session.frameEvents(), world, localHand, camera.centreX, camera.centreY)`.

**SoundDirector (`src/game/src/sound_director.cpp`, 101 lines at the pin).** Effect handles in
`std::array<std::optional<audio::SoundId>, 73> m_effects` (`sound_director.hpp:39`; index = ordinal, so ordinal 73
SlingerShoot needs size 74). Constants and loader (:14-47): `kTreeDown = 28`, `kHouseDestroy = 71`, `kMeleeHit`,
`kMeleeMiss`, ctor `load(ordinal)` per effect. Pick (:49-52):
```
return mix(mix(tick) ^ mix(entity * 0x9e3779b9U + kind)) % count;
```
`enum EventKind { KindStrike = 1, KindHouseStruck = 2 }` (:20). Dispatch (:70-99):
```
for (event : events) std::visit([&](const auto& e){ using Event = std::decay_t<decltype(e)>;
  if constexpr (is_same_v<Event, sim::MeleeStrike>) { if (sim::fullyRevealed(world, localHand, e.tile))
        playStrike(e.hit, tick, e.attacker.slot, e.tile); }
  else if HouseStruck { if fullyRevealed(...) playStrike(true, tick, e.attacker.slot + KindHouseStruck, e.tile); }
  else if HouseDestroyed { play(kHouseDestroy, centre of e.tiles) }     // no fog check, no tile-state check
  else if TreeFelled { play(kTreeDown, e.tile + 0.5) } }, event);
```
`play(ordinal, x, y)` calls `m_audio.playSoundAt(*m_effects[ordinal], x, y)` (:54-58); no gain argument yet (gain 4
needs A6's voice path or a gain parameter, see Attention). `sim::fullyRevealed` (`combat_policy.hpp:28`) is "always true
until the fog ADR".

## 3. Design findings

**Present events cover:** melee strike, house struck, house destroyed, and the aim sound (`RangedAim`, no tile, carries
`unit` id and `type`: director looks up the unit's position, skip a dead or removed handle, or the sim adds the tile).
`UnitDied` carries type, owner, tile: enough for the death voice, no sim change.

**Missing (sim change, appended to the variant):**
1. `ProjectileFired { data::ProjectileKind type; TilePos from; TilePos target; }` raised in both `fireProjectile`
   overloads on success (just before `m_projectiles.create`). `from` = rounded shooter tile (`PositionF` rounded),
   `target` = rounded landing. Launch sound at `from` (Arrow 62, Bolt 60, SlingRock none). It needs no entity id (the
   shot has none that sounds care about), but a stable pick is not needed either: launch sounds have one variant.
2. `ProjectileNear { data::ProjectileKind type; TilePos target; }` raised in `updateProjectiles` when
   `m_tick + 6 == fireTick + flightTicks - 1` (six ticks before the landing tick, Remake `H_TICKS = 6`), for every kind
   (ArrowHit 59, also for slung stones). A shot with `flightTicks <= 6` never reaches that tick after firing, same as
   Remake (it skips flights up to 6 steps). Alternative without a second event: `ProjectileFired` also carries
   `flightTicks` and the director keeps a small pending list; more game code and state, so the sim event is cheaper.
3. Optional `tile` on `RangedAim` (`TilePos tile`, the shooter's) to drop the unit lookup; the lookup is 6 lines and
   handles a dead shooter, so keep `RangedAim` as is. Draw sounds: Bowman 58, Crossbowman 61, Rogue 73 by `e.type`.

Battle cry and death need no new event: cry rolls on `MeleeStrike` (and on `RangedAim` for archers, as in Remake);
death on `UnitDied` with `killerHand != kNoHand` (the kNoHand event at `world_houses.cpp:332` has no animation) and
`!isAnimal` (UnitDied is emitted for animals too; test the type). `UnitDied` fires at kill; Remake plays at the start of
the die animation, equal except a unit killed mid-exchange (a few ticks later there): ignore.

**Replay-stable variant pick: yes, cheaply, without a sim change.** `GameSession::simulateTick` already holds the tick:
keep a parallel `std::vector<std::uint32_t> m_frameEventTicks` filled at :78 with `m_world.tickCount()` per appended
event (about 8 lines in `game_session.{hpp,cpp}`), cleared with `m_frameEvents`; `onFrame` takes it as a second span and
`pick` uses the event's own tick instead of the frame-end tick. That makes picks independent of how ticks are grouped
into frames. A `tick` field on every event is rejected: it touches ~20 structs and every `operator==`, and events are
"output, not state" (`world_event.hpp:17`). Caveat: replays and saves already give identical per-tick events, so this
is sufficient. Existing A4 picks (`MeleeStrike`, `HouseStruck`) should switch to it in A7 and `pick`'s doc line
(`sound_director.hpp:23`, "tick after the frame") changes.

**Battle cry roll.** `pick(tick, e.attacker.slot, KindBattleCry, 20) == 0`; add `KindBattleCry`, `KindHouseStruck`
exists. Roll before and independent of the fog check as in Remake (matters only for matching the 1/20 rate, not for
replays, because our picks are stateless). Cry plays the attacker's warrior `battle` speech at gain 4, through A6's voice
path; with `Audio` positional, not non-attenuated.

**House destroyed.** Add the fog check Remake has (`fullyRevealed` at the centre) and skip a destroyed plan or site
(a site below the `NoGlyph` state): `HouseDestroyed` has no build state, so either add `bool built` to the event or
accept the sound for sites. Recommend `built` only if the owner notices; default: leave as A4.

**Line estimate.** sim: two structs and two emits (~35) plus a scenario-expectation test or event test (~40); game:
event ticks span (~20), director archery and death and cry handlers with loader and ordinals (~90), switch A4 picks to
event ticks (~10), tests for pick stability and the 6-tick rule (~50). About 250 production plus tests, matching the
ADR row. Keep it as one slice if A6's voice API is merged; otherwise split cry/death into a follow-up.

## Attention

- `m_effects` is `std::array<..., 73>` indexed by ordinal; SlingerShoot is 73, so the array must grow to at least 74.
- Gain 4 for death and cry: `SoundDirector::play` and `audio::playSoundAt` take no gain at the pin; A6 is adding speech
  playback, so A7 must read A6's final API (not in this commit). Unverified: whether `audio` positional play accepts a gain.
- The sim has no `TowerRock` projectile kind, so `sfxRockThrow` (70) and tower shots are out of A7 scope.
- Hit sound for a landing shot is a prediction (fires whether or not the shot hits, as in Remake), not tied to
  `landProjectile`'s outcome.
- `fullyRevealed` is always true until the fog ADR, so the fog gates in A7 are plumbing only.
