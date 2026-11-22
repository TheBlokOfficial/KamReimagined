# 2026-11-14: session 95, economy G4 implementation 4

## Scope

G4 slice 10 of the roadmap queue ([ADR-0020](../../../decisions/0020-economy-g4.md)): single-unit selection and a minimal
unit panel with the condition bar (C5).

## Done

- **Slice 10** (`0d322b6`, merge `898ca78`): a left click on an own citizen (unit kind Citizen) selects it alone
  (`isSelectableCitizen` in `unit_pick`, `GameInput::m_unit`). Group, house and unit selections exclude each other;
  the unit is dropped on a tab click, opening the build menu, death or when no longer pickable. The panel reuses the
  group page: `GroupPanelModel::showArmy = false` hides the army buttons, activity text, stack and count, leaving the
  flag, name, scroll, "Condition" label and bar (condition / `maxCondition`). `unitPanelModel` in `group_panel.cpp`
  fills it, and `showSelection` passes it to `PanelUi::showGroup`, so page exclusion and the flag clock are unchanged.

## Decisions

- Orchestrator: reuse the group page with a flag instead of a new `ui/unit_panel` class; Remake's unit panel without
  the dismiss button has the same boxes.
- Orchestrator: skipped the dismiss button, activity text, civilian description and camera-centre click on the scroll.
  Warriors without a group stay unselectable; a selected citizen gets no highlight.

## Next steps

1. Owner's in-game check: the unit panel (click a serf, worker or recruit), plus the open checks in the roadmap.
2. Slice 11 (recruits enter the barracks). Run a mapping slice first, per the contract.

## State

- Branch `main` at `898ca78`, pushed; quick suite 1033/1033 (in the implementer's worktree build).
- Not reviewed: `c45fb84..main`, about 21k added lines in `src`.
