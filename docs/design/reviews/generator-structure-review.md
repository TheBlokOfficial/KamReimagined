# Generator structure: direction and design review

2026-12-26, of [generator-structure.md](../generator-structure.md) ("note") against `direction.md` and the code. Nothing was built or run.

## Verdict: build changed

The shape is right and small: one function per element, one file, one page, no plan, no engine; no finished code is thrown away.
But the meadow as written breaks the owner's rule of calm starts, one claim about the stroke fails where rock will meet it, and
one test proves nothing. These change the note, not its idea.

## Strongest alternative

**Plain calls:** the meadow in its own file, called directly from `generate()`; the grove adds a second line. No table, names or
`--without` until there are two elements, because the map without the meadow is the flat map we have. Beyond the meadow it costs about
10 lines now and 40 with the grove; the proposal costs 40-60 now. The page is equally true. The difference is too small
to decide: keep the proposal's signature and separate randomness, which are costly to change later; the table and
switch may wait for the grove.

**Outside the premise:** a layout plan first, still a hypothesis in `direction.md`. It answers "the map has no main idea", the fault
ADR-0062 names, which separate elements will not cure. It can wait, as it is one more field of `ElementInput`.

## Findings

1. `[major]` note:70, `old_medium.py:21,109` — the bend adds noise of 14 tiles standard deviation to the distance, even at the start
   itself — with radius 40 and roughly normal noise, 8% of starts are over 30% lively on their own tile and 6% admit aggressive
   oddities, so starts are unequal — use `d * (1 + 0.2 * w)`, `w` held to -1.5..1.5; aggressive oddities only at an unbent 25 tiles or more.
2. `[major]` note:68 — the patch factor also multiplies calm ground — folds keep half strength at a start, so a 1.8 patch gives 0.9 of
   full there (0.7 in the sample) — apply `1 + (patch - 1) * growth`.
3. `[major]` note:71-72 — lowering only the full radius shrinks the calm area the owner saw: growth under 0.2 reaches 17 tiles, not
   24, and at 25 tiles it is 0.55, not 0.23 — the town's outer houses stand on lively ground — start from calm radius 14,
   full 40, and judge a picture centred on a start.
4. `[major]` note:16-17 — "invariants hold without the element knowing them" is untrue: `Stroke::setKind` (`src/mapdoc/src/document.cpp:274-323`)
   leaves style, object and deposit, and the renderer applies "plain" to rock and deposits too
   (`src/render/src/terrain_appearance.cpp:562-576`) — rock on plain meadow draws one repeated picture — correct the sentence; on the
   page: an element that lays a kind also sets style, object and deposit of its tiles.
5. `[major]` note:55-58 — the picture command knows no place of an element; the meadow is everywhere, a grove is not — the
   page's check step fails for the second element — add `-At x,y` and let `mapgen` print the starts, later each grove.
6. `[major]` note:86 — "a map without an element equals one where the row is absent" compares the switch with itself — it passes even
   if elements share randomness — replace it by test 3 below, with the grove.
7. `[minor, fix now]` note:24,33,36 — domains 1, 2, 3 are already `MapGen`, `Animal`, `UnitMove` (`src/sim/include/kr/sim/rng_domain.hpp:11-14`) —
   harm is unlikely, but a later change alters every map — use `MapGen` for all with the element's number as `nonce`, and
   correct that enum's comment "nonce = 0".
8. `[minor, fix now]` `docs/decisions/0061-map-generator.md:16,40-42` — an accepted ADR demands a plan first and "integers and `Fixed`
   only" — the next agent meets two contradicting rules — the ADR for this choice supersedes 0061, 0062 and 0063.
9. `[minor]` note:24 — `core::ValueNoise` ignores the subject and uses salt bits 0x2000 and 0x4000
   (`src/core/include/kr/core/value_noise.hpp:27,57`) — two noises differing by subject are the same noise — name it on the page.
10. `[minor]` note:46 — the JSON reader has no fractional accessor (`src/data/include/kr/data/json.hpp:67`) — 0.35 cannot be read — store
    hundredths, and begin with two radii, three strengths and patch contrast.
11. `[minor]` note:65 — the port must say: sample heights are Remake units, written through `sim::scaleMapHeight`; house checks use
    `sim::slopeBelow`; the folds' gain, measured per seed against an old field (`relief3.py:87-88`), becomes a constant.
12. `[minor]` `tests/mapgen/generate_test.cpp:86-105` — 82 maps in one quick test, each soon with a meadow — likely many seconds in
    debug — keep 2, 8 and 12 players. "Flat grass" in `src/mapgen/include/kr/mapgen/generate.hpp:37` also becomes untrue.

## Answers

**Stroke:** keep it. Writes are composed at once, so heights, kinds and objects read back through `map.data().map.terrain`, unit and tree
data through `map.rules().sim`. Walkability needs no world (`sim::tileSurroundings`, `computePassability`), but the ready `treeFor`
does (`brush_objects.cpp:50`), so the grove places trees itself or that function is split. `setStyle` works. Layers and undo are wasted,
as only the flat map is returned (`generate.cpp:54`): estimated under 15 MB and tens of milliseconds at 256; time it in slice 1. Plain
`sim::Terrain` saves that but leaves target, ground and mine sites to each author.

**Arithmetic:** reproducible with today's flags (x86-64, no `-march`, no fast-math); `-ffp-contract=off` for `mapgen` would keep it so. Maps do
travel as files (`src/net/include/kr/net/message.hpp:416`), so avoiding libm buys only "one seed, one map on every machine", useful for
bug reports. It replaces `exp`, two powers and the Gaussian in a shape the owner accepted: show both once.

**Independent draws** hold, given 7 and 9. **Grove and rock** fit the signature. Rock smooths the ground with `setHeight`, then `setKind`, then
`setHeight` again, which moves only the rock; this order belongs on the page. Smoothing over about ten tiles removes mostly folds.
Rock should run before the grove, though it is built after it.

**Starts** (`generate.cpp:17`), growth 0 to 1 without the bend: midway between neighbours, and share of the map under 0.2 / over 0.8:

| Players, edge | Nearest starts | Full 40 | Full 62 |
|---|---|---|---|
| 2, 128 | 122 | 1.00, 11% / 71% | 1.00, 20% / 51% |
| 8, 200 | 67 | 0.89, 18% / 41% | 0.46, 34% / 6% |
| 12, 244 | 54 | 0.64, 18% / 43% | 0.28, 34% / 11% |
| 12, 205 (smallest) | 45 | 0.43, 26% / 29% | 0.18, 48% / 5% |

So 40 gives lively ground and 62 does not; its price is the calm town (1-3). In the sample 91-95% of 4x4 plots fit at full strength.

**Tests:** (1) equal settings, equal maps (exists); (2) for 2, 8 and 12 players on several seeds, each tile within 12 of a start passes the
house slope and no aggressive oddity lies within 25; (3) with the grove, switching it off leaves every height unchanged.

## What would prove it wrong

After slice 1, a fresh agent gets only the page and `meadow.cpp` and writes a throwaway grove. Opening over three other files is failure.

## Not checked

Stroke cost (estimated); which math functions vary by processor; the pictures; `measure.py`; whether `--editor` opens a generated map.
