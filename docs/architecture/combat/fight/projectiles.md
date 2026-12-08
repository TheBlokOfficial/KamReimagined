# Projectiles

Part of the [combat architecture](../README.md). Code: `projectile.cpp`, `projectile.hpp`; the shooter's side is in
[ranged.md](ranged.md) and [house-attack](../groups/house-attack.md). Design and ids (`E8`, `E9`, `P §4`): [combat.md](../../../design/combat.md),
[combat-projectiles.md](../../../research/kam-remake/combat-projectiles.md), [ADR-0011](../../../decisions/0011-combat.md)
pkt 7, 8, 16. Numbers: `assets_src/units/combat.json` `projectiles`, `ranged` (data layout in
[data-files.md](../data-files.md)).

## State

`Projectile` is a pool entry (`World::m_projectiles`, up to `kMaxProjectiles`), saved and hashed. Positions are
`Fixed` tiles. It holds the type (`Arrow`, `Bolt`, `SlingRock`), the shooter id (may be gone at landing), the shooter's
hand, `from` (the shooter's position at the shot), `target` (the landing point), `speed`, `fireTick`, `flightTicks`,
`length`, the two screen points and `arc`. Elapsed flight is `tick - fireTick`, never stored, so a shot changes no state
until it lands. `arc` only shapes the drawing, but it is drawn from the shot's stream, so it is state.
`ProjectileSnapshot` is the presentation copy (not state); drawing is D7.

## Aiming a unit (`fireProjectile(unit, unit, type)`)

1. Own RNG stream keyed by the pool slot the shot will take and the tick, never the shooter's, so a shot draws from no
   unit's stream. The landing uses salt 1 on the same key, so a shot that lands in its firing tick does not replay the
   aim's draws.
2. `P` = target minus shooter. `V` = the target's step per tick when it is stepping in a `WalkAction` or `StormAction`
   (diagonal components times `predictDiagonal100`), else zero. A target stepping in any other action is not led.
3. Speed = type speed plus a symmetric jitter (first draw). Flight time `t` solves the intercept quadratic: the smaller
   positive root, zero when both are negative or the discriminant is negative or `A = 0`. `t = 0` fires nothing and
   returns an empty id (only the speed draw is spent).
4. Aim point = `P + V t` plus an independent jitter on each axis of `jitter + |V| * predictJitter`. Its distance is
   clamped to the ranged minimum and maximum (4 to 10.99 tiles, `ranged.minRange100`, `maxRange100`) along the line from
   the shooter; a point on the shooter itself takes the shooter's facing.
5. Arc is drawn always, from the clamped distance, before the ally rule.
6. Ally rule: when the tile the landing point rounds to (inside the map) holds a unit of an ally (own units included),
   the landing point becomes the target's current position, with no lead, no jitter and no clamp.
7. Flight: screen start (shooter position with terrain height taken off `y`, plus the per-direction start offset) and
   end (target clamped into the map, plus 0.5 on both axes); `flightTicks = max(ceil(length / speed), 1)`. The landing
   point itself is not clamped.
8. Events out: `ProjectileFired`, `HandAttacked` (kind Troops or Citizens by the target), `UnitAttacked`.

A shot is refused (empty id) for a missing shooter or target, a shooter with no hand (an animal), or a full pool.
`|P|` must stay under 181 tiles (the intercept arithmetic is Q16.16); an assert guards it.

## Aiming a house (`fireProjectile(unit, house, type)`)

Draw order: speed, a random cell of the house plan (row by row, then column), jitter on each axis (`houseJitter`), arc.
The landing point is not clamped to the range, the distance is clamped for the arc only. No `HandAttacked` or
`UnitAttacked` event (the house side reports through `HouseDamaged`).

## Flight and landing (`updateProjectiles`, `landProjectile`)

`updateProjectiles` runs after the units, houses and schools of the tick (so a shot fired this tick can already land),
in slot order. A shot lands in tick `fireTick + flightTicks - 1`; the comparison is `<=`, so a shot fired outside
`tick()` lands in the next tick instead of never. `ProjectileNear` is emitted once, `hitSoundLead` ticks before the
landing tick. The slot is freed after the landing. Nothing collides in flight; only the landing point counts, and
the shooter's death changes nothing (`from`, hand and type are in the shot).

At landing:

1. **Candidate.** The nearest unit within `maxHitRadius100` of the point on the 4x4 tiles around it (scan by `y`, then
   `x`; the first scanned wins a tie), of any owner, an animal or a corpse included.
2. **Proximity roll.** A candidate passes with probability `1 - min(distance, 1)`; otherwise the shot vanishes, the house
   behind included.
3. **Validity.** The candidate counts only if it is not an animal or dying (`projectileCannotHit`), is visible (not
   inside a house) and is within the maximum range of `from`. An invalid candidate lets the shot fall through to the
   house on the point's tile.
4. **Damage roll.** Friendly fire (`projectiles.friendlyFire`, set to true) or an enemy of the shooter's hand
   qualifies. `damage = roundHalfEven(attack * 10000 / max(defence * 10000 + shield, 10000))`, where `attack` is the
   `unit.dat` attack of the ranged type that fires this projectile kind, `defence` the victim's, and `shield` the
   per-kind bonus for the unit types in `projectiles.shield.types`. `damage >= below(101)` takes 1 HP through `hit` (see
   [hit-points-and-death.md](../life/hit-points-and-death.md)). A valid candidate ends the shot whether or not the roll
   passed, so a missed roll never damages a house.
5. **House.** With no valid candidate, the house on the rounded point takes 1 damage through `damageHouse`
   ([lifecycle.md](../../economy/houses/lifecycle.md)) when it is an enemy's or friendly fire is on.

## Friendly fire as built

The data sets `friendlyFire` true: a landing shot hurts any valid unit and any house, own and allied ones too, with the
same damage roll against the victim's defence. What keeps it rare is the aim, not a test: the ally rule (step 6) aims at
the target's exact position when the jittered point would fall on an ally, and the jitter (0.26 to 0.29 tile for a
standing target) rarely reaches a neighbour a tile away. Shots at a moving target spread wider and are the main
source. `hit` reports the shooter's hand as `killerHand`, so a friendly kill counts in `unitsKilled`. The strengthened
variant of [friendly-fire.md](../../../design/friendly-fire.md) (a victim drawn among nearby units, no ally rule) is a
proposal and is not built; whether it is adopted is the owner's open question.

