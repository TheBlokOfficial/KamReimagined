# Match assembly

Part of the [content architecture](../README.md). Code: `match_request.hpp`, `match_assembly.hpp/.cpp`,
`controller_set.hpp/.cpp`, `command_loop.hpp/.cpp`. The rule tables and `buildWorld` it calls are in
[world-assembly.md](world-assembly.md). The menu that fills a `MatchRequest` is D7 (menu and UI screens).

## State

- `MatchRequest`: plain data with no simulation types. `mapPath` (empty = generated world), generated edges and terrain
  seed, the match `seed` (required; the menu leaves 0 and the shell fills it), optional `hand`, optional flag `color`,
  `fightMode`, `dynamicFog`, and `slots`, the lobby rows (`MatchSlot`: `SlotKind` Human / Open / Closed, `location`,
  `team` 0 = none). Empty `slots` = a mission, single map or campaign start. Defaults for a plain start are
  `kDefaultGeneratedEdge` and `kDefaultGeneratedSeed`.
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
4. Without slots, default goals are enabled only for a map whose `.txt` says playable as single player, not special,
   not coop (Remake's single-player `CanAddDefaultGoals`); mode is Fight or Build by the flag.
5. Without slots, a requested hand that the mission gave to the AI is made human (its AI setup is dropped, a note says
   so). Only the local hand is human ([ADR-0030](../../../decisions/0030-enemy-ai.md)).
6. `buildWorld` with `Dynamic` or `Classic` fog, then `chooseLocalHand`, then the requested flag colour is written to
   the colour array. The colour is presentation only and never reaches the world.

**Lobby start** (non-empty `slots`, Remake's `TKMGame.Start` and `MultiplayerRig`), in this order:
1. Before the load, the `.dat`'s `SET_MAX_PLAYER` and `readMapLocations` check the slots: a location off the map, one a
   human cannot take, a location in two slots, no Human slot or no `mapPath` is an error result
   (`cannot start map ...`). Enabled hands: each Human slot's location plus every computer-only location (AI-capable,
   not human-capable: a fixed AI). Open, Closed and slot-less locations are disabled.
2. `loadMapFile` with `MissionTerrainRules::enabledHands`: `SET_CURR_PLAYER` of a disabled hand makes no player current,
   so its block lays nothing but animals; `SET_ALLIANCE`, `ADD_GOAL`, `ADD_LOST_GOAL` naming a disabled hand are dropped.
3. `SET_USER_PLAYER` / `SET_AI_PLAYER` / `SET_ADVANCED_AI_PLAYER` are capabilities: every AI setup is dropped except
   the fixed AIs', which stay `HandController::Ai`.
4. Unless the `.txt` says `BlockTeamSelection` (or `SetCoop`, which implies it), the slot teams are appended to
   `map.alliances` for every ordered pair of Human slots: Ally for the same team other than 0, else Enemy. They
   overwrite the script's value between slot hands only; pairs with a fixed AI keep the script's.
5. Default goals for every map neither special nor coop (no `PlayableAsSP` needed; a missing `.txt` counts as neither),
   Fight on a `SET_TACTIC` map, else Build. They are added on top of the map's own goals, which are not reconciled with
   the teams. `buildWorld` lays alliances, then goals, then fog, so allies get no Victory goal on each other.
6. Local hand: `hand` when it is a Human slot, else the first Human slot (a note when `hand` was refused).

The multiplayer maps that ship are listed in `assets_src/maps_mp.json` and copied by `kr_copy_mp_maps`
(`cmake/KrMaps.cmake`) from the install's `MapsMP/` into `<build>/MapsMP/` at configure time; the package installs
that folder too.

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
- Net play and replay assembly: the slots name several human hands, but only the local one is played here; no AI slot
  kind yet (ADR-0041 point 5). The game reads no `MapsMP/` folder yet (no `mapsMpDir`, no `mapsmp:` save prefix).
- Remake's `DisableUnusedHandsGoals` has no counterpart: a human-capable location without a Human slot is disabled
  rather than enabled with its goals switched off.

## Tests

`tests/content/match_assembly_test.cpp`: same request and seed give the same world; a mission request equals the
mission loader's world; campaign computer hands are Ai with setups and their idle groups walk to defence positions;
unreadable map path error; goals in file order; events file reaches the world and fires in tick 10; bad events files
fail the load. `controller_save_test.cpp`: a resumed run's controllers equal an uninterrupted run's; a restore that
changes who plays fails. `mission_determinism_test.cpp` drives `runCommandTick`. No dedicated test for
`chooseLocalHand`, `enqueueLoggedCommands` or the generated-world branch beyond the first case.
