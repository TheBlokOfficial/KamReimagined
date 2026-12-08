# Push, exchange, dodge, avoid, side step

Part of the movement architecture (see `docs/architecture/movement/`). Code: `unit_interaction.cpp` (`tryPush`,
`tryExchange`, `checkPushed`, `tryDodge`, `tryAvoid`, `trySideStep`, `sideStep`, `changeStepTo`, `routeThrough`,
`updateExchange`, `beginExchange`, `getOutOfTheWay`, `walkAside`, `siteExitTile`, `pushOffDugTile`). The rows
before and after, and the wait counts, are in [obstacles-and-waiting.md](obstacles-and-waiting.md). Thresholds are in
`assets_src/units/movement.json` (`interaction`, `outOfTheWay`; [data-files.md](../data-files.md)).

## Rules by row

- **2 push (`tryPush`).** At the push threshold an idle blocker is sent aside and the walker waits as `Pushing`.
  Pushable is a non-locked `StayAction` of a person that is not stepping (`isPushable`); animals never are. An
  enemy that sees the walker is not pushed (`enemyBlocksPush`: `isEnemy` and `checkForEnemy` on the blocker, see
  [enemy-and-policy.md](../../combat/detection/enemy-and-policy.md)), so the fight may replace the blocker's action.
  With nowhere to send the blocker (`getOutOfTheWay` returns its own tile) the walker still waits as `Pushing`,
  uncounted, and the blocker stands, unjammed. On a site's `Fenced` tile the blocker uses `siteExitTile` instead.
- **1 and 4, the pusher and the pushed.** `checkPushing` waits while the pushed unit's status is `Pushed`; if anyone
  else stands there the count restarts at 0 as `Trying`. A pushed walker (`checkPushed`) only waits and counts; at the
  `pushed` threshold it picks another tile with no pusher, starts a new pushed walk, or, with no tile, ends its walk.
- **3 exchange (`tryExchange`).** Two walkers meeting head-on agree to swap tiles; both get `kDoExchange`. Needs the
  `exchange` threshold, no `kDestBlocked`, an opponent that has a walk, is not already exchanging, is not stepping, is
  no animal, whose tile is passable for the opponent's type, and a non-fighting opponent (`fightBlocksExchange`). If
  the opponent is not heading for the walker's tile it must be `Waiting`, and `routeThrough` puts the walker's tile
  into the opponent's route (forced exchange). `updateExchange` then starts both steps in the next tick; the lower
  slot starts both, so the flag comes in tick t and the swap in t+1. Both wait uncounted, and while a step along the
  other diagonal crosses the vertex. `beginExchange` swaps the two tiles in occupancy at once.
- **5 dodge (`tryDodge`).** At the dodge threshold (first at `after`, then every `every`), a walking unit standing
  on its node on a tile 45 degrees to the left or right of the step, and about to step onto the walker's tile, swaps
  with it: `changeStepTo` sends the walker to that tile, both get `kDoExchange`. Left is tried before right.
- **6 avoid (`tryAvoid`).** At the walker's own count (`avoid` threshold) it plans a route from its tile avoiding busy
  units' tiles (`planRoute` in avoid mode, [astar.md](../pathfinding/astar.md)) when the blocker is busy
  (`Unit::isBusy`: a locked stay or fight, or a storm run) or the goal is already blocked. A busy blocker on the goal
  tile, or a new route still starting on a busy unit's tile, sets `kDestBlocked` instead. A new route replaces the
  walk with the interaction state reset; the goal and a pending new goal stay.
- **7 side step (`trySideStep`, `sideStep`).** At the `sideStep` threshold, not during an agreed exchange and not when
  the blocker stands on the walk's goal. Candidates are free, unlocked, passable tiles next to the walker and
  orthogonally next to the blocker, in a fixed order (`kAsideOrder`); the preferred ones are next to the node after
  the blocked one, so the route skips the blocked node. Within 2 route nodes of the last side step
  (`lastSideStep`) only the preferred ones count. The pick is a draw from the `UnitMove` stream.
