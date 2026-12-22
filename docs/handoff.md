# Session 211 handover: editor designed, code next

**In flight.** Nothing; no unmerged work. The designs [editor.md](design/editor.md), [map-format.md](design/map-format.md)
and [gizmo.md](design/gizmo.md) are written but not reviewed and have no ADRs (queue item 21).

**Traps.**

- Pace: a fresh 5-hour budget and no hurry; work steadily and efficiently, without a crowd of agents. The weekly limit
  (87% on 22 December, resets on 24 December at 21:00) may end sooner than the 5 hours.
- The designs contradict each other or older notes; the review settles these:
  - where mine sites are derived: `content` (editor and format notes) or `sim` on every kind change (`edit-gaps.md`);
  - Try from a scratch copy (editor note) or only a saved map, and Resize in the menu ([screen-contract.md](design/screen-contract.md) section 8);
  - S1 waits for F1, F2 and F5, so nothing of the editor shows in the game for five slices: look for a shorter path;
  - rebuilding the display world on every undo is unmeasured on large maps.
- `skirmish-ai.md` and the generator research are material for phases 11 and 12, which the owner has not discussed.
  Now only the editor.

**Open decisions.** Ask in the chat, self-contained:

- Mined mountain: should the ground sink gradually toward a height set in the map (recommended), which looks slightly
  different from Remake, or as Remake does it? Blocks F6 only.
- After mined coal: show the ground painted under it (recommended), dirt on Remake maps. Blocks F6 only.

Map texts: one plain text with optional English and Polish, decided without the owner; tell them.

**Start with.** Show the owner, in Polish, the three function lists of [editor.md](design/editor.md#user-and-scope)
(planned, put off, rejected), which they asked for; then queue item 21, then F1, F7 and G1 in parallel. The owner's
screenshots of Remake's editor are in `screenshots/remake-editor/` on this computer, described in
[editor-panels.md](research/kam-remake/editor-panels.md).
