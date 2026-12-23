# Editor layers

Design note, 2026-12-23. A basic layer system in the map editor (queue 11.5). Sources:
[layers recon](../recon/generator-recon/layers.md), [editor-generator.md](editor-generator.md#in-the-editor),
[map-format.md](map-format.md); the editor itself is in [editor.md](editor.md). The generator is designed in its own
note. Decided in [ADR-0060](../decisions/0060-editor-layers.md).

## Shape

**The stack**, bottom to top: the base, the generated layers, the manual layers. Layers hold the **landscape**: ground,
heights, trees and objects, deposits and tile pictures. Houses, units, groups, fields, roads and dug earth belong to the
whole map, like players and starts, and always lie on top. The document's `sim::Terrain` stays what it is today,
the flat map, but its landscape is derived from the stack by one composer. Game, preview, display world, renderer, map
check and every tool's reads keep using the flat map; only landscape writes move to a layer.

- **Base:** a kind and a height per vertex, not listed in the panel. A new map puts its grass and random relief here, so
  its manual layer starts empty and generated layers show through.
- **Generated layers:** fixed slots owned by the generator, absent on a hand-made map: ground, water, mountains and
  deposits, forests, bottom up. They can be hidden, not painted, deleted or reordered.
- **Manual layers:** any number, at least one; add, delete, rename, hide, reorder; brushes write the selected one. The
  file reader caps the count at 64.
- A map without a stored stack (ours or Remake's) opens with its landscape in one manual layer, marked **full**, over a
  flat grass base.
- A hidden layer is not played: the composer skips it.

## What a layer stores

Every channel has an **unset** state (the layer says nothing, lower layers show), distinct from any value.

| Channel | Cell | Values besides unset |
|---|---|---|
| ground | vertex | a terrain kind |
| cover | vertex | none, or a mountain kind or coal |
| ground height | vertex | a difference, or a constant |
| surface height | vertex | a difference, or a constant (the mountain above its ground) |
| object | tile | empty, or an object |
| style | tile | the chosen turn or plain picture |
| deposit | tile | empty, or a deposit |
| picture | tile | `tileBase`, saved `look`, mine site, and the 4 corner kinds they were made for |

**Ground and cover, variants.** (a) One kind per vertex, ground found only in lower layers: painting a mountain on the
only layer loses the sand under it. (b) One kind plus "what it replaced": the value depends on painting order.
(c) Two channels. **Chosen (c):** painting a ground kind writes ground and sets cover to none; painting a mountain or
coal writes cover only, so the ground under it is this layer's, else whatever lies below, and follows a regenerated
ground.

**Height, variants.** (a) One height per layer with `target` beside it: two values that can disagree. (b) Ground and
surface height. **Chosen (b):** the height brush writes surface height on a mountain vertex and ground height elsewhere,
as `Stroke::setHeight` treats `target` today.

**Folding.** A layer's surface value must not outlive its mountain: it would add to, or cancel, later height edits on
plain ground. Before a layer writes a ground kind or coal, or a ground height on a vertex whose composite kind is no
mountain, its surface value is folded into its ground value and unset: a difference is added to the ground value (alone
it becomes a ground difference), a constant becomes the ground constant. The constant brush on ground sets the ground
constant and unsets the surface. Folding does not change the visible height, and a repainted mountain starts from the
ground it finds.

**Storage, variants.** (a) A record of brush operations replayed: slow and fragile. (b) Dense arrays per layer: about
15-20 MB a layer at 1024. (c) Sparse 32x32 chunks, immutable and shared (copy on write). **Chosen (c)** with two chunk
types: the landscape channels (about 9 KB, estimate) and the pictures, which only imported maps and generated single
tiles need. A stack is a list of pointers to immutable layers, so a change copies only the changed layer's chunk table.

**Outside layers,** besides the entities and roads: players, teams, alliances, colours, default human, reveals, fog,
locks, unlock rules, goals, computer settings, texts, flags, map size and the imported `lookKinds` grid.

**Erasing.** The erasers of today (objects, trees, deposits) mean "nothing here": they write empty in the selected
layer when something below would otherwise show, else unset. **Remove from layer**, a new tool that comes with the
generated layers, unsets every channel of the selected layer under the brush, so what lies below returns. Erasers of
houses, roads and fields work as today.

## Composition

**Variants.** (a) Brushes write the layer and patch the flat map themselves: two copies of each rule that drift apart.
(b) One composer. **Chosen (b).** A cache of "everything below" waits until a measurement asks for it. The units are
`composeVertex` and `composeTile` in `mapdoc`. A landscape write calls them **at once**, because brushes read their own
writes within one sample (height ticks, roughening, tree spacing): a kind write composes its vertex, then the tiles
around it. The rectangle composer used by undo, layer operations and replacement loops over them, all
vertices first, then tiles, and returns the `Change`. Together they are the only writers of the flat landscape and hide
the write-order traps: mine sites derived after the corners, ground and target always set, journals cleared, only
differing bytes written. `kindBefore` stays the flat kind before the stroke. Writers are per channel, so painting a
deposit does not copy the tile's object into the layer.

Per vertex, bottom-up over visible layers:

- `ground` and `cover` each take the topmost set value. The kind is the cover where the cover is a kind, else the
  ground (a cover may hold a plain kind: on some maps the ground differs under plain kinds and digging uncovers it); transitions come from this flat result alone.
- Two sums, G (ground) and H (surface): a ground difference adds to both, a ground constant sets both, a surface
  difference adds to H, a surface constant sets H. Each step is clamped to 0..255.
- `height` = H. `target` = G under a mountain kind, and where the layer that gave the kind holds a surface value of its
  own (only a split imported map can); else H.
- Under a cover `ground` is the ground value, made plain (`plainGround`) only when it comes from a layer below the
  cover's; else it is the kind.

Per tile: object, style and deposit take the topmost set value. A picture applies only while the composite corner kinds
equal those it was made for; otherwise the tile has no override or saved look and its mine site is derived. Style has
no such condition, so a river's banks keep their turn when land is painted beside them. A deposit stays on ground that
no longer carries it, and a new map check line, "ore on other ground", reports it; painting another ground still
removes ore, by writing empty as the kind brush does today.

**Against the map-wide content,** what no longer fits (a house on water, a tree on a road) stays and the map check
reports it.

- The composer never writes `overlay` or `roadOwner`. On a field tile it leaves the object and saved picture to the
  field, whose stage decides the crop. Inside a house plan it shows no object, so unhiding a forest cannot put a tree
  in a house.
- Clearing by a new house, road or field writes empty into the topmost visible layer that holds the object; flattening
  writes height differences to the selected layer. Placing is refused, like painting, while that layer is hidden.

**Cost.** Painting touches a bounded number of cells, times the visible layers; the map-wide relabel at stroke end
(24 ms at 1024) stays the larger part. Hide, delete, reorder and their undo compose only the chunks that differ between
the two stacks, at most about 2 million cells times the layers at 1024, plus about 20 ms of renderer and 24 ms of
passability: possibly over the 33 ms budget, fine for a click. Slice 2 measures the 33x33 height brush, 10 ticks, 8 layers.

## Brushes on a covered layer

Smooth, flatten and roughen need a current height. **Variants.** (a) The visible height, difference written to the
selected layer. (b) The height as if the layers above were hidden: the player smooths something they cannot see.
**Chosen (a):** the change seen equals the change made.
- A vertex is pinned, and skipped by every relative brush, when a layer above holds a constant or clamps so that the
  visible height would not move; else differences pile up unseen.
- Before adding, the writer replaces a stored difference by the one in effect (the clamped height after the layer minus
  the height before it), so clamping leaves no dead range.
- The constant brush writes a constant; the other brushes add to a constant the selected layer already holds.

Level pick, object pick, the mask option and placement checks also read the flat map. A brush records its value in the
layer even where the flat map already shows it. When a press changes no visible cell because a layer above covers it,
one line names that layer, for painting and erasing alike. A hidden layer cannot be painted; the tool says so.

## Undo

**Variants.** (a) Per-cell before and after of flat map and layers: two mechanisms. (b) Per-cell diffs of layers plus
records for layer operations. (c) Each step holds the stack before and after. **Chosen (c):** strokes, layer
operations, replacement and resize share it, and the flat landscape is recomposed on replay, never stored.

- A step also keeps what is outside layers as today: the `Entities` snapshot and, per tile, road, dug earth and field
  bytes. Replay restores these first, then composes.
- A step counts the bytes of the chunks and tables that differ between its two stacks; the 500-step and 256 MB limits
  stay.
- A step that only renames, hides or reorders counts and marks the map unsaved; `endStroke` must not drop it.
- A whole-map change of the same size returns a `Change` with the full terrain rectangle and all mask bits. `rebuild`
  without a rectangle is never returned: the screen would skip the renderer. Resize keeps `resized` and resizes the
  base and every layer as `resizedMap` does the map.
- The hover preview (paint and cancel) restores chunk pointers and recomposes the rectangle.

## File

**Variants.** (a) The stack inside `.krlayers` and the JSON: unknown parts must be skipped and kept, `mapContentHash`
needs an exception, and older builds refuse the map. (b) A third file, `<name>.kredit`, beside the unchanged pair.
(c) A separate project that exports a map: a second thing to save and lose. **Chosen (b).** Matches, the map list, the
network hash, Try and older builds read what they read today. Rename and delete already take every `<name>.*` file.

- **Content:** header and version, size, the base; per layer its kind (generated slot or manual), name, hidden and full
  flags, a **source** record (type, length, bytes; 0 for plain) and chunks (zlib); the last run's start entities, and
  its seed and parameters as bytes the editor does not interpret. Read by `mapdoc`, not by `loadMapFile`.
- **Untrusted input:** file at most 64 MB, all unpacked chunks at most 256 MB, checked before allocating, every value
  checked as in the pair. A save over the limit is reported; the reader treats such a file as corrupt.
- **Disagreement.** The file stores the `layersHash` of the `.krmap` it was saved with. A different one (hand edit,
  older build), a newer version or a corrupt file: the flat map wins, the editor says so and opens it as one full layer,
  and the old `.kredit` is renamed to `.kredit.old` on the next save. A missing file loses nothing from play.
- **Saving**, under a new name too, writes `.kredit.new` before the pair and renames it after. The reader prefers a
  `.kredit.new` that parses and matches, since two stacks can give the same flat map. A failed pair write deletes the
  `.new`; a matching one left by an earlier stop takes the final name before writing, as `writeKrMap` does with layers.

## Panel

The overlays box, called Layers today, becomes **Overlays** ("Nakładki", key O); the new one is **Layers** ("Warstwy",
key L). Identifiers and the settings key `editor.layers` follow the rename.

**Placement, variants.** (a) A page of the left panel: it would replace the tool in use. (b) A section of the overlays
box: `gizmo::TogglePanel` is bound to the gizmo registry. (c) A second floating box, below the overlays box when both
are open. **Chosen (c):** closed by default, opened by L or a foot button with an existing GUI sprite (`TODO` pick it).
With more than one manual layer, the selected layer's name shows over the map under the map's name. This replaces the
single floating box of [editor.md](editor.md#the-floating-box).

**Contents**, existing widgets only:

- A `ui::ColumnList`, topmost first: a visibility action cell (checkbox sprite) and the name. A fixed top row,
  "Buildings and units", has no checkbox. Generated rows are grey. The selected manual row is the layer painted on.
- Buttons: Add (above the selected one, selects it), Delete (no confirmation, undoable; disabled for the last manual
  layer), Up, Down.
- A text field with the selected layer's name; Enter renames. No drag reorder and no in-cell editing, so no new widget
  type. Letter keys fire today unless the shown page has text focus, so `SideColumn::textFocus` includes this box and
  sends it the text keys.
- A map opens with the top manual layer selected; the selection and the box's open state are not part of the map.

## Generator interface

`mapdoc` publishes the layer content type and its writers. The generator fills a **generated set**: one content per
slot, players with starts and teams, start entities, seed and parameters. Mountains are cover plus surface height and
the bottom slot's heights are constants, so `ground` and `target` need no guess. The composer is public, so a pass can
read the composite of the slots below. `EditorDocument::replaceGenerated` takes the set as one undo step:

- Slots are swapped, hidden flags carry over, the base and manual layers stay. A new size resizes them.
- On a stack without generated layers, `full` layers are hidden and an empty manual layer is added and selected:
  one click shows the old landscape again. Houses stay, and the map check reports those that no longer fit.
- Players: the run sets start and team of those it generates. Existing players keep colour, computer settings, locks
  and goals; new ones are added as `addPlayer` does. Teams are recomputed (`teamsOfAlliances`).
- Start entities go into the map's ordinary lists, and the stack keeps a copy. The next run removes those still equal to
  the copy; a moved or edited one is the player's and stays. A new one that would overlap is not placed and is reported.
- A surplus player goes, highest number first, only if they own nothing after that removal; else they stay and are
  reported.

## Left for later

**Mask layers by hand.** A manual layer later gets a source: a painted 0-255 mask per vertex, a seed and a component
id. Its stored content is generated from the source, so composer, file and game need nothing new. A build that does not
know a source type keeps the bytes, writes them back and treats the layer as plain. For brushing on such a layer the
proposal is to refuse and offer "make plain", which keeps the content and drops the source; hand work belongs on a plain
layer above. Keeping hand edits inside it would strand them on a new seed.

Also later: houses and units in layers (lists per layer and an optional section of the file), lock, contribution
highlight, merge and duplicate, a brush page for single tiles.

## Tests

- **No change on one layer:** every existing brush, resize and history test passes unchanged; every installed map split
  and composed gives the same bytes in all layer-file fields (`[slow]`, at the phase end). Imported maps may hold rock
  as ground under rock, or a `target` off the height on plain ground, which the split must keep.
- **Composition:** folding (a raised mountain painted over, then the constant brush; then raise; coal over a mountain);
  clamped differences; a pinned vertex; a water style after sand on the bank's outer corners; hidden equals deleted.
- **Save and load:** `.kredit` round trip; pair byte-identical with and without it; mismatch and corrupt files open as
  one layer; the choice between `.kredit` and `.kredit.new`.
- **Undo:** stroke, each layer operation, and `replaceGenerated` with fewer players, undone and redone.

## Risks

`Stroke` changes from writing terrain to writing a layer, and the one-layer tests are the check that nothing moved. A
vertex pinned from above stays unflattened under a new house. Time, chunk memory and `.kredit` size are unmeasured.

## Slices

Each leaves main green. Slices 1 to 3 change nothing visible: the box appears only when everything a layer holds works
and is saved, else hiding would miss content and saving would lose it. Sizes are estimates, lines read/write.

| # | Slice | R/W |
|---|---|---|
| 1 | Layer content, stack, composer, splitting a flat map; tests | 900/700 |
| 2 | `Stroke`, preview, history and resize write one manual layer over the base; new map base; measure | 1900/850 |
| 3 | `.kredit` save and load, set aside on mismatch | 800/400 |
| 4 | Layers box: add, delete, rename, hide, up, down; "Buildings and units" row; overlays rename and keys | 900/550 |
| 5 | `replaceGenerated`, generated rows, hiding of full layers, Remove from layer; the generator writes layers | 700/400 |

Manual layers are complete after slice 4. Slice 5 needs the generator's prototype, which needs none of these.
