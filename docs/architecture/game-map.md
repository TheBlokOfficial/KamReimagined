# Game map: where the missing parts go

Proposal for the owner, not binding. [overview.md](overview.md) stays the authority on modules and allowed edges; every
new module or edge below is a suggestion and needs an ADR. Sources: overview.md, status.md, code-quality recon (in git history)
(`modules-and-layout.md`, `game-shell.md`), Remake's folder layout (`src/ai`, `src/minimap`, `src/game/KM_FogOfWar.pas`,
`src/scripting`, `src/mission`, `src/maped`, `src/net`, `src/media`, `src/gui/pages_menu`) and the research
`architecture.md`; Remake's placement is not verified in depth.

**Rules that decide every placement.** `sim` knows no renderer, UI, audio or platform. State changes only through
`sim::Command`; `sim` reports through `WorldEvent` (today 17 kinds, `world_event.hpp`) and state reads. Anything that
needs the wall clock, floats, a window or a file dialog lives above `sim`. Anything that changes the match outcome
(goals, AI orders, fog as a rule) must be deterministic, saved and hashed, so it is in `sim` or comes in as a command.
Remake breaks this everywhere (sim calls `gSoundPlayer`, `gRenderPool`, `gMySpectator`); we do not copy that.

**Proposed new modules (suggestions).**
- `ai`: deps core, data, sim. Decides, per hand, a list of `sim::Command` from a read-only sim view. Runs headless.
- `content`: deps core, data, sim. Map and mission import, scenario runner, mission setup; carved out of `game`
  (`original_map`, `mission_terrain`, `mission_units`, `world_assembly`, `scenario*`; recon section 1).
  Decided by [ADR-0022](../decisions/0022-content-module.md).
- `hud` (optional, deps core, platform, data, sim read view, render, ui): panels and input glue now in `game`.

`audio` and `net` are already in overview.md; their deps below follow it.

## Parts

**Minimap.** The corner map of terrain, buildings and units in player colours with a camera frame. Owner: `render`
(draws a texture, takes clicks as a camera jump) with the pixel model built in `game`/`hud` from the sim read view.
From `sim`: terrain kind per cell, owner of unit/house per cell, and with fog the per-hand visibility. Sim must not
know the minimap exists; it is an incremental read (terrain dirty flags already exist, `terrain_dirty`). Needs: the
read view (see pressure points); fog of war for hidden cells.

**Fog of war.** Cells a hand has not seen are black and enemy units there are hidden (deviation #12). Owner: the
visibility state is a rule, so it is `sim` (`FogState`, ADR-0029, one entry per hand, sharing along the directed `Ally` relation, fed by units,
houses and mission reveal markers; `explored`, the source table and the memories (`seenHouses`; `seenTiles` later) are saved and hashed, the
`viewers` counters are not saved but rebuilt from the source table on load); `render` only shades by reading it. From `sim`: `isVisible(hand, cell)`,
`isExplored`, events `CellsRevealed` (optional). Commands: mission reveal comes from mission data, not a command. Sim
must not know the shading. If fog is cosmetic only, it could live in `game`, but AI must then not see it as a rule; the
owner decides when #12 is accepted. Needs: nothing; AI and multiplayer need it decided first (they must not read what
a hand cannot see, or must be allowed to cheat explicitly).

**Main menu and other screens.** Menu, map list, load, options, pause, victory and defeat, briefing, campaign map. Owner:
`game` (screen state machine, one class per screen, `Session` created and destroyed by it) with widgets in `ui`.
From `sim`: nothing at the menu; at the end, `MissionEnded{hand, result}` (see goals). Sim must not know screens or
that a match is paused (pause is the fixed-step loop not stepping). Needs: map listing and save listing from
`content`/`data`, save and load (below), settings storage (platform file system).

**Save and load UI, settings.** `world_save`, `snapshot` and `command_codec` exist in `sim`. Owner: `game` chooses file,
slot name, autosave; file I/O through `platform`/`core`; `sim` serialises to a byte stream. A save is valid at any
frame, since the world save holds the `m_pending` command queue (version 76). Needs from `sim`: header data for the
list (map name, tick, players) that can be read without loading the world. Sim must not know paths or slots.

**Mission goals, victory and defeat.** Goals from the mission `.dat` (destroy all, build X, survive, reach count),
per hand. Owner: `sim`, as a small `Objectives` system in the tick (deterministic, saved, hashed), loaded from mission
data by `content`. From `sim`: `MissionEnded` and `GoalChanged` events, state read of goal list and progress for the
HUD. Commands: none from the player (maybe `Surrender`). Sim must not know the victory screen or text. Needs: nothing
missing; screens consume the event.

**Mission events and scripts.** Triggers such as time, unit killed, house built, reveal area, message, spawn group,
change goal. The status plan decides: no PascalScript, a small declarative format imported from TSK and TPR. Owner: `sim`
runs a `Trigger` system over a data-driven table (condition kinds and action kinds enumerated, loaded from the mission,
part of the save); `data` parses the format; `content` converts the original campaign data. Actions go through the same
internals as commands (`spawn`, `reveal`, `set goal`), and "show message" becomes an event `MissionMessage{id}` that
`game`/`ui` shows. Sim must not know message UI or sound; sound cues are events `audio` maps. Needs: goals, fog reveal,
and events extended with a mission-script source tag. No general scripting language, so no host-API surface to grow.

