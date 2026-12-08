# Match assembly

Part of the [content architecture](../README.md). Code: `match_request.hpp`, `match_assembly.hpp/.cpp`,
`controller_set.hpp/.cpp`, `command_loop.hpp/.cpp`. The rule tables and `buildWorld` it calls are in
[world-assembly.md](world-assembly.md). The menu that fills a `MatchRequest` is D7 (menu and UI screens).

## State

- `MatchRequest`: plain data with no simulation types. `mapPath` (empty = generated world), generated edges and terrain
  seed, the match `seed` (required; the menu leaves 0 and the shell fills it), optional `hand`, optional flag `color`,
  `fightMode`, `dynamicFog`. Defaults for a plain start are `kDefaultGeneratedEdge` and `kDefaultGeneratedSeed`.
- `MatchSetup` (inside `AssembleResult`): the `World`, `SavedTerrainLook`, per-hand colours, `localHand`, `mapName`,
  `mapPath`, `MissionMode` (Build or Fight), the AI setups still to turn into controllers, and `notes`, the lines the
  caller prints to stderr.
- `ControllerSet`: a `shared_ptr` to the vector of `ai::Assignment` (hand plus controller), shared by the command
  source that runs them and the save code that stores them.

## Mechanisms

**`assembleMatch(request, sim, importData)`**
1. No `mapPath`: `sim::generateTerrain({w, h, seed})` wrapped in an `OriginalMap` with no mission, `player_colors.json`
   colours and the request's fight flag (see [generator.md](../terrain/generator.md)).
2. With a `mapPath`: `loadMapFile` with the mission rules. A failure returns `cannot load map '<path>': <reason>`. When
   only the mission failed (`missionNote` set), the terrain still loads, the colours are the defaults and a note says
   the map starts without its mission.
3. Fight mode is one flag: the request's, or any `SET_TACTIC` in the `.dat`. The same flag drives default goals, the
   chart period and `MissionMode`, so they cannot disagree.
4. Default goals are enabled only for a map whose `.txt` says playable as single player, not special, not coop
   (Remake's `CanAddDefaultGoals`); mode is Fight or Build by the flag.
5. A requested hand that the mission gave to the AI is made human (its AI setup is dropped, a note says so). Only the
   local hand is human ([ADR-0030](../../../decisions/0030-enemy-ai.md)).
6. `buildWorld` with `Dynamic` or `Classic` fog, then `chooseLocalHand`, then the requested flag colour is written to
   the colour array. The colour is presentation only and never reaches the world.

**`chooseLocalHand(world, requested, notes)`**: the requested hand if a human controls it, else the first human hand,
else 0; a refused request adds a note.

**Controllers** (`controller_set`)
- `makeControllers(setups, tactics)`: a `ClassicController` per hand with a setup, in hand order.
- `controllerSource(set)`: a `CommandSource` that, per tick and per controller in vector order, builds a `PlayerView` and
  a sink that calls `world.enqueue(hand, command)`. It is the adapter between this module, which holds the `World`, and
  `ai`, which must not see it. An empty set gives an empty source. Copies of the source share the controllers.
- `saveControllers` / `restoreControllers`: assignment (hand, kind, setup version, setup) and state (kind, version,
  bytes) per controller. Restore fails (nullopt, so the save does not load) for an unknown kind or setup, a repeated
  hand, a hand index past `kMaxPlayers`, or a hand the loaded world does not give to the AI. Only an unknown state
  kind or version starts that controller fresh.

**Command loop** (`command_loop`): one loop for the game session, scenario runs and log replay.
`runCommandTick` runs `preTick` (scripted orders, player), appends the tick's entry to the log, `World::tick()`,
`observe` (evaluator, replay hash), then `controllers`. `startCommandLoop` runs the controllers once before the first
tick of a new run, never after a load. `enqueueLoggedCommands` feeds a replay from a log and moves a cursor; it skips
entries of earlier ticks and returns false when an entry does not decode.

## Invariants

- The same request and seed give the same world; assembly reads no clock.
- Controllers queue after the tick, so a command queued after tick N-1 sits in the log entry of tick N, and the pending
  queue held by the world save carries it across a save. Running the controllers again after a load would queue
  commands twice.
- The local hand is never AI in `world`; AI hands are exactly the `aiSetups` handed back.
- A map the loader rejects never yields a half-built match; an unusable mission alone only costs the mission.

## Deviations from Remake

- Generated worlds have no Remake counterpart ([deviations.md](../../../design/deviations.md) #49).
- Default goals and fight-mode detection follow Remake's `CanAddDefaultGoals` and `SET_TACTIC` rule; not a deviation.
- Requesting a hand that the mission gives to the AI makes it human with a note; whether Remake refuses is not checked
  here.

## Gaps

- Generated matches have no mission, goals, houses or units; a full generator is proposed, not built (see
  [generator.md](../terrain/generator.md)).
- `MatchSetup::notes` carries mission import counts as strings; no structured form.
- The `.dat` and `.txt` of the map are read a second time here (the loader reads them too).
- `match_assembly.hpp` cites ADR-0010 point 5 for `chooseLocalHand`; that point does not describe it (documentation
  fix owed in the header).
- Net play and replay assembly: `MatchRequest` has no player list, so only one local human hand exists.

## Tests

`tests/content/match_assembly_test.cpp`: same request and seed give the same world; a mission request equals the
mission loader's world; campaign computer hands are Ai with setups and their idle groups walk to defence positions;
unreadable map path error; goals in file order; events file reaches the world and fires in tick 10; bad events files
fail the load. `controller_save_test.cpp`: a resumed run's controllers equal an uninterrupted run's; a restore that
changes who plays fails. `mission_determinism_test.cpp` drives `runCommandTick`. No dedicated test for
`chooseLocalHand`, `enqueueLoggedCommands` or the generated-world branch beyond the first case.
