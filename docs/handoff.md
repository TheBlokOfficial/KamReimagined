# Handover: thin generator structure with the meadow, then groves, then stone

Resume phrase: "generator: konstrukcja".

**Start with.** 11.8: a short design note of the structure, `reviewer` in direction mode, half a page for the owner. Code only
after the owner's yes. The owner's decisions are in [direction.md](direction.md).

**Structure, proposed to the owner in outline and to be challenged by the review.** Ordered steps, each its own source of
randomness (adding one leaves the others unchanged), each can be switched off; numbers in a data file; one command that
pictures an element beside a hand-made map. Five generator cores were designed and thrown away before, so build only what the
meadow needs. The guide is `src/mapgen/CLAUDE.md`: at most about 60 lines, only how to add an element (steps, what a step may
change, how to check, traps met), no ideas or history; written with the code. `documents.md` needs a row for it.

**Meadow.** Recipe and parameters: `screenshots/generator/relief-background-3/` (`README.md`, `relief3.py`; git-ignored,
Python, to be rewritten in C++). Wanted when it enters the code: a stronger contrast between calm and lively patches (ours is
too even, and small hollows get lost on lively ground). Small oddities (2-4 vertices, houses still fit) go everywhere,
aggressive ones never near starts. Lay grass in patches as hand-made maps do: tiles drawn one by one show as a lattice.

**Grove.** Proposed: its own operation "plant a grove here" (shape, density falling to the edge, young trees at the rim,
clearings), usable by the editor later, not built on `TreeBrush`, which strews evenly over its area. The owner finds the
editor's forest brush lacking intensity and tree age; `terrain_page.cpp` has five densities and five ages, so check whether
the panel shows them. Editor work is separate.

**Stone, checked in the code.** The map keeps the ground kind and ground height under a mountain apart from the mountain's own
height (`mapdoc/layers.hpp`), and mining lowers stone to that ground and uncovers its kind (`sim/stone_dig.cpp`,
ADR-0058, ADR-0059). So the meadow is written as ground and rock on top of it. Stone borders exist only for grass, coast sand,
dirt and snow. The owner: sizes from small decorative rocks to large starting ones; no level front needed. Iron and gold differ:
they need a gentler front where a mine fits. Proposed, not confirmed: stone alone first, ore mountains as a later element
that shares the shape.

**Open.** Propose to the owner which old generator documents to delete (ADR-0061 to 0063, `design/generator-*`,
`design/map-generator.md`). "Gotowe, gdy" in `direction.md` is an unconfirmed assumption. The owner has not yet looked at
mountains, water and snow under the corrected ground light.

**Traps.** Matching averages did not mean a matching look: judge by lit pictures beside a hand-made map. The owner does not
want height pictures or whole-map views. `heliotrop:researcher` has no shell. The installed Python has no numpy or Pillow.
