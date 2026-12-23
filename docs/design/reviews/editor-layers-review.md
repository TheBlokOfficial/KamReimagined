# Editor layers design review

**Approve with fixes** for [the note](../editor-layers.md) at `bcb962f2`: 1 blocker, 8 major, 7 minor. The fixes go
into the note before the ADR. No build or test was run; costs marked "estimate" are not measured.

**What holds.** The flat map stays what the game, renderer and tools read, and one composer derives it from the stack.
Ground and cover as two channels, two heights, height differences, snapshots with shared chunks for undo, a third file
outside the map hash, and mask layers as a source record on an ordinary layer are all right. The defects are in the
rules inside a layer, in how brushes meet the composer, and in putting houses and units into layers at once.

The scope is the main cost. Layers that hold the landscape only (ground, heights, trees and objects, deposits, tile
pictures) meet the owner's aim with about half the work. See finding 2 and [Slices](#slices).

## Blocker

1. **[blocker] editor-layers.md:84-86, 47-50, 108-109 — a layer's own surface height distorts or cancels later height
   edits on plain ground.** The composer applies a layer's ground height, then its surface height, whatever the kind is.
   A surface value stays in the layer after the mountain is painted over.
   - Paint a mountain and raise it by 40, paint grass over it, use the constant brush at 20. Ground constant 20 gives
     G = H = 20, the leftover surface difference then gives H = 60. The brush set 20 and the map shows 60. Today it shows
     20 (`src/mapdoc/src/document.cpp:107-118`).
   - With a surface constant (constant brush on the mountain, then grass), every later raise or lower does nothing: the
     constant resets H after the ground difference. Line 107 skips only vertices pinned by a layer *above*.
   - Coal over a mountain has the same fault, because coal takes ground height.

   Fix: add one local rule, "folding". Before a layer writes a non-mountain kind, or a ground height on a vertex whose
   composite kind is no mountain, its surface value is folded into its ground value and unset: a surface difference is
   added to the ground value, and a surface constant becomes the ground constant. The constant brush on ground sets the
   ground constant and unsets the surface. H does not change by folding, and target becomes H, as `Stroke::setKind`
   does today (`document.cpp:137-139`). This also removes Q10: a repainted mountain starts from the ground it finds.
   Tests: the two sequences above and coal over a raised mountain.

## Major

2. **[major] editor-layers.md:39, 65-67, 93-96, 221 — houses and units per layer are the most expensive part and serve
   no case of this step.** They need removal markers, overlap resolution, renumbered march orders, a map from flat index
   to (layer, index) for every selection and tool, and hidden owners kept right when players change. The rules as written
   are also incomplete:
   - The save refuses more than line 94 lists: a unit inside a house (`src/content/src/kr_map_json.cpp:1247`) and more
     than 10 000 houses or 50 000 units. Showing a layer with a house over a soldier makes the map impossible to save.
     One overlapping group member also has no rule: drop the member or the group?
   - `removePlayer` also renumbers every later player (`src/mapdoc/src/players.cpp:223-243`). Line 59 only removes, so
     houses in a hidden layer would silently change owner.
   - A house placed or edited in one layer clears trees and lays its entrance road. If the tree is in a layer above,
     writing "empty" below it does nothing and the tree stands in the house.

   Fix: in this step layers hold the landscape. Houses, units, groups, fields, roads and dug earth belong to the whole
   map, like players and starts, and always lie on top. Selection, orders, `removePlayer` and the entity half of undo
   then stay as they are. Rules to write into the note:
   - The composer never writes `overlay` or `roadOwner`. On a field tile it leaves the object and saved picture to the
     field, whose stage decides the crop. Inside a house plan it shows no object, so unhiding a forest cannot put a tree
     in a house.
   - Clearing by a new house or road writes "empty" into the topmost visible layer that holds the object; flattening
     writes height differences to the selected layer. Placing is refused, like painting, while that layer is hidden.
   - The box shows a fixed top row, "Buildings and units", without a checkbox, so the rule is visible.

   Moving entities into layers later adds an optional section to `.kredit` and lists to the layer; nothing above has to
   be rewritten. This narrows an owner's decision (`docs/design/editor-generator.md:172-175`), so it is an owner
   question. If the owner wants houses in layers now, keep slice L5, complete the three rules above, and still drop the
   removal markers (finding 3).

