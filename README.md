# KaM Reimagined

A private reproduction of the game **Knights and Merchants** (Joymania, 2000) in **C++20 + OpenGL 4.6**. It keeps the
core gameplay of the original faithful and is built on modern technology and a modular architecture. The game has a
main menu, the original campaigns, single maps and generated maps, a map editor with a map format of its own, and LAN
multiplayer; the deliberate differences from the original are listed in the
[deviations register](docs/design/deviations.md).

The reference for game behaviour and asset formats is [KaM Remake](https://github.com/reyandme/kam_remake). Its code
is not carried over.

## Requirements
- Windows 10/11, PowerShell 7 and the [WinLibs](https://winlibs.com/) toolchain (UCRT build with GCC 16) unpacked to
  `D:\Programy\winlibs`, so that `mingw64\bin` holds g++, CMake 3.28 or newer, Ninja, GDB, clangd, clang-format and
  ccache
- Game assets exported from KaM Remake ([ADR-0003](docs/decisions/0003-asset-pipeline.md))

Libraries (zlib, yyjson, GLFW, miniaudio, ENet, stb, and Catch2 for tests) are downloaded and built on the first
configuration. The finished game is an exe with its data, with no separate installs. The game never reads the KaM
Remake installation: at build time `asset_import` is the only reader of it and writes the runtime packs (sprites,
texts, fonts, sounds, music) into `data/packs/` next to the exe. Without a sound device the game runs silent.

## Building
`tools/kr.ps1` wraps the everyday commands in PowerShell; run it from any directory:
```
tools/kr.ps1 configure        # first use, or after CMake changes (cmake --preset debug)
tools/kr.ps1 build            # build everything; `build <target>` builds one target
tools/kr.ps1 run              # build the game and start it; options follow, e.g. run --scenario x.json --seed 5
tools/kr.ps1 test             # quick suite (skips the `slow` and `gpu` cases); `test <name regex>`, `test -Full`
tools/kr.ps1 check            # build and quick suite in one step
tools/kr.ps1 format           # clang-format on changed files; `-All` for every file
```
`-Release` switches to `build/release` (RelWithDebInfo), for example `tools/kr.ps1 run -Release`. `build`, `run` and
`test` wait in a machine-wide queue (`tools/check.ps1`) so parallel checkouts do not compete for the processor; the game
itself starts at normal priority. For a short `kr`, add `Set-Alias kr D:\Projekty\KamReimagined\tools\kr.ps1` to your
PowerShell `$PROFILE` (nothing edits it for you).

The tools come from `KR_TOOLCHAIN` (a toolchain folder with `mingw64\bin`; or `$KrToolchain = "<folder>"` in the
git-ignored `tools/toolchain.local.ps1`), then `D:\Programy\winlibs`, then `PATH`. `KR_KAM_REMAKE_DIR` defaults to
`D:\Gry\KaM Remake Beta r16397`; only the build (the importer) needs it, a built game runs without it and without
any option pointing at an installation. The raw equivalents, with the tools on `PATH`: `cmake --preset debug`,
`cmake --build --preset debug` (`--preset game-debug` for the game only), `ctest --preset debug-quick` (quick suite) or
`ctest --preset debug` (all). See [tools/README.md](tools/README.md).

### Zed
The repository carries the editor setup: open the folder in [Zed](https://zed.dev/) and trust it. clangd reads
`build/debug`, so run the task `kr: configure` once on a fresh checkout. C++ files are formatted on save. The tasks
(`task: spawn`) configure, build, run, test (the whole quick suite, the current test file or the selected test name) and
format; `debugger: start` builds the game and runs it under GDB, or under CodeLLDB.
## Controls
The interface is driven with the mouse as in the original: the left button selects and presses, the right button
orders. Keyboard and camera:

| Key / button | Action |
|---|---|
| Arrows | Scroll the map (so does the pointer at the screen edge) |
| Middle mouse button + move | Drag the map |
| Mouse wheel (over the map) | Zoom around the cursor |
| PageUp, PageDown | Zoom in, out |
| Backspace | Reset the zoom |
| Q, W, E, R | Build: road, field, vineyard, erase |
| Shift (placing a house) | Keep the house for repeated placement |
| Ctrl + Shift + LMB (erase mode) | Demolish a house without confirmation |
| P | Pause |
| F5, F6, F7, F8 | Game speed x1, x3, x6, x10 (the current one again returns to x1) |
| Esc | Close a message, build mode or menu page |

## Command-line options
Options of `kam_reimagined.exe`. Without `--map`, `--scenario`, `--map-seed`, `--map-size` or `--editor` the game opens
the main menu; any of the first four skips the menu and starts that match, and `--editor` opens the map editor.
- `--map-seed <number>`: map generator seed
- `--map-size <N | WxH>`: size of the generated map in tiles, each side 32-1024; `N` gives a square map, `160x96` is
  width x height; default `128x128`; excludes `--map`
- `--map <file.krmap | file.map | directory>`: start on a map of the game's own format or on an original or KaM Remake
  map (e.g. `Campaigns\The Shattered Kingdom\TSK01\TSK01.map`) instead of a generated one; excludes `--map-seed` and
  `--map-size`. For a map directory the game takes `<directory name>.krmap`, else `<directory name>.map`, else the only
  `.map` file in the directory; with several `.map` files, the file is given explicitly
- `--scenario <file.json>`: start on a test scenario (a small world described in text, with orders at given ticks, see
  [scenario-tests.md](docs/design/scenario-tests.md)); the seed and the player's hand come from the scenario, `--seed`
  and `--hand` override them; excludes `--map`, `--map-seed` and `--map-size`
- `--editor <file.krmap | file.map | directory | new>`: opens the map editor on that map (a directory is resolved as for `--map`), or
  with `new` on a new grass map of the `--map-size`; closing the editor leaves the main menu. A missing map file ends
  the game with exit code 1; a file that cannot be read shows the editor's error page. Excludes `--map`, `--map-seed`
  and `--scenario`, and `--map-size` goes with `new` only
- `--seed <number>`: match seed (simulation randomness); without the option it is drawn at start and printed to stdout
- `--hand <N>`: the hand controlled by the player; only a human-controlled hand, otherwise the first such hand (with a warning)
- `--lang <code>`: language of the interface texts, a code from KaM Remake's `data/locales.txt` (default `pol`); an unknown
  code gives a warning and language `eng`
- `--smooth-units`: draws units with position interpolation between ticks (off by default)
- `--dynamic-fog`: fog of war that closes again when units leave (the default is the original's classic fog)
- `--unlock-campaigns`: counts every campaign mission as unlocked
- `--gizmo[=id,...]`: debug layers over the match map, those listed switched on: `passability.walk`,
  `passability.wolf`, `passability.fish`, `passability.crab`, `passability.walk_road`, `passability.diagonals`,
  `tiles.locks`, `tiles.overlays`, `tiles.base`, `tiles.deposits`, `terrain.grid`, `terrain.height`, `terrain.kind`.
  Developer builds only, never with another player in the match; an unknown id is an error, and without ids nothing is
  shown
- `--dev`, `--player`: developer or player mode (player mode limits the unfinished areas); without them the Options
  setting decides, then the build's default (the release package is a player build)
- `--frames <number>`: closes the game after the given number of frames (tests); without a match option those are menu frames
- `--screenshot <file.png>`: writes the last of the `--frames` frames (needs `--frames`)
- `--camera <x,y[,zoom]>`: the tile in the middle of the view and the zoom, in a match and in the editor
- `--window-size <WxH>`: window size, at least 1024x768
- `--editor-show <key=value,...>`: opens the editor in a chosen state (needs `--editor`); the keys are in
  [tools/README.md](tools/README.md)

## LAN multiplayer

Open Multiplayer to find hosted games and dedicated servers on your local network. The list shows each room's name,
phase and connected player count. Select a room to join it, or use Find to enter its address and game port. Refresh
clears the list and lets it refill from fresh announcements.

Use Create Server to host a room. It announces the name you enter while in the lobby, loading and playing a match.
Allow incoming UDP 56790 on the PC browsing the list and the chosen UDP game port on the hosting PC. Use the private
network profile on Windows. The list fills in about two seconds, and a room disappears six seconds after its last
announcement.

## Dedicated server
Use the game and server from the same release and build. `tools/package.ps1` creates both archives together.
Extract `KamReimagined-Server-<version>-win64.zip` into its own folder and double-click
`KamReimagined-Server.exe` to start hosting. Stop it with Ctrl+C before closing the window.
The diagnostic command `KamReimagined-Server.exe soak` needs a separate campaign map (`--map`).

`KamReimagined-Server.exe serve [options]` holds one lobby and one match at a time
on a UDP port. Game clients can join it from the LAN server list or by IP address. Run
`KamReimagined-Server.exe serve --help` for the usage text.
- `--port <n>`: UDP port, 1-65535 (default 56789)
- `--data-dir <dir>`, `--maps-dir <dir>`: the game's data dir and the multiplayer maps the room offers (relative paths in
  the config resolve from the executable directory, command-line paths from the working directory)
- `--log <file>`: log file, truncated per run (default `server.log`), lines are also written to the console
- `--name <text>`: the server's name in the log and LAN announcements (default `KaM Reimagined server`)
- `--beacon <true|false>`: announce the server on the LAN (default `true`)
- `--max-players <n>`: connections accepted at once, 1-12 (default 12)
- `--config <file>`: read the options from this file instead of `server.properties`; the file must exist

The options live in `server.properties` next to the executable. When it is missing at start, the server writes it with
every option at its default (logging `event=config_created`; if the folder is read-only it logs
`event=config_not_written` and runs on the defaults) and never overwrites an existing one. The file is plain
`key=value` lines with the long option names (without `--`); blank lines and lines starting with `#` are skipped, and
options on the command line override the file. An unknown key or a bad value stops the server with a message naming
the line. The generated file (the paths point at the build output):

```
# The UDP port to listen on, 1..65535.
port=56789
# The server's name in the log and LAN announcements (up to 64 UTF-8 bytes).
name=KaM Reimagined server
# Announce this server on the LAN, true or false.
beacon=true
# How many players may be connected at once, 1..12.
max-players=12
# The game's data dir (with packs/), which fixes the rules joiners must match.
data-dir=data
# The multiplayer maps the room offers.
maps-dir=MapsMP
# The log file, truncated at every start; empty = console only.
log=server.log
```

By default the server broadcasts its name, game port, phase and player counts to UDP port 56790 every two seconds.
Set `beacon=false` to stop announcements and keep joining by address. The log shows `event=beacon_started` on startup or
`event=beacon_failed` on a problem. The server stays available by address even if the name cannot be advertised
(invalid UTF-8, control characters or more than 64 bytes) or the broadcast fails.

When the players' return vote passes, the server saves the match as `paused` in `SavesMP` next to the executable
(logging `event=match_saved`), keeps the players in the room with that save selected, and a Start continues the match
from it. `paused` is the only save the room offers; a later passed vote overwrites it.

Stop it with Ctrl+C or SIGTERM: the current step finishes, the connected players are told the server stopped, the log
gets `event=stopped` and the exit code is 0. Exit codes: 0 stopped cleanly (or `--help`); 1 the data, the network or
the port is unavailable (the log has an `event=error` line); 2 bad options, a bad or unreadable config file, or the log
file cannot be opened.

## Documentation
Code lives in `src/<module>/` (public API in `include/kr/<module>/`), tests in `tests/`, helper tools in `tools/`, game
data in `assets_src/`. Start with [status and plan](docs/status.md), the [document map](docs/documents.md) and the
[architecture overview](docs/architecture/overview.md). The rest: [decisions (ADR)](docs/decisions/),
[design notes](docs/design/), [KaM Remake research](docs/research/kam-remake/), [project rules](CLAUDE.md) and the
[agents' working contract](.claude/heliotrop/contract.md).
