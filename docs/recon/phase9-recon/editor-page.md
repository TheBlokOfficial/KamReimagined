# editor-page (slice d)

**Goal.** In developer mode the Map Editor button opens a placeholder page; New or Load opens a placeholder
`EditorScreen`; Quit returns to that page. Otherwise the button stays disabled.
**Depends on.** [screen-flow](screen-flow.md). Line numbers are of `4f8a3d99`.
**Design.** [screen-contract.md](../../design/screen-contract.md) section 8;
[editor-navigation.md](../../research/kam-remake/editor-navigation.md) Q1-Q3.
**Size.** read ~900 / write ~650.

## Files to change

New: `src/menu/include/kr/menu/map_editor_page.hpp`, `src/menu/src/map_editor_page.cpp`,
`src/game/src/editor_screen.hpp/.cpp`. Changed: `main_page.hpp/.cpp`, `menu.hpp/.cpp`, the `MenuRequest` header
(search `MenuRequest` under `src/menu/include`), `navigation.hpp/.cpp`, both module `CMakeLists.txt`,
`transition.hpp`, `screen_flow.hpp/.cpp`, `shell.hpp/.cpp`, `game_ui.hpp/.cpp`, `tests/menu/navigation_test.cpp`,
`tests/game/screen_flow_test.cpp`.

## Public signatures

```cpp
// menu (next to MenuRequest)
struct EditorSource {
    std::filesystem::path mapPath;   // empty: a new map of width x height tiles
    bool multiplayer = false;        // the list the file came from
    int width = 64;
    int height = 64;
};
// MenuRequest::Kind gains OpenEditor; MenuRequest gains `EditorSource editor;`
enum class MapEditorAction : std::uint8_t { None, Create, Load, Back };
class MapEditorPage {
public:
    MapEditorPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                  const content::MapCatalog& maps, const content::MapCatalog& mpMaps);
    [[nodiscard]] MapEditorAction update(ui::UiTree& tree, const ui::UiUpdate& update);
    [[nodiscard]] EditorSource source(const ui::UiTree& tree, MapEditorAction action) const;
    [[nodiscard]] ui::ControlId list() const noexcept;
};
// navigation.hpp: Page::MapEditor before Count; backTarget(MapEditor) == Main
// MainPage(tree, page, texts, access, bool developerMode); MainAction gains MapEditor
// transition.hpp: Kind gains OpenEditor, CloseEditor; `menu::EditorSource editor;`
[[nodiscard]] static Transition openEditor(menu::EditorSource source);
[[nodiscard]] static Transition closeEditor();
// screen_flow.hpp, FlowActions gains
[[nodiscard]] virtual std::unique_ptr<Screen> makeEditor(const menu::EditorSource& source) = 0;
// game_ui.hpp
void drawTree(const ui::UiTree& tree, render::Viewport framebuffer);   // as drawMenu, for another tree
// editor_screen.hpp
class EditorScreen final : public Screen {
public:
    EditorScreen(platform::Window& window, GameUi& ui, menu::EditorSource source);
    // overrides frame, onEnter, takeClickSound, showLoading, showLaunchError
};
```

## Call sites

| Where | Change |
|---|---|
| `src/menu/src/main_page.cpp:22-24, 56-74` | index 2 (text 285) is the editor button; `enabled = developerMode`, keep its id |
| `src/menu/src/menu.cpp:30-46` | one more `addFramedPage` in `m_pages`, construct the page |
| `src/menu/src/menu.cpp:83-105` | `show`: set the page's list as key list |
| `src/menu/src/menu.cpp:159-257` | `update` case and `updateMain` |
| `src/game/src/shell.cpp:672-756` | `OpenEditor` returns `Transition::openEditor(request.editor)` |
| `src/game/src/shell.cpp` `drawMenu` call (766-776) | pattern for `EditorScreen::frame` |

## Widgets (logical 1024x768, page coordinates; framed page as `menu.cpp:13`)

Fonts and constants as in `single_map_page.cpp` (`kPadSide`, `kPadVert`, `kButtonHeight` = 30). Colours and margins
are the control defaults; anchors: page top left, the page is centred by the menu. No sprite beyond the toolkit's own.

| Widget | Type / call | Text (TX) | Font | Align | x, y, w, h |
|---|---|---|---|---|---|
| Title | `addLabel` | 285 | Outline | centre | 0, 20, 1024, 20 |
| New map header | `addLabel` | 294 | Outline | left | 66, 90, 220, 20 |
| Width caption | `addLabel` | 295 | Outline | left | 68, 118, 88, 20 |
| Height caption | `addLabel` | 296 | Outline | left | 178, 118, 88, 20 |
| Width frame | `addBevel` | | | | 60, 140, 100, 130 |
| Height frame | `addBevel` | | | | 170, 140, 100, 130 |
| Width sizes | `addRadioGroup` | 32..256 step 32 (numbers) | Metal | left | 65, 145, 90, 120 |
| Height sizes | `addRadioGroup` | same | Metal | left | 175, 145, 90, 120 |
| Create | `addMenuButton` | 297 | default | centre | 60, 284, 220, 30 |
| Kind | `addRadioGroup` | 590, 1118 | Metal | left | 330, 90, 440, 30 |
| Maps header | `addLabel` | 298 | Outline | left | 336, 124, 428, 20 |
| Map list | `addColumnList`, name (287) and size (288) columns | | default | | 330, 146, 440, 450 |
| Load | `addMenuButton`, disabled without a selection | 299 | default | centre | 330, 606, 440, 30 |
| Back | `addMenuButton` | 232 | default | centre | 60, 708, 220, 30 |

Set both radios to index 1 (64). Take list column widths and row filling from `single_map_page.cpp:107-175`. No filters,
preview, numeric boxes, rename, delete or move: phase 10.

Editor screen (own `ui::UiTree` built from `ui.assets()`, one framed page):

| Widget | Type | Text (TX) | Font | x, y, w, h | Shown |
|---|---|---|---|---|---|
| Title | `addLabel` | 285 | Outline, centre | 0, 20, 1024, 20 | editing |
| Source | `addLabel` | file stem, or "W x H" | Metal, centre | 212, 60, 600, 20 | editing |
| Quit | `addMenuButton` | 117 | default | 402, 440, 220, 30 | editing |
| Loading | `addLabel` | 314 or the title given | Outline, centre | 212, 354, 600, 20 | loading |
| Error header | `addLabel` | 315 | Outline, centre | 212, 364, 600, 20 | error |
| Error text | `addLabel` | the text | Grey, centre | 8, 394, 1008, 200 | error |
| Error back | `addMenuButton` | 232 | default | 100, 630, 224, 30 | error |

## Steps

1. Menu: page, button, request, navigation (test first). Developer-mode switching already rebuilds the menu.
2. `Shell::menuFrame` returns the transition; `makeEditor` builds the screen.
3. `ScreenFlow`: `OpenEditor` pushes `makeEditor(...)`; `CloseEditor` pops. The menu keeps its page and selection
   because it is not updated while covered.
4. `EditorScreen::frame`: as the menu's frame (poll, scale, cursor, `update`, clear, `drawTree`, swap). Quit or Esc
   while editing returns `closeEditor()`; Esc or Back on the error view returns to editing; `onEnter` shows editing.

## Tests (no GL)

`tests/menu`: `backTarget(MapEditor) == Main`, `escapeLeaves` true. `screen_flow_test`: open pushes over the menu, close
pops and the menu receives `onEnter`.

## Done when

Green, every widget row present; by hand: button disabled in player mode, New and Load open the screen, Quit returns to
the page with the selection kept.