3. **[major] editor-layers.md:39, 65-67, 172-177 — removal markers are not needed.** The only generated entities planned
   are the start storehouse and units (`docs/design/map-generator.md:36-37, 155`), and they are meant to be edited.
   A marker "tile and type" also points at nothing once a new run moves the start, so a deleted storehouse returns
   anyway. Fix: `replaceGenerated` puts the start entities into the map's ordinary lists, and the stack keeps a copy of
   what the last run placed. The next run removes those that are still equal to that copy and adds the new ones; a moved
   or edited one is the player's and stays. A new one that would overlap something is not placed and is reported. Remove
   "removal markers" from lines 39, 66, 93 and 221.

4. **[major] editor-layers.md:75-78, 98 — composing a rectangle per brush sample breaks the brushes.** They read their
   own writes within a sample. `shift` and `approachTick` read the height again on each 10 ms tick
   (`src/mapdoc/src/brush_height.cpp:106, 152`), roughen reads a neighbour just written (`:133-134`), `paintVertex`
   compares the kind right after `setKind` (`src/mapdoc/src/brush_kind.cpp:38-41`), and tree spacing reads trees just
   placed (`src/mapdoc/src/brush_objects.cpp:68`). With the flat map refreshed only after the sample, five ticks of
   raising could apply one step, and trees would crowd. Fix: specify `composeVertex` and `composeTile` as the units, called at
   once by `setHeight`, `setKind` and `setTile`; `setKind` composes its vertex and then the tiles around it, as today. The
   rectangle composer is a loop over them (all vertices, then tiles) for undo, layer operations and replacement. Keep
   `kindBefore` as the flat kind before the stroke. Measure the 33 x 33 height brush with 10 ticks over 8 layers.

5. **[major] editor-layers.md:37, 89-90 — tying `style` to the corner kinds loses the chosen turn of river banks.** Today
   a style survives a change of a corner: "a river's banks turn with its water and keep their turn when land is painted
   beside them" (`src/mapdoc/src/brush_kind.cpp:67-69`). Under line 89 painting sand along a grass bank changes corners,
   so the banks turn back to the default. Fix: make `style` a channel of its own, the topmost set value wins, without a
   corner condition. Keep the condition for `tileBase` and an imported mine site; for `look` the renderer already
   compares `lookKinds`, but keeping the layer's condition is harmless. Test: water with a style, then sand painted on
   the outer corners of its bank.

6. **[major] editor-layers.md:90-91 — leaving out deposits by their corners can lose ore of imported maps.** The import
   sets a deposit from the tile's picture and never looks at the corners
   (`src/content/src/original_map.cpp:417-440`), so nothing guarantees that every deposit passes the rule. Where one does
   not, opening and saving the map removes ore. How many installed maps are affected was not measured. It also differs
   from the owner's rule that what no longer fits stays (`editor-generator.md:174-175`). Fix: delete the sentence; the
   topmost deposit wins as for objects. Painting another ground still removes ore, because `removeDeposits` writes
   "empty" (`brush_kind.cpp:15-31`). Add a map check line "ore on other ground", since `checkMap` has none today.

7. **[major] editor-layers.md:21, 179-180 — a run on an opened map is covered completely, and the note leaves it open.**
   The one full layer sets every vertex, so nothing generated shows. The same happens to every map the prototype saves
   before layers exist. `map-generator.md:226-227` asks "replace the map or keep the content on top"; the second answer
   is a run without a visible result. Fix: mark the layer made from a flat map as `full`. The first `replaceGenerated` on
   a stack without generated layers hides `full` layers and adds and selects an empty manual layer, in the same undo
   step. Nothing is lost, one click shows the old landscape again, and no dialog is needed. Houses of the old map stay
   where they are and the map check reports those that no longer fit. Other manual layers stay visible.

8. **[major] editor-layers.md:174-177 — replacing the players can make the map unsaveable or wipe settings.** A run for 4
   players on a map where player 6 owns a house leaves an owner above the location count, which the save refuses. A
   second run would also reset colours, computer settings and locks. Fix: write the merge rule. The run sets the start
   and team of the players it generates. Existing players keep their colour, computer settings, locks and goals. New
   players are added as `addPlayer` does. A surplus player goes only if they own nothing after the previous start
   entities are taken out, highest number first; else they stay and are reported. If the size differs, the stack is
   resized in the same step.

