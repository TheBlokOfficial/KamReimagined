# 2026-11-10: session 80, engine layer assessment

## Scope

Whether the project lacks generic engine-style infrastructure (UI framework, app loop, object model) and whether
building one would speed development. Three read-only code and history surveys, no code changes.

## Findings

- **Generic and strong:** `sim` pools with generational ids, the command queue and codec, save/load/hash/schema through
  one `visit` per type, `FixedStepLoop`, the scenario runner (ADR-0017), the instanced world sprite batch.
- **Only a seed:** `ui::UiTree` (flat `Control` with a kind enum, hit-test, click capture, text layout, draw list)
  serves the side panel only. No layout containers, screen stack, focus, text input, data binding or data-file layouts;
  boxes are `constexpr` pixels in four files. No app state machine: `runApplication` starts the session directly, and
  the frame order is hard-wired in `Application::run` (`src/game/src/application.cpp`).
- **Duplication in UI:** `addIcon` (`house_panel.cpp`, `build_panel.cpp`), `hintWithKey` (`army_panel.cpp`,
  `build_panel.cpp`), `kPlayerFlagHintText` twice, parallel `ui::FontId`/`game::UiFont` and two `UiAssets` structs,
  the page pattern re-written in each of three panel classes, `addLabel` followed by a separate align line ~8 times.
- **Where time went in G2:** sim fidelity and determinism, render dirty flags and agent reading cost; UI fixes were
  small pixel matches to Remake. UI plus its game glue is ~3100 of ~45000 lines.

## Conclusion

No general engine. Extract shared pieces at the third use, timed to the work ahead. Slices S1 (UI toolkit) and S2
(named frame phases) are in the roadmap section on the UI layer and app loop; the app state machine, UI layouts in data
and the `World` split with `isStore` capability flags are in the backlog under Infrastructure, each with its trigger.

## Next steps

1. S1 and S2 from the roadmap, before G3 research. S2 starts from the session 79 change that added
   `GameInput::afterTicks` after the ticks, and updates the frame order stated in ADR-0010.
2. Then G3 research and design.
