# mapgen: adding an element

The generator lays a map element by element. An element is one function in one file that writes to the map through
the editor's stroke. `generate()` in `src/generate.cpp` places the players, their starts from `src/starts.cpp`, and then
lays the elements of the table in `elementsOf()`, in its order: `meadow`, `start`, `grove`. `src/meadow.cpp` is the one
to read as an example of a field over the whole map, `src/grove.cpp` of a thing placed for every player. The starts
follow the seed and are no element: `without` cannot leave them out, and every element finds them, with each player's
team, in `ElementInput`.

## Steps

1. `src/<element>.hpp` and `.cpp` with `void lay<Element>(const ElementInput& in, mapdoc::Stroke& map)`
   (`src/element.hpp`), with more arguments where it needs them; one that may fail to give a player their share takes
   `failures` and adds a line, which refuses the map. Add the `.cpp` to `CMakeLists.txt`.
2. In `src/generate.cpp` give it a number in `Element`, never one used before, and add an entry to `elementsOf()`
   where it belongs: its name, its number and a function of `(in, map, failures)`. Add the name to
   `GeneratorSettings::without`'s comment. The number is the nonce of its random stream, so adding it changes no draw
   of another element. Its result may still change what a later element does, because that one sees different ground.
   `mapgen --without <name>` shows the map without it.
3. Numbers to tune go in a section of its own in `assets_src/mapgen/generator.json`, whole numbers (hundredths where a
   fraction is needed): a struct in `include/kr/mapgen/numbers.hpp`, loaded in `src/numbers.cpp`. Keep them few. Numbers
   that define a shape stay in the code.
4. Check it (below).

## What an element may change

- Anything the stroke writes: heights, vertex kinds, objects, styles, deposits. What earlier elements wrote can be read
  back at once, and the ground under a mountain is kept.
- Not the players, their starts, or another element's draws.
- Calm ground (`meadowCalm`) is every player's equal share of gentle relief. Do not steepen it. `spreadCalm` takes the
  tiles no share may enter, for something that has to stand there.

`src/start_place.cpp` is laid right after the meadow: every player's storehouse, road and crew. An element that plants
or builds something goes after it and keeps off them, reading them from `map.data().map` (`houses`, `units`, road
tiles of `terrain`) with the tiles round them that have to stay open.

## Arithmetic and randomness

- `double` with `+ - * /` and `sqrt` only, rounded once when written, so that one seed is one map on every machine.
- One `core::RandomStream` per part, told apart by `salt` (`Draws` in `src/element.hpp`). Draw one statement at a time: the order in which the
  arguments of a call are evaluated differs between compilers.

## Checking

- `tools/element.ps1 [-Seed n] [-Players n] [-At x,y]` makes one lit sheet: a hand-made place, a start, a far place and
  two more seeds.
- `mapgen --calm` draws each player's calm ground into the top-down picture. It prints the starts, the time and the share
  of calm and other tiles that allow a house.
- `tools/check.ps1 -Filter "^mapgen\."` runs the tests.

## Traps

- Laying a kind: set the style, object and deposit of its tiles too, because the stroke leaves them. Rock laid on
  meadow marked "plain" would draw one repeated picture.
- `core::ValueNoise` ignores the key's subject and uses salt bits `0x2000` and `0x4000` for its warp: give every noise
  a salt of its own below them.
- Judge lit pictures beside a hand-made map, not averages: a map can match every mean and still look wrong.
- Heights are stored in terrain units, 1.7 times those of the original maps. Work in the original's units and write
  through `sim::scaleMapHeight`.