9. **[major] editor-layers.md:210-223 — the slices pass through states that confuse the player or lose work.** After L1
   hiding a layer hides its trees but not its ground, and a save forgets the layers. From L1 to L5 most tools ignore the
   selected layer. Delete arrives only in L6, and until L7 a resize flattens the stack. The prototype of the generator
   resizes maps often, so this would be met at once. Fix: the box appears only when everything a layer can hold works and
   is saved. The slices before it change nothing visible, and existing tests on one layer prove that. This departs from
   the contract's "thin visible path first" on purpose: a visible half layer system is worse than none.

## Minor

10. **[minor] editor-layers.md:143-145 — the agreement hash covers more than it must.** A hash of JSON sections breaks
    when a later writer adds a key, and it sets the layers aside after a house was edited by hand. With finding 2 the
    file needs only the `layersHash` that the `.krmap` already carries. Fix: store that string and compare it with the
    `.krmap`'s; drop the house, unit and field sections. If entities do go into layers, hash the parsed values and add
    the player count.

11. **[minor] editor-layers.md:146-147 — an interrupted save can pick the older layers.** Renaming, adding or hiding an
    empty layer leaves the flat map the same, so `.kredit` and `.kredit.new` both match the pair. Fix: the reader prefers
    a `.kredit.new` that parses and matches. When writing the pair fails, the save deletes `.kredit.new`. Before writing,
    a matching `.new` left from an earlier stop takes the final name, as `writeKrMap` does for the layer file
    (`src/content/src/kr_map.cpp:677-684`).

    The third file itself is right. Kept in the map file, a stack would need unknown parts skipped and kept in the reader,
    an exception in `mapContentHash`, and older builds would refuse the map. The cases:

    | Case | Result |
    |---|---|
    | Rename, delete in the menu | works: both take every `<name>.*` file (`src/content/src/map_files.cpp:56-70`) |
    | Renaming only the `.krmap` and `.krlayers` in Explorer, or copying without `.kredit` | one full layer, nothing lost from play |
    | Flat map edited elsewhere | the hash differs, the map wins, the stack is set aside |
    | Try | writes only the pair; the editor keeps its document, so no change |
    | Save under another name | must write `.kredit` too; say so |

12. **[minor] editor-layers.md:140-142 — the total size of an untrusted `.kredit` is not bounded.** 64 layers at 1024 are
    each within their own limit and together over 1 GB after unpacking (estimate). Fix: state the file limit (64 MB, as
    for the layer file) and one limit for all unpacked chunks (256 MB), checked before allocating. Saving reports a stack
    over the limit; the reader treats one as corrupt.

13. **[minor] editor-layers.md:52-55, 117-121 — chunks per channel are more machinery than needed, and memory accounting
    is not defined.** Fix: two chunk types of 32 x 32 cells, one with the landscape channels (about 9 KB, estimate), one
    with the tile pictures, which only imported maps and generated single tiles need. The stack is a list of pointers to
    immutable layers, so a step copies only the changed layer's table. A step counts the bytes of chunks and tables that
    differ between its two stacks; without this either the 256 MB limit is reached by shared memory counted many times,
    or it never bites.

14. **[minor] editor-layers.md:80-86, 104-109 — clamping hides part of a difference.** Base 100, layer 1 has +200, the
    map shows 255. Lowering by 10 in layer 1 stores +190 and still shows 255, so the brush seems dead for 45 units. Fix:
    before adding, the writer replaces the stored difference by the one in effect, the clamped height after the layer
    minus the height before it. Skip a vertex as pinned when a layer above it holds a constant, or when a layer above
    clamps so that the visible height does not change.

15. **[minor] editor-layers.md:61-63, 111-113 — erasing something of a higher layer silently does nothing.** With layer 1
    selected, the eraser on a tree of layer 2 writes to layer 1 and the tree stays. Fix: when a press changes no visible
    cell because a layer above covers it, show one line that names that layer. The same line serves painting under a
    covering layer. "Remove from layer" is only useful with something below; build it with the generated layers, because
    the owner's rule that erased hand work shows the generated ground again (`editor-generator.md:176`) needs it then.

