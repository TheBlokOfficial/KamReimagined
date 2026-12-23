# ADR-0060: Layers in the map editor

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** user (see [contract](../../.claude/heliotrop/contract.md), section User decisions)

## Context

A map is to be generated and then finished by hand, and a new generator run must not take the hand work with it. The
editor therefore needs layers. The game, the network map check and older builds read the map as it is today, the largest
maps must stay responsive under the brush, and masks and rebuilt passes come later. Detail:
[editor-layers.md](../design/editor-layers.md).

## Decision

**The stack**, bottom to top: a base (ground and height under everything, not listed), fixed generated slots owned by
the generator, and any number of manual layers that can be added, deleted, renamed, hidden and reordered. A hidden layer
is not played.

**Layers hold the landscape**: ground, mountain cover, heights, trees and objects, deposits and tile pictures. Houses,
units, groups, fields, roads and dug earth are one set for the whole map, always shown, like players and starts.

**Unset differs from empty.** Erasers make a spot empty; a separate "Remove from layer" tool unsets it, so what lies
below returns. Ground and mountain are separate channels, as are ground height and surface height, so `ground` and
`target` come out of the stack and not out of painting order. Manual heights are differences from below, except those of
the constant-height brush.

**One composer derives the flat map** in the document. It is what the game, renderer, checks and tool reads keep using;
only landscape writes go to a layer. Relative brushes act on the visible height and write to the selected layer.

**The stack lives in a third file, `<name>.kredit`,** beside an unchanged `.krmap` and `.krlayers`. When the two
disagree, the flat map wins and the stack is set aside, not deleted. A map without the file opens as one layer.

**Undo** holds the stack before and after a step; layers are immutable chunks shared between steps.

**A generator run on a map without generated layers** hides the layer that holds its landscape and adds an empty one on
top, so one click brings the old landscape back.

## Alternatives considered

- Houses and units in layers now → removal, overlaps, ownership of hidden layers and selection by layer would about
  double the work, for no case of the first step. The model admits them later as lists per layer.
- One kind per vertex with ground found below → a mountain painted on the only layer loses the ground under it.
- Brushes patching the flat map themselves → two copies of each rule that drift apart.
- Per-cell undo of flat map and layers → two mechanisms, and separate records for layer operations.
- The stack inside the map files → the map hash changes with editor-only edits, unknown parts must be kept, and older
  builds refuse the map.
- A separate project file that exports a map → a second thing to save and lose.

## Consequences

- The game reads exactly what it read before; copying a map without `.kredit` loses only the layers.
- A player can hide a forest or a mountain, but not a house or a road.
- A layer operation on the largest maps may exceed the edit budget of a brush stroke; composition time is unmeasured.
- The editor gets a second floating box, the overlays box is renamed Overlays and frees the name Layers, which changes
  the single floating box of [editor.md](../design/editor.md#the-floating-box).
- Changes the layer contents and the stack's place in [editor-generator.md](../design/editor-generator.md).
- Mask layers later add a source to a manual layer; composer, file layout and game need nothing new.
