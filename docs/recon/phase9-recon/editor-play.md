# editor-play (slice g)

**Goal.** Quick play in the editor runs the saved map single-player; every end, Restart and Load stay with the editor;
loading and errors show on the editor; "Return to MapEd" exists in that match.
**Depends on.** [editor-page](editor-page.md), [match-launcher](match-launcher.md). Line numbers are of `4f8a3d99`.
**Design.** [screen-contract.md](../../design/screen-contract.md) sections 5 and 8;
[editor-navigation.md](../../research/kam-remake/editor-navigation.md) Q7.
**Size.** read ~900 / write ~350.

## Files to change

`transition.hpp`, `screen_flow.cpp`, `editor_screen.hpp/.cpp`, `match_screen.cpp`,
`src/game/include/kr/game/panel_ui.hpp`, `panel_ui.cpp`, `screen_flow_test.cpp`, `panel_ui_test.cpp`.

## Public signatures

```cpp
// transition.hpp: Kind gains PlayMap; uses `request`
[[nodiscard]] static Transition playMap(content::MatchRequest request);
// panel_ui.hpp
inline constexpr std::uint32_t kReturnToEditorText = 1050;
void setEditorMatch(bool editorMatch);   // shows "Return to MapEd" on the quit page and the results panel
// ResultsChoice and the quit page's action gain ReturnToEditor
```

## Call sites

| Where | Change |
|---|---|
| `panel_ui.cpp:144-145` | add the button to `m_quitRoot`, hidden |
| `panel_ui.cpp:278-286, 362-366` | add the results button, hidden |
| `panel_ui.cpp:1163-1170` | report the click; find the quit page's `m_quitYes` handler by name |
| `match_screen.cpp:167-176` (`onEnter` after slice a) | `setEditorMatch(origin() == MatchOrigin::Editor)` |
| `match_screen.cpp:598-615` and `617-637` | `MenuChoice::ReturnToEditor` and `ResultsChoice::ReturnToEditor` both set `m_ended = MatchResult::Quit` |

## Widgets

| Widget | Type | Text | Font, colour, align, margins | x, y, w, h |
|---|---|---|---|---|
| Quit page | the panel's `addButton` as `m_quitBack` | 1050 | as `m_quitBack` | y = `kQuitBackY + ui::kSidePageButtonStep`; x, w, h as it |
| Results | `addMenuButton` in `m_resultsLayout` | 1050 | as `m_resultsBack` | 30, 570 (`kResultsContinueY`), 280, `kMenuButtonHeight` |

No new sprite. An editor match has no Continue button, so the results slot is free. If a widget at the quit page's y
exists, move down one step.

## Steps

1. `EditorScreen`: Quick play button (`addMenuButton`, TX 1076, 402, 400, 220, 30), enabled only when
   `source.mapPath` is not empty. It returns `playMap({.mapPath = source.mapPath, .seed = 0})`.
2. `ScreenFlow`: `PlayMap` queues `FromMap{request, MatchOrigin::Editor, {}}` and calls `top().showLoading()`; `None`
   launches; failure calls `showLaunchError` on the editor, with no `leaveLobby` and no pop.
3. For an `Editor` match: `setCampaign(false)`; `EndMatch` pops only; Restart reruns the request and Load launches
   `FromSave{path, Editor}`, both with the editor's loading view; a launch error lands on the editor. A campaign save
   loaded there still records its win.
4. The `Editor` results Back pops like every other end.

## Tests (no GL)

`screen_flow_test`: `PlayMap` launches over the editor; win, loss, quit all pop to the same editor object; Restart and
Load keep `Editor`; failed `PlayMap` and failed Restart show the error on the editor. `panel_ui_test` (existing
harness): the two buttons are visible only after `setEditorMatch(true)`.

## Done when

Green; by hand: load a shipped map, Quick play, finish by each route, Restart, sidebar Load, open a broken map.
