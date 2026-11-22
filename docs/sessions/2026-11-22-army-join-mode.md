# 2026-11-22: session 124, army join mode

## Done

- **Join mode, part a** (`8daba7f`): Join button enabled when the group accepts orders; Join or L enters
  `GameInput::m_joining`; the army panel shows the join page (text 166 "Select|group", Cancel text 167) in place of
  the buttons, stack and count. A left click on an own warrior in another group of the same group type
  (`joinTargetFor` in `unit_pick`) enqueues `OrderGroupLink` and selects the target at once, because the source dies
  next tick. Shift keeps the mode, an invalid target leaves it on. Losing or changing the selection clears it.
  `GroupSplit` gained `single`, `m_singleSplitPending` is gone (events are neither saved nor hashed, no save bump).
- **Join mode, part b** (`efc58a6`): cursors `JoinYes` (rxGui 460) and `JoinNo` (450) over the map while joining;
  Esc, RMB and the group entering a fight end the mode; army hotkeys and march orders are blocked in it; the page
  shows in the same frame as the press.
- ADR-0010 deferred list updated. Code map `docs/design/army-fidelity-recon/join-mode-map.md` (pinned).

## Decisions (orchestrator)

- Cursor hotspot X of 22 for both join cursors follows from the sprites' pivot (-22) in the real `GUI.rxx`, the same
  rule as the other rows of the cursor test.
- The join cursor is set only over the map; the side panel keeps the normal cursor.

## Next

Army work is done; the owner checks it in game (roadmap, "Czeka na właściciela"). Next is the phase 4 research.
