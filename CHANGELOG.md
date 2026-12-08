# Changelog

Player-visible changes per release, newest first. Versions follow [Semantic Versioning](https://semver.org/): `0.x`
until the first complete public release; the version lives in the top-level `project()` of `CMakeLists.txt`.

## [Unreleased]

- Portable zip package, no console window.
- Player and developer modes (`--player`, `--dev`); the package starts in player mode, where every game entry is
  greyed out until its area is finished. Only Settings and Exit are active. A "Developer mode" checkbox in Options
  switches the mode; a launch flag only sets the mode at start and is not saved.
- The game no longer reads the KaM Remake installation at runtime; its assets are imported at build time.

## [0.1.0] - 2026-12-07

First versioned build, a snapshot of the work so far.

- World from Remake's TSK and TPR missions: terrain, objects, houses, units, camera and minimap.
- Full economy: construction, serfs and logistics, production chains, food, the marketplace and the ware distribution.
- Army: recruitment and equipment in the barracks, group orders, formations, combat, hungry groups.
- Fog of war.
- Game loop: main menu, mission start, objectives, victory and defeat screens, pause menu with save and load, building
  unlocks, sound, loading screen.
- Enemy AI of the classic missions: defence positions, response to attacks, attacks.
- Mission events: messages, unit orders, reactions to attacks.
- Message log with hungry-group alerts.
- Version label in the main menu and in `crash.log`.
