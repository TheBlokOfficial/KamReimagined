# Coal floor at the ore mountain: code map

Read at main `0dcc8135` (2026-12-23). Nothing built or run. Scope: slice 1 of
[generator-scenes-review.md](../../design/reviews/generator-scenes-review.md) ("Recommended slices", "Blockers", "Pin with
tests"); targets: [coal-scenes.md](coal-scenes.md). The design note is being revised in parallel and wins on behaviour.
Paths are under `src/mapgen/src/` unless given.

## Goal

A coal field at the foot or side of the home's iron or gold mountain: nearest tile within L = 12 walking tiles of a mine
site (90 % of hand-made fields; the best site is 1-2 tiles away there, median 8 today), at least 340 coal tiles per home,
homes within 5 %, one earth floor from the foot to the meadow.

## Order of the run

`generate.cpp:125-139`, up to `numbers.maps` attempts: `drawPlan` - `rasterise` - `stampElement` - `buildHomes` -
`routeWays` - `buildGround` - `paveCrossings` - `separateKinds` - `buildGroves` - `accept`.

`buildHomes` (`homes.cpp:938-969`): relief, `limitSlopes`, barriers, `bare`/`turn` reset, iron massifs of all players,
gold massifs, `keepOffMassifs`, stone of all players, coal of all players (two patches each), `limitSlopes`.

## How coal is chosen now, and why it ends 8 tiles away

1. `homes.cpp:962-965`: 40-70 % of `coal.tiles` (370) as field one at `coal.walk` (15), the rest as field two at walk+4.
2. `patch()` (`:136-189`): seeds at straight-line distance `walk + isqrt(tiles/3)+1` from the **start**, at any bearing,
   about 23-27 tiles (derived). Up to 40 free seeds, sorted by `off + 20 if abroad`; the first whose `grow` reaches
   `tiles*8/5` whole tiles wins. Mines are not consulted. Massifs are placed at any bearing too, at walk+5 (iron 25,
   gold 20; `:229`), so coal and mines meet by chance. **This is the main cause.**
3. Coal is then pushed off massifs three ways: `free()` rejects any stamped vertex in the 3x3, mine front included
   (`:376-382`); `clearance < 22 +/- 28` tenths from any stamp (`:394`); `price` adds `max(0, 90 - clearance)/2`, up to
   9 tiles of repulsion (`:417`).
4. `free()` also rejects rock or water within Chebyshev 2 (`:385-393`). Keep it: a coal **tile** reaches one vertex beyond
   the body (`layCoal` `:576-588` gives coal to all four tiles round a body vertex), so this already yields exactly the
   one dirt vertex ring the existing test demands (1-tile gap, matching "generated gap 1: 80 %").

## Functions and data to change

| Where | Signature today |
|---|---|
| `homes.cpp:136` | `void Depositor::patch(std::int32_t player, DepositResource resource, std::int32_t tiles, std::int32_t walk, std::int32_t subject)` |
| `homes.cpp:192` | `void Depositor::massif(std::int32_t player, DepositResource resource, std::int32_t foot, std::int32_t tiles, std::int32_t walk, std::int32_t subject)`; keeps `spot` local |
| `homes.cpp:343` | `void Depositor::keepOffMassifs()` |
| `homes.cpp:372` | `bool Depositor::free(std::int32_t x, std::int32_t y, bool walked) const` |
| `homes.cpp:404` | `Patch Depositor::grow(std::int32_t player, std::int32_t seed, std::int32_t tiles, bool walked, core::RandomStream&) const` |
| `homes.cpp:497` | `void Depositor::layCoal(const Patch&, std::int32_t tiles, core::RandomStream&)` |
| `homes.cpp:672` | `void Depositor::bareEarth(const std::vector<std::int32_t>& coal)` |
| `homes.cpp:938` | `void buildHomes(const Context&, const Plan&, Masks&, Content&)` |
| `work.hpp:178-179` | `kWalked = 1`, `kBlocking = 2` |
| `work.hpp:25-35` | `enum class Pass` |
| `accept.cpp:96` | `void checkPlayer(Check&, const Plan&, std::int32_t player, std::vector<std::string>& failures)` |

Data: `assets_src/mapgen/generator.json` `deposits.coal = {walk: 15, tiles: 370}`, read by `numbers.cpp:105-111` into
`GeneratorNumbers::deposits` (`numbers.hpp:17-20`, order stone, coal, iron, gold). Every member is required, so a new one
(L, the 340 floor) needs `numbers.hpp`, `numbers.cpp`, the json, in one change. No schema version found (assumed none).

Front geometry (`homes.cpp:287-316`): foot row `spot.y` holds ore from `spot.x` to `spot.x+foot`; rows
`spot.y+1 .. spot.y+kFootRoom+1` (5) are level, pinned, grass, `stamped = kWalked`, `keepOpen = 1`, up to 2 wider each side.

## Suggested additions

```cpp
inline constexpr std::uint8_t kFront = 3;          // work.hpp: a mine's free front; coal may take it
struct Front { std::int32_t player; Spot spot; std::int32_t foot; };  // pushed by massif() on success
// Walking cost (tenths of a tile) from the player's fronts, over vertices with no barrier and no kBlocking.
[[nodiscard]] std::vector<std::int32_t> Depositor::walkFromMines(std::int32_t player) const;
// Lays fields until `tiles` are placed or no seed within L is left; returns what was laid.
std::int32_t Depositor::coalFloor(std::int32_t player, std::int32_t tiles);
```

## Steps

1. `work.hpp`: add `kFront`; add `Pass::Scenes` **at the end** of `Pass` (subjects `player*8+0..5` are full, more fields
   would run into the next player's draws).
2. `massif()`: stamp front rows `kFront` instead of `kWalked` (line 312); record the `Front`. Note line 312 overwrites
   whatever stamp is there.
3. `free()`: for coal, admit `kFront` (never `kWalked`: that is other coal, set at `:681`), skip the `clearance` test;
   keep the radius-2 rock/water test and the core-radius test. Stone (`walked == false`) stays as is. With rock on the
   foot row the first body vertex is then `spot.y+3`, which is the review's rule. The stray test (`:607`) follows.
4. `grow()`: for coal drop the clearance term of `price`. Keep noise, so the edge at the front is not level.
5. Seeds (new branch or `coalFloor`): candidates free for coal with `walkFromMines <= L`; score walk to mines, then rock
   near (ore mount within 3-4), then distance from start; keep `abroad` penalty and `kNearby - 12`.
6. Sizes: replace the 40-70 % split (`:962-965`) by "grow while the seed has room, the rest starts the next field".
   `layCoal` must report units/tiles laid; today a short room silently lays less (`:570-598`), and `tiles*8/5` is only
   a preference. Minimum field size is the design note's call.
7. Order: coal is laid after stone, which takes ground first. Either lay coal before stone (changes where stone lands)
   or reserve the floor. Slice 2 owns the general reservation mask; moving coal first is the smaller step (assumed).
8. Equal amounts: all homes first, then trim to the least (within 5 %). Trimming must keep the fade rule (a tile at most
   one stage above its thinnest 4-neighbour, `:550-551`) and redo `bareEarth` consistently, so decide the common tile
   count **before** `setDeposit` (split `layCoal` into plan and write), rather than removing deposits afterwards.
9. Earth: `bareEarth` already turns the front's grass to dirt round coal (`:694-726`), `keepEarth` (`tiles.cpp:219-251`)
   runs earth to hard ground within 3 vertices, and `rimKind` already makes ore mountain outlines dirt
   (`tiles.cpp:339-346`). Only if test 2 fails at 4 tiles: paint front-to-field explicitly, setting `masks.bare`.
10. `accept.cpp`: count coal per home by walking, each tile owned by one home; fail below 340 and above 5 % spread;
    a field beyond L belongs in the test or report first. Then tests, sheet, `coal.py`.

## Invariants and traps

- Determinism: integers only in all of this; noise is read with `.toInt()`. Sort seeds with `stable_sort` (`:166`) or a
  total key; no hashed containers. `flood` (`work.hpp:117`) is deterministic by (cost, index).
- `keepEarth` clears `bare` on hard vertices; `separateSoft` lowers coal vertices to dirt where a tile cannot fit
  (`tiles.cpp:360-402`), and `earth()` skips mount and water. A coal tile must never get a mount or water corner.
- `paveCrossings` must run before `separateKinds` (`docs/handoff.md`; `generate.cpp:135-136`).
- Earth on an outline turns the **whole** outline dirt (`tiles.cpp:313-317`): coal earth reaching a river or grey ridge
  repaints its whole rim. Keep the radius-2 margin; count river outlines on the sheet (review finding 6).
- `ground.cpp:65-103` repaints only grass vertices, so coal earth survives it. `buildGroves` skips deposits and stamps
  (`ground.cpp:141-143`). `routeWays` prices only `kBlocking` (`barriers.cpp:371`), so ways cross coal.
- `closeEmptyMineFeet` (`homes.cpp:1011`) cuts ore rock to grass after coal is laid; test 2 must cover it.
- Fallbacks: no massif for a player (`homes.cpp:237-239`, silent) or no seed within L must still give coal: widen (L,
  then today's start-distance search). `accept` then decides; a failure costs one of 8 maps (`generate.cpp:125-148`),
  there is no repair pass.
- Acceptance today (`accept.cpp:129-174`): per home, deposits within 45 tiles (also a neighbour's), at least 3/4 of 370
  = 277, and **one** tile reachable. Coal takes buildable ground (floor 1300 in the home region).
- Changed or new `accept` strings lose their editor translation unless `generator_view.cpp` follows.

## Tests (`tests/mapgen/generate_test.cpp`, registered in `tests/CMakeLists.txt:476-482`)

- `:134` "The coal of a generated map smelts all its iron and gold": map sum only; make it per home.
- `:156` "Coal lies on earth with earth all round it": wants vertices `x-1..x+2` of every coal tile dirt or coal. It
  still holds with the radius-2 margin. Review test 1 words it looser (tile corners, plus the tiles round coal
  vertices); do not loosen unless the design note asks for coal touching rock.
- `:407` `[slow]` accepted-seed floor and `:448` conditions of play and mine sites: keep, do not lower.
- New: review "Pin with tests" 2 (straight line coal to ore within 4 tiles all coal or dirt), 3 (340 own reachable per
  home, 5 %, coal units >= gold + 2 x iron per home), 4 (every field within L on foot of a site), 6 (3 sites per metal).
  Settings: the four at `:348-350`. A field = coal tiles at most 3 apart, big at 10 tiles (as `coal.py`).

## Commands for sheets and measurement (not run)

```powershell
tools/check.ps1 -Target kr_mapgen_tests                      # or build/debug/tests/kr_mapgen_tests.exe
tools/check.ps1 -Target mapgen -NoTests -Config release
$m = "build/release/tools/mapgen/mapgen.exe"
& $m --sheet --seed 100 --out screenshots/generator/coal-floor
$o = "screenshots/generator/coal-measure"                    # fresh directory: coal.py globs it recursively
& $m --seed 1..3 --players 2 --out $o; & $m --seed 4..6 --players 4 --out $o
& $m --seed 7..9 --players 6 --out $o; & $m --seed 10..12 --players 8 --out $o
python -I -B screenshots/generator/scripts/ore/coal.py $o    # hand-made then generated; needs D:\Gry\KaM Remake
& $m --stats --seed 1..3 --players 12 --size 256             # time per map, before and after
```

The seed-to-player split reproduces "seeds 1-12, three each with 2, 4, 6, 8 players" by assumption. `coal.py` and its
imports are untracked, so a separate worktree does not have them.

In-game crops beside hand-made ones: no stored script builds `coal-compare-2.png` (none found under `scripts/`). The
pieces are `scripts/mountains/shoot.py list.json` (`[[name, map path, x, y, zoom]]`, editor on a hidden desktop, PNG in
`scripts/mountains/shots/`) and `scripts/mountains/sheet.py out.png cols a.png b.png ...` (halves and tiles); all paths
under `screenshots/generator/`. `shoot.py` expects `scripts/mountains/bin/kam_reimagined.exe`, which is absent: copy the
built app there or set `collect.EXE` in a wrapper (whether the copy finds its data is untested). Hand-made places for the
bottom row, from `screenshots/inspiration/sources.csv` (pictures of the review): 0174 TSK 15 (47,39), 0186 TSK07
(77,104), 0190 Nibenay Basin (77,28), 0192 Silverhaven 10p (49,152), 0201 TCK06 (121,12), zoom 1.0. Generated places:
one crop per home at its coal by its mine, over at least 12 seeds, taken from the `.krlayers` with `load.gen`.

## Size

Read about 1700 lines: this note, `homes.cpp` 127-470, 494-741, 938-969 (~620), `work.hpp` (~100), `accept.cpp` 70-200,
`tiles.cpp` 219-251 and 304-402, the tests (~250), the revised design note. Write about 350-450: `homes.cpp` 180-220,
`accept.cpp` 50, tests 120-150, `work.hpp` and numbers 20. About 67k tokens with the fixed 40k: one agent.