**AI economy.** Builds a town (places plans, trains units, sets distribution) like a player. Owner: new `ai` module.
Reads a `sim` view (terrain, own houses, wares, units) and emits `PlaceHouse`, `PlacePlan`, `SetDistribution` and similar
commands for its hand through the same queue. Needs from `sim`: query helpers that already serve the build UI
(`build_query`, `placement`), stable, side-effect free. Sim must not know an AI exists beyond a hand controller flag
(already saved with the hands). The AI keeps its own state (build order progress), which must be saved and hashed too, or
be recomputable from the world; this is a decision for the AI ADR. Needs: deviation #10 decided and its ADR; nothing from other missing parts
unless fog applies to AI.

**AI army.** Defence positions, attack waves, retreat, target choice. Owner: `ai`, same command path. Needs the group
commands now in `sim` (march, attack, and, planned, split and merge). Attack posture and schedule come from mission
settings (`SET_AI_*`), loaded by `content` into hand settings in `sim` data. Depends on AI economy for unit supply; may
ship first with scripted spawns only.

**Multiplayer: lockstep and lobby.** Owner: `net` (deps core, sim per overview.md). Collects commands per tick from
peers, delivers them to `game`, exchanges state hashes. The lobby (rooms, slots, chat, ready) is network protocol plus a
screen: protocol in `net`, screen in `game`/`ui`. From `sim`: `Command` as a byte codec (exists: `command_codec`),
`stateHash` per tick (exists: hash archive), deterministic RNG (exists). Sim must not know sockets, latency or the
command delay: `game` queues commands for tick `T + delay`; `net` hands them over. Needs: a net library (new
dependency, consent in a brief), settings, save and load for rejoin, and the AI emitting commands identically on every
peer (AI runs on all peers or is a pure function of synchronised state). Fog is only a view rule in MP unless it
is in `sim` as above. Voice chat (status.md) is a separate lossy channel, not lockstep.

**Sound and music.** Owner: `audio` (deps core, platform, data, sim read-only). Plays sound effects from events
(`HouseDestroyed`, `MeleeStrike`, `UnitTrained`, ...) at a position relative to the camera, and music from a playlist
chosen by `game` state (menu, game, battle, victory). Library chosen in phase 4 (owner decision). From `sim`: events
carry cell and kind (they mostly do), plus a few missing ones for ambient (work-phase sounds currently inferred from unit
state, so house work cues may need `WorkSound` events). Sim must not know audio; no sound from inside sim. UI click
sounds come from `ui`/`game` directly into `audio`. Mission "play sound" arrives as an event. Needs: event vocabulary
review; audio thread outside the simulation.

**Campaigns.** TSK and TPR campaign map, briefings, progress between missions. Owner: `game` (screens) with campaign
data parsed in `data` and progress file written through `platform`. Needs from `sim`: result event and, for carry-over,
a read of surviving units or ware stock only if the campaign carries them (check). Sim must not know campaigns.
Depends on menus, goals, save files.

**Map editor.** Terrain brushes, objects, houses, units, players, goals and events on a map. Overview.md puts it in
`game`; that would add a second large shell next to the match. Suggestion: its own module `editor`
(deps core, platform, data, sim read, render, ui, content), entered as a `game` state. It edits an editable map model
(`data` format, later the own map format) and previews through `sim::World` built by `content`; it does not run edits
through `sim::Command` because they are not game rules. `game/terrain_editor` is the seed. Needs: own map format (status.md
"Dalej"), goals and trigger formats stable, procedural generator (`sim/terrain_generator` exists; could move to `content`).

## Order

1. Read view plus `content` split, `Application` split: nothing else lands cleanly before these.
2. Goals and `MissionEnded`, then screens (menu, pause, end, save list) and save and load UI: phase 4.
3. Audio on the existing events, in parallel with 2.
4. Fog (`sim` visibility), then minimap, which consumes it.
5. Triggers and mission events; then `ai` economy and army (they need goals, triggers for scripted waves, and a decision on fog).
6. Campaigns (need screens, goals, triggers).
7. Multiplayer (needs `ai` determinism proven, save and load, fog decided, net dependency approved).
8. Editor with the own map format (needs goals and triggers formats stable).

## Pressure points

**`World` public surface (highest).** Everything above reads `World` through one 1366-line header with 52 includers
(modules-and-layout.md section 2). Minimap, audio, AI and fog each want a different slice; without a narrow `WorldView`
each would add more accessors to the same class and the same file. Do the read facade and system split first
(code-order step 5 of the former roadmap, in git history), then each new part adds a system with its own state, hashed and saved, not new `World` members.

**Hash and save layout.** Fog, objectives, triggers and AI state each add saved and hashed state; the schema
fingerprint (version 72) will change. Each should come as a self-contained serialised block, so adding one does not
touch the others.

**`application.cpp` and `GameSession`.** `runApplication` hard-wires one map or scenario, one hand, one session
(`game-shell.md` section 1). A screen state machine, save and load, campaigns and multiplayer all need
session creation and teardown at runtime. `GameSession` also owns GL renderers, so a headless session (AI tests,
net, editor preview) is impossible until stepping and drawing are separated. `GameInput` takes `GameSession&`; it needs a
command sink plus a const view, since a network or AI source feeds the same sink.

**Events.** 17 kinds, mostly combat and construction. Audio, goals, triggers and the minimap alert need more, and
mission messages need a source that is not a unit. Keep the variant, but give events a stable id for replay and a
rule that no sim decision reads whether anyone listened.

**Tick order.** AI commands, trigger actions, objective checks and visibility updates need defined places in the
tick relative to command application and unit updates; `docs/architecture/sim.md` (planned) must fix them before
any lands, otherwise lockstep desyncs show up later.

**`game` as bucket.** 54 files already mix import, HUD, input and loop. Menus, campaign, editor and lobby screens added
there would make it the second god object; hence `content`, optional `hud`, and `editor` above.