16. **[minor] editor-layers.md:157, 166-168 — two facts about the panel.** Letter keys do fire while a new field has
    focus: `SideColumn::textFocus` asks only the shown page (`src/game/src/editor/side_column.hpp:81-84`) and the screen
    removes keys only then (`editor_screen.cpp:309-310`). Fix: include the layers box in `textFocus`, and send it the
    text keys when its field has focus (`side_column.cpp:180-182`). Two documents need the new decision in the ADR's
    change: "one floating box" (`docs/design/editor.md:427-429, 480`) and stacks stored as `editor.*` map layers
    (`editor-generator.md:200-202`).

## Speed and undo

- **Painting** touches a bounded number of cells whatever the map size, so the largest map changes little: the cost is
  cells times visible layers. The existing map-wide relabel at stroke end (24 ms at 1024) stays the larger part.
- **Hide, delete, reorder, undo of a layer step** compose at most the whole map: about 2 million cells times the layers,
  plus 20 ms for the renderer and 24 ms for passability. This may exceed 33 ms at 1024, which is acceptable for a click.
  Compose only the chunks that differ between the two stacks; do not add a cache before a measurement.
- With entities outside layers, no layer operation sends entity deltas or risks a display world rebuild (4.7 s at 1024).
- The editor offers maps up to 256 today, a sixteenth of these sizes.

## What to pin with tests

Nothing here comes from the original's numbers; the reference is today's editor. Pin: every existing brush, resize and
history test unchanged on one layer; every installed map split into one layer and composed gives the same bytes in all
fields of the layer file, `ground`, `target`, `deposit`, `mineSite` and `look` included (`[slow]`, at the phase end); the
sequences of findings 1, 5 and 14; `.kredit` round trip, mismatch and the two-file tie; `replaceGenerated` with fewer
players, undone and redone.

An imported map may hold rock as the ground under its rock and a `target` that differs from the height on plain ground:
the reader checks neither. If the round trip finds such vertices, the ground channel must keep the rock value (only a
ground from a lower layer is made plain, as line 87 says), and the difference between target and height is stored as the
surface height.

## Slices

Sizes are estimates, lines read/write.

| # | Slice | R/W | The player sees |
|---|---|---|---|
| 1 | Layer content, stack, composer, splitting a flat map; tests | 900/700 | nothing |
| 2 | `Stroke`, preview, history and resize write one manual layer over the base; new map base; measure | 1900/850 | nothing |
| 3 | `.kredit` save and load, set aside on mismatch | 800/400 | nothing |
| 4 | Layers box with everything: add, delete, rename, hide, up, down; fixed "Buildings and units" row; overlays rename and keys | 900/550 | complete manual layers |
| 5 | `replaceGenerated`, generated rows, hiding of a full layer, Remove from layer; the generator writes layers | 700/400 | generated layers below |

Together about 5200/2900 against 8500/4350, and manual layers are finished after slice 4. Slice 5 needs the generator's
prototype; the prototype needs none of these. Later, each on its own: mask layers, houses and units in layers (if
wanted), merge and duplicate, lock and highlight.

## Owner questions

**Real choices:**

| Question | Recommendation |
|---|---|
| Do houses, units, fields and roads belong to layers now? (new, replaces Q6 and Q7) | No: one set for the whole map, always shown; layers hold the landscape. Can be added later |
| Q5: how does erasing work? | Agree with the note: erasers empty the spot; Remove from layer brings back what is below |
| What happens to an existing map when the generator runs on it? (also OQ-14) | Its landscape stays as a hidden layer that one click brings back |

**Obvious, take without asking and list in the report:** Q1 (the owner already says "nakładki"), Q2, Q3 (placing
included), Q4, Q8, Q9. **Q12:** take the names, but show "roads and buildings" only once the generator writes something
there; an empty row explains nothing. **Dropped:** Q10, where the recommendation is wrong: old relief returning under a
new mountain comes from leftover data (finding 1), and today's behaviour is simpler and already tested. **Later, with
mask layers:** Q11; the recommendation is sound.
