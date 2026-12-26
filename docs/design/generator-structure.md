# Generator structure: elements in a row, the meadow first

Chosen by the owner on 2026-12-26 ([ADR-0064](../decisions/0064-generator-elements.md)), after its
[review](reviews/generator-structure-review.md). The owner's decisions behind it are in [direction.md](../direction.md).

## Problem

`generate()` returns flat grass with the players' starts. Elements will be added one at a time, mostly by an agent that
starts without knowing the rest. It should read one page and one neighbouring file, add its element, see it beside a
hand-made map, and leave the other elements as they were.

## Proposal

**An element is one function in one file.** It writes to the map through the editor's own stroke, so no new map type is
needed; what was written before can be read back at once, and the ground under a mountain is kept.

```cpp
struct ElementInput {
    std::int32_t size;                    // map edge in tiles
    std::span<const sim::TilePos> starts; // one per player
    const GeneratorNumbers& numbers;      // each element reads its own section
    core::RngKey random;                  // the element's own stream; salt is free for its parts
};
void layMeadow(const ElementInput& in, mapdoc::Stroke& map);
```

An element that lays a kind also sets the style, object and deposit of its tiles, because the stroke leaves them: rock laid on
meadow marked "plain" would draw one repeated picture.

**The order is the order of calls in `generate()`.** The meadow is called directly. With the grove the calls become a table
of name, number and function, and `mapgen --without <name>` switches an element off, to check it alone and then with its
neighbours. The switch is a tool, not in the game's panel.

**Randomness.** Every element uses the existing `MapGen` domain with a fixed number of its own as `nonce`, so adding one changes
no draw of another. The *result* of a later element may still change, because it sees different ground; that is wanted.

**What is left out until an element needs it:** a plan of the map, declared inputs and outputs, a registry, retries and
scores, a shared library of shapes. Separate elements will not by themselves give a map a main idea; whether a layout plan is needed is
asked again after the rock.

**Numbers.** Section `meadow` in `assets_src/mapgen/generator.json`, in whole hundredths, starting with few: the calm tiles per player, the width of the growth, the
strength of swells, folds and roughness, and the patch contrast. Numbers that define a shape stay in the code.

**Arithmetic.** `double` with only `+ - * /` and `sqrt`, rounded once when heights are written. The map reaches other
players as a file and is not simulation state, so fixed point buys nothing. Avoiding `sin`, `exp` and `pow` keeps one seed the same
map on every machine, which helps with bug reports.

**The picture command.** `tools/element.ps1 [-Seed n] [-At x,y]` runs `mapgen`, which prints the starts, opens the maps in the
editor from the command line, and lays the pictures in one lit sheet at one zoom: a place on a hand-made map, a
start, a place far from starts, and two more seeds. The hand-made place is read from the installed game and nothing
of it is copied to the repository.

**The page.** `src/mapgen/CLAUDE.md`, at most 60 lines: how to add an element (file, call, numbers, check), what one may
change, how to check it, traps met. No ideas and no history.

## The meadow

The recipe of the third sample, `screenshots/generator/relief-background-3/`:

1. broad swells, folds of widely spread size, vertex roughness;
2. calm ground as an equal amount for every player, in any shape (the owner, 2026-12-26). It spreads from the start like spilt
   paint: tile by tile over the cheapest way, where a smooth noise makes some directions dear, for all players in turn, until
   each has the same number of tiles. It goes round what it may not enter: another player's calm ground and the map's edge. The
   relief is calm on it and grows to full strength over the next 25 tiles or so. First amount to look at: 1200 tiles a player (the
   sample's calm middle had about 1800, the smallest map gives 3500 a player in all);
3. a patch field that multiplies folds and roughness, with its contrast raised from the sample's 0.65-1.4 to about 0.35-1.8 as the owner
   asked, fading out towards calm ground;
4. a limit on the step between neighbours;
5. aggressive oddities only where the relief has grown to 0.4 or more, so never on calm ground;
6. small oddities everywhere, each made shallower until no tile stops passing the house rule;
7. grass pictures in patches: a noise field says where picture variants are allowed and the tile's style keeps the rest plain,
   so pebbles and flowers lie in clumps.

**When rock comes.** A mountain beside the storehouse must not eat a player's share of calm ground, so the places of rock must be
known before the calm ground spreads, which then goes round them. How the rock says where it will stand is designed with the
rock; the calm ground is therefore a function of its own that takes the tiles it may not enter.

## Slices

| # | Result | Write |
|---|---|---|
| 1 | Meadow steps 1-4, numbers, picture command, the page; one sheet of the sample beside the game's meadow | ~400 |
| 2 | Set aside by the owner on 2026-12-26: oddities and grass patches (5-7), tuning against pictures | ~250 |

The critical tests: equal settings give equal maps (exists, with fewer player counts so that it stays quick); for 2, 8 and 12
players every player has the same number of calm tiles, in one piece that holds the start, and each passes the house rule; with the
grove, switching it off leaves every height unchanged.

The ADR that records the choice supersedes ADR-0061, 0062 and 0063: 0061 still demands a plan first and no floating point.

## Alternatives

**Steps with declared inputs and outputs, run by a small engine.** The practice of large engines (Minecraft's generation stages, Unreal's PCG
graph), where many authors' steps run in parallel on parts of an endless world. With three known elements on a map of at most 256 tiles
it is a core built ahead of its use.

**Each element first as an editor brush, which the generator strokes.** Every element would also be a tool for the map maker. It suits the
grove and perhaps the rock, whose shape is local; the meadow is a property of the whole map. The proposal does not close this way: an
element may call a shared operation.

## What would prove it wrong

- After slice 1 a fresh agent, given only the page and `meadow.cpp`, has to open more than three other files to write a throwaway grove.
- The grove cannot be added without changing the meadow or `ElementInput`.
- An element needs to know what a later one will do. Then a plan before the elements is needed, as one more field of `ElementInput`.
