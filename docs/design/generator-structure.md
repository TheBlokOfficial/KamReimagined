# Generator structure: elements in a row, the meadow first

Proposal of 2026-12-26, not decided. It waits for its review and the owner's choice. What binds it is in
[direction.md](../direction.md): separate elements, one short page "how to add an element" beside the code, the order
meadow, grove, rock, and the meadow shape of the third sample.

## Problem

`generate()` returns flat grass with the players' starts. Elements will be added one at a time, mostly by an agent that
starts without knowing the rest. It should read one page and one neighbouring file, add its element, see it beside a
hand-made map, and leave the other elements as they were.

## Proposal

**An element is one function in one file.** It writes to the map through the editor's own stroke, so no new map
type is needed and the editor's invariants (ground kept under a mountain, a changed kind clearing the tile's saved look)
hold without the element knowing them.

```cpp
struct ElementInput {
    std::int32_t size;                    // map edge in tiles
    std::span<const sim::TilePos> starts; // one per player
    const GeneratorNumbers& numbers;      // each element reads its own section
    core::RngKey random;                  // the element's own domain; it sets salt and subject freely
};
void layMeadow(const ElementInput& in, mapdoc::Stroke& map);
```

**The order is a table in `generate.cpp`.** One row per element: name, random domain, function. `generate()` walks it
after placing the players.

```cpp
constexpr std::array kElements{Element{"meadow", 1, layMeadow}};
```

- The domain is a fixed number in the row, not its position, so inserting an element changes no draw of another one. The
  *result* of a later element may still change, because it sees different ground; that is wanted.
- The name serves the off switch: `mapgen --without meadow`. It is a tool for checking an element alone and then with its
  neighbours, and is not in the game's panel.
- An element may read everything written before it, and may change it only where its own shape lies.

**What is left out until an element needs it:** a plan of the map, declared inputs and outputs, a registry or plug-in
interface, retries and scores, a shared library of shapes. The meadow needs only the starts. The grove is the first test
of the structure and the rock the second; whatever two elements share is moved out when the second one is written.

**Numbers.** Section `meadow` in `assets_src/mapgen/generator.json` with what one would tune while looking at pictures: calm
radius and full radius, strength of swells, folds and roughness, size and contrast of patches, share and depth of each
kind of oddity. Numbers that define a shape (the falloff of a fold) stay in the code.

**Arithmetic.** `double` with only `+ - * /` and `sqrt`, rounded once when heights are written. The result is a map file
that is sent to the other players, not simulation state, so fixed point would buy nothing. `sin`, `exp` and `pow` are
avoided because the C library may pick a different version of them per processor, and then one seed would give two
maps: directions are drawn as points in a disc, fold sizes from a skewed product of uniform draws.

**The picture command.** `tools/element.ps1 -Element meadow [-Seed n]` runs `mapgen`, opens the maps in the editor from the
command line, and lays the pictures in one lit sheet at one zoom: a place on a hand-made map, the same element
near a start, far from starts, and on two more seeds, each labelled. The hand-made place is read from the installed game
and nothing of it is copied to the repository.

**The page.** `src/mapgen/CLAUDE.md`, at most 60 lines: how to add an element (file, row, numbers, check), what one may
change, how to check it, traps met. No ideas and no history.

## The meadow

The recipe of the third sample, `screenshots/generator/relief-background-3/`, in this order:

1. broad swells, folds of widely spread size, vertex roughness;
2. a patch field that multiplies folds and roughness. Its contrast is raised from the sample's 0.65-1.4 to about 0.35-1.8,
   as the owner asked;
3. calm round every start instead of round the middle: the distance to the nearest start, bent by noise. The sample's full
   radius of 62 tiles is never reached between neighbours on an 8-player map, where starts are about 67 tiles apart, so
   it falls to about 40;
4. aggressive oddities only where the calm has ended;
5. a limit on the step between neighbours;
6. small oddities everywhere, each made shallower until no tile stops passing the house rule;
7. grass pictures in patches: a noise field says where picture variants are allowed and the tile's style keeps the
   rest plain, so pebbles and flowers lie in clumps.

## Slices

| # | Result | Write |
|---|---|---|
| 1 | Element row, meadow steps 1-3 and 5, numbers, `--without`, picture command, the page | ~450 |
| 2 | Oddities and grass patches (4, 6, 7), tuning against pictures with the owner | ~250 |

The critical tests: equal settings give equal maps (exists), a map without an element equals one where the row is absent,
every start has room for a storehouse and houses round it.

## Alternatives

**B. Steps with declared inputs and outputs, run by a small engine.** The practice of large engines (Minecraft's
generation stages, Unreal's PCG graph), where hundreds of steps by many authors run in parallel on parts of an endless
world. It gives checking of dependencies and re-running of one step. With three known elements on a map of at most 256
tiles it is a core built ahead of its use.

**C. No structure at all: write the meadow inside `generate.cpp`, extract when the grove comes.** The least code now. It
loses the off switch and the separate randomness, and the page would have nothing stable to describe; what A
adds over it is about 40 lines.

**D. Each element first as an editor brush, the generator only strokes it.** Every element would also be a tool for the
map maker. It suits the grove and perhaps the rock, whose shape is local. The meadow is a property of the whole
map, so it fits badly there. A does not close this way: an element may call a shared operation.

Recommendation: A.

## What would prove it wrong

- The grove cannot be added without changing the meadow or the `Element` row.
- An element needs to know what a later one will do (a river wanting the meadow to lean towards it). Then a plan
  before the row is needed, and this structure gets it as one more field of `ElementInput`.
- The code outside element files passes 150 lines of additions before the rock is in.
