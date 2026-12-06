# KaM Reimagined

A private reproduction of the game **Knights and Merchants** (Joymania, 2000) in **C++20 + OpenGL 4.6**. It keeps the
core gameplay of the original faithful and is built on modern technology and a modular architecture. The game has a
main menu, the original campaigns, single maps and generated maps; the deliberate differences from the original are
listed in the [deviations register](docs/design/deviations.md).

The reference for game behaviour and asset formats is [KaM Remake](https://github.com/reyandme/kam_remake). Its code
is not carried over.

## Requirements
- Windows 10/11, a C++20 toolchain with MinGW-w64 (GCC), CMake 3.28 or newer and Ninja (JetBrains CLion bundles all three)
- Game assets exported from KaM Remake ([ADR-0003](docs/decisions/0003-asset-pipeline.md))

Libraries (zlib, yyjson, GLFW, miniaudio, and Catch2 and stb_image for tests) are downloaded and built on the first
configuration. The finished game is an exe with its data, with no separate installs. Music is read at run time from
the `Music` folder of the KaM Remake directory (`--kam-dir`); without it, or without a sound device, the game runs silent.

## Building
With the CMake, Ninja and MinGW tools in `PATH` (or in CLion with the `debug` preset):
```
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```
Only the game, without the tests: `cmake --build --preset debug --target kam_reimagined`. The quick test suite, which
skips the `slow` cases and the `gpu` ones (they open a window), is `ctest --preset debug -LE "slow|gpu"`.
`tools/check.ps1` builds and runs the quick suite in one step, queued machine-wide so parallel checkouts do not compete
for the processor; see [tools/README.md](tools/README.md) for its options.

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

The terrain editor works only with the `--terrain-editor` option, which turns off selection and the build keys and adds:

| Key / button | Action |
|---|---|
| H | Height mode |
| K | Terrain kind mode |
| Q, E | Previous / next kind: Grass, Dirt, Sand, Stone, Snow, Water, Coal |
| LMB | Height mode: raises the vertex under the cursor; kind mode: paints the selected kind |
| RMB | Height mode: lowers the vertex |

## Command-line options
Options of `kam_reimagined.exe`. Without `--map`, `--scenario`, `--map-seed` or `--map-size` the game opens the main
menu; any of the four skips the menu and starts that match.
- `--kam-dir <path>`: KaM Remake directory (defaults to the `KR_KAM_REMAKE_DIR` variable)
- `--map-seed <number>`: map generator seed
- `--map-size <N | WxH>`: size of the generated map in tiles, each side 32-1024; `N` gives a square map, `160x96` is
  width x height; default `128x128`; excludes `--map`
- `--map <file.map | directory>`: start on an original or KaM Remake map (e.g.
  `Campaigns\The Shattered Kingdom\TSK01\TSK01.map`) instead of a generated one; excludes `--map-seed` and `--map-size`.
  For a map directory the game takes `<directory name>.map`, and when it is missing, the only `.map` file in the
  directory; with several `.map` files, the file is given explicitly
- `--scenario <file.json>`: start on a test scenario (a small world described in text, with orders at given ticks, see
  [scenario-tests.md](docs/design/scenario-tests.md)); the seed and the player's hand come from the scenario, `--seed`
  and `--hand` override them; excludes `--map`, `--map-seed`, `--map-size` and `--terrain-editor`
- `--seed <number>`: match seed (simulation randomness); without the option it is drawn at start and printed to stdout
- `--hand <N>`: the hand controlled by the player; only a human-controlled hand, otherwise the first such hand (with a warning)
- `--lang <code>`: language of the interface texts, a code from KaM Remake's `data/locales.txt` (default `pol`); an unknown
  code gives a warning and language `eng`
- `--smooth-units`: draws units with position interpolation between ticks (off by default)
- `--dynamic-fog`: fog of war that closes again when units leave (the default is the original's classic fog)
- `--unlock-campaigns`: counts every campaign mission as unlocked
- `--terrain-editor`: enables the terrain editor (see Controls)
- `--frames <number>`: closes the game after the given number of frames (tests); without a match option those are menu frames

## Documentation
Code lives in `src/<module>/` (public API in `include/kr/<module>/`), tests in `tests/`, helper tools in `tools/`, game
data in `assets_src/`. Start with [status and plan](docs/status.md), the [document map](docs/documents.md) and the
[architecture overview](docs/architecture/overview.md). The rest: [decisions (ADR)](docs/decisions/),
[design notes](docs/design/), [KaM Remake research](docs/research/kam-remake/), [project rules](CLAUDE.md) and the
[agents' working contract](.claude/heliotrop/contract.md).