- **`changeStepTo`.** Rewrites the route head so the walker steps to the chosen tile, shortcuts when the node after
  next is one step from it, else adds a node; it faces the tile at once and returns false when the route has no
  room. When it skips a node it lowers `lastSideStep` by one to keep distances as in Remake.

## `getOutOfTheWay`

Scores the 8 neighbours in `kAsideOrder` (first wins a tie) for the pushed unit: skips outside, locked,
impassable for its type, and diagonal-forbidden tiles. Weight is integer: free tile, plus pushable occupant (or the
pusher's own tile when the pusher was not itself pushed), minus jam times `jamAt(tile)`, plus a random term, all from
`outOfTheWay` in data. If the pusher itself was pushed and its tile wins, `badExchangeJam` is added to the pushed
unit's tile before the walk's own push jam. `walkAside` builds the one-step `Pushed` walk with distance 0 and adds
the per-push jam to both tiles ([jam-meter.md](jam-meter.md)).

`siteExitTile` (candidate score from fixed constants, draw from the `Work` stream) serves a builder's dig: the dig
never waits for a bystander. `pushOffDugTile` pushes an idle unit off a tile being dug.

## Invariants

- Both partners of an exchange are updated in one phase: animals never exchange, and the lower slot starts both steps.
- `kDoExchange` is cleared by `stepTaken` and by `updateExchange` when the partner no longer agrees.
- Route growth is bounded by `WalkAction::kMaxRouteLength`; a rewrite that would exceed it fails and the row passes.

## Deviations from Remake

None numbered. In the code: weights are integers scaled by 1000; a diagonal dodge checks no vertex when agreed and
`updateExchange` waits for it (as in Remake); Remake keeps the node twice in `ChangeStepTo` and stands one invisible tick, this code
does not.

## Gaps

- `fightBlocksExchange` (the fighter-does-not-swap rule) cannot fire today: a `FightAction` is no walk, so
  `tryExchange` passes on the opponent's missing walk before asking. The rule is kept for a fight that walks.
- Workers are not kept out of enemy tower range when pushed: no tower shoots yet.

## Tests

`interaction_test.cpp`: "A walker forces an exchange with a Waiting blocker", "An idle blocker is never exchanged
with", "Walkers meeting head-on exchange in the tick after agreeing", "A group order waits for an agreed exchange",
"A walker pushes an idle blocker at wait count 1", "A pushed unit picks another tile at wait count 10",
"getOutOfTheWay prefers a free tile to a held one", "A blocked walker dodges with a walker beside its step at count
5", "A dodge fires at the next firing count after a neighbour wants the tile", "A walker routes around a busy
blocker at wait count 10", "A walker that avoiding cannot help is destBlocked and Waiting without limit", "Avoid
fires again at wait counts 60 and 110", "A blocked walker side-steps around an idle blocker at count 10", "A side
step waits for the next firing count when no tile is free", "A walker does not side-step around a blocker on its
goal", "A side-stepping walker rejoins its route and reaches the goal", "A side step that skips a node leaves the
next one a random tile", "A side-step jog is undone when the blocker leaves", "A side step followed by a new goal
survives a save and load", "Avoiding and obstacle re-routing are deterministic".
`push_test.cpp`: "A pusher waits as Pushing, then takes the vacated tile", "A new idle blocker is pushed in the tick
its pusher notices the change", "A push with nowhere to send the blocker leaves it standing", "An animal is not
pushed and leaves no jam", "getOutOfTheWay skips locked, impassable and diagonal-blocked tiles", "getOutOfTheWay
reports a bad exchange only for a pusher that was pushed", "Pushes are deterministic and survive a save and load".
`combat_detect_test.cpp`: "A walker does not push an enemy warrior that sees it".