## Invariants

A pool slot's stream depends on slot and tick only, so the result does not depend on who fired first. `from`,
`target`, `speed`, `arc`, `flightTicks` and the screen points are fixed at the shot and never change. No `float` or
`double` in the state or the aim.

## Deviations from Remake

None numbered. Arithmetic is `Fixed` Q16.16, not `Single`: the distributions match, the draw sequence and the
occasional one-tick difference at `length / speed` near an integer do not (the design pins the formula, not the bits).
Landing sees animals and corpses as candidates exactly as r16397 does (the former deviation #23 is withdrawn,
[deviations.md](../../../design/deviations.md)); same for the diagonal lead 0.70 (#21 withdrawn).

## Gaps

- Proposed, not built: the strengthened friendly-fire variant (above); an elliptical spread.
- The tower rock of the watchtower (instant death, no range check) is not built; `ProjectileKind` has no such kind.
- The dying-unit rule of the hit test, whether a unit in `Dying` still stands on `unitAt` at the landing tick, follows
  the code (`projectileCannotHit` rejects it after it is chosen); the research left it unverified for r16397.

## Tests

`projectile_test`: landing in the jitter square or at the minimum range; house landing within the house jitter; terrain
height lift on the screen points; an animal beside the house never takes the shot; save and load of shots in flight and
of the landing tick; determinism (same seed and shots, same hash every tick, also when shots hit a unit).
`combat_rules_test` covers the parser's `friendlyFire` type check. Not covered: the intercept with a moving target,
the damage roll's distribution, the ally rule, the proximity roll, `ProjectileNear` timing, scenario-level shots
(`archers_*` scenarios exercise the shooter side).
