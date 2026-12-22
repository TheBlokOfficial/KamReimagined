# Session 216 handover: the editor now shares the match's view; its shared menu comes next

**In flight.** No branch is open and the slots are free.

**What the owner decided about the editor.** The editor is the match with the simulation standing still, plus tools: it
gets its own version of something the match already has only with the owner's consent
([editor.md](design/editor.md#decisions)). Put this rule in every editor brief. It is a plain set of tools: no resource
counts, no advice, no comparison of players. A layer or readout that only repeats what a tool shows anyway goes: steepness,
connected areas and mine sites were removed for this. The player squares stay under the minimap on every tab, because the
chosen player is the core of the navigation; the sword ornament of the match's panel does not come back for the same reason.

**Working with the owner.** Pictures composed from sprites only where there is something to choose from; a change the owner
describes exactly is coded at once and shown as a real frame. Status and pictures go into the conversation (SendUserFile),
because the owner often reads on the phone.

**Traps.**

- No tool brings the editor into a chosen state for a capture; each agent wrote and removed a temporary patch. A small start
  option for the tab, tool and pointer would pay off before B1.
- Measure build times only while no other agent builds; the times under load in the first diagnosis were useless.
- After the change of the build setup each old build folder relinks once and recompiles its tests.
- Parallel slices conflict in `CHANGELOG.md`, `ui_texts.json` and `editor-panel.md`; when both sides are kept, look for an
  older version of a changed line.
- The lobby has 12 places, a map may have 24 players. A player added in the editor has no computer settings, so nobody plays
  it in a test match until phase 12.
- A match started with `--map` gives the human the map's default player even where every player is a computer, so such a run
  is no longer computers only.
- The runs over every installed map are hidden behind `[all-maps]` (15 minutes); run them after a change of the map format.

**Material for pictures** is untracked in `.claude/heliotrop/returns/`; never stage it, it holds game sprites.
`panel-mock/` has the scripts that compose the panel, `panel-b8-players.png` an outline of the Town page with the house
grid (its player squares are in the rejected place), `panel-c4-town-units.png` the Units page. The `s216-*.md` notes there
are used up, except `s216-height-brush-kinds.md`, part C, which holds the facts for the talk about terrain kinds.

**Open decisions.** Ask together with the first message:

1. "Test mapy" is in the foot on every tab. Leave it there and out of the menu (recommended), or in both?
2. Terrain kinds (B-110 in the [backlog](backlog.md)): the owner put it aside for a talk.

**Start with.** C1, the menu page shared with the match, and beside it the map of K1 (splitting the headers), so that later
slices build faster. Pictures of the Units page (B2) can be made meanwhile.
