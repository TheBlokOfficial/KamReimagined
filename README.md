# KaM Reimagined

A private remake of the game **Knights and Merchants** (Joymania, 2000) on a new, modular architecture in **C++20 + OpenGL 4.6**.
The goal is the same game in feel. Mechanics and technology may differ from the original, and every difference visible
to the player is recorded in the [deviations register](docs/design/deviations.md).

The reference for game behaviour and asset formats is [KaM Remake](https://github.com/reyandme/kam_remake). Its code
is not carried over.

**Status and plan:** [docs/status.md](docs/status.md); document map in [docs/documents.md](docs/documents.md).

## Requirements
- Windows 10/11 and JetBrains CLion (includes MinGW-w64, CMake and Ninja)
- Game assets exported from KaM Remake ([ADR-0003](docs/decisions/0003-asset-pipeline.md))

Libraries (zlib, yyjson, GLFW, miniaudio, and Catch2 and stb_image for tests) are downloaded and built on the first
configuration. The finished game is an exe with its data, with no separate installs. Music is read at run time from
the `Music` folder of the KaM Remake directory (`--kam-dir`); without it, or without a sound device, the game runs silent.

## Building
In CLion: open the project directory and choose the `debug` preset. From a terminal, with the CLion tools in `PATH`
(paths: [project contract](.claude/heliotrop/contract.md#checks)):
```
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```
Only the game, without the tests: `cmake --build --preset debug --target kam_reimagined`. The quick test suite, which
skips the `slow` cases and the `gpu` ones (they open a window), is `ctest --preset debug -LE "slow|gpu"`.

## Controls
Terrain prototype: camera and an editor for height and terrain kind.

| Key / button | Action |
|---|---|
| Arrows, WASD | Move the camera |
| Middle mouse button + move | Drag the map |
| Mouse wheel | Zoom by 1 level around the cursor |
| 1, 2, 3, 4 | Zoom 1×, 2×, 3×, 4× (screen pixels per texel) |
| Esc | Exit |

The terrain editor works only with the `--terrain-editor` option; it adds these keys and buttons:

| Key / button | Action |
|---|---|
| H | Height mode |
| K | Terrain kind mode |
| Q, E | Previous / next kind: Grass, Dirt, Sand, Stone, Snow, Water, Coal |
| LMB | Height mode: raises the vertex under the cursor; kind mode: paints the selected kind |
| RMB | Height mode: lowers the vertex |

Holding a button repeats the edit every tick (by 7 height units). The vertex height range is 0–255;
255 is a raise of 4.5 tiles. The title bar shows the mode, the kind,
and the tile, vertex and height under the cursor.

Command-line options of `kam_reimagined.exe`. Without `--map`, `--scenario`, `--map-seed` or `--map-size` the game
opens the main menu (Single Player starts the default generated map); any of the four skips the menu and starts
that match.
- `--kam-dir <path>`: KaM Remake directory (defaults to the `KR_KAM_REMAKE_DIR` variable)
- `--map-seed <number>`: map generator seed
- `--map-size <N | WxH>`: size of the generated map in tiles, each side 32–1024 (from the smallest KaM Remake editor map to the largest simulation map):
  `N` gives a square map, `160x96` is width x height; default `128x128`; excludes `--map`
- `--map <file.map | directory>`: start on an original or KaM Remake map (e.g. `Campaigns\The Shattered Kingdom\TSK01\TSK01.map`)
  instead of a generated one; excludes `--map-seed` and `--map-size`. For a map directory (e.g. `Maps\TSK01`) the game
  takes `<directory name>.map`, and when it is missing, the only `.map` file in the directory; with several `.map`
  files, the file is given explicitly
- `--scenario <file.json>`: start on a test scenario (a small world described in text, with orders at given ticks, see
  `docs/design/scenario-tests.md`) instead of a map; the seed and the player's hand come from the scenario, `--seed` and `--hand` override them;
  excludes `--map`, `--map-seed`, `--map-size` and `--terrain-editor`
- `--seed <number>`: match seed (simulation randomness); without the option it is drawn at start and printed to stdout
- `--frames <number>`: closes the game after the given number of frames (tests); without a match option those are menu frames
- `--smooth-units`: draws units with position interpolation between ticks (off by default)
- `--lang <code>`: language of the interface texts, a code from KaM Remake's `data/locales.txt` (default `pol`); an unknown code
  gives a warning and language `eng`
- `--hand N`: the hand controlled by the player; only a human-controlled hand, otherwise the first such hand (with a warning)
- `--terrain-editor`: enables the terrain editor (keys H, K, Q, E and LMB and RMB, see Controls)

## Structure
| Path | Contents |
|---|---|
| `src/<module>/` | Engine and game modules (`include/kr/<module>/` public API, `src/` implementation) |
| `tests/` | Unit and determinism tests |
| `tools/` | Helper tools |
| `cmake/` | CMake functions (`kr_add_module`) and dependencies |
| `docs/architecture/` | Architecture and module boundaries |
| `docs/decisions/` | Decision register (ADR) |
| `docs/design/` | Design notes, deviations register, design reviews |
| `docs/research/` | Knowledge about the original game, KaM Remake and libraries |
| `CLAUDE.md`, `.claude/heliotrop/contract.md` | Project rules; the agents' working process: flow, checks, documents, decisions |

## Documentation
- [Status](docs/status.md)
- [Architecture](docs/architecture/overview.md)
- [Project rules](CLAUDE.md) and [agents' working contract](.claude/heliotrop/contract.md)
- [Decisions](docs/decisions/)
- [Deviations from the original](docs/design/deviations.md)
- [KaM Remake research](docs/research/kam-remake/)
