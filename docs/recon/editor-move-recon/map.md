# Map: moving placed units in the map editor

Size (read/write): 1800/450. One implementer.

## Goal

With a warrior group, citizen or animal selected in the editor:

- Right press picks the place, a drag picks the facing with the in-game direction image, release teleports.
- A click without drag keeps the facing. A press on the group's own place plus a drag only turns it. "Own place" is
  taken here as any tile of its men (open question 1); a click there without drag writes nothing.
- One undo step per move. Esc, left or middle press and focus loss cancel.
- A place where the leader or unit cannot stand: nothing moves. Men with no free tile near their formation tile are
  left out, as `placeGroup` does (open question 2).
- Houses are out of scope. The barracks flag tool is unchanged.

## Today (verified)

- Right button with a selection does nothing: `SelectionPage::tool()` is null unless the flag tool is on
  (`src/game/src/editor/selection.hpp:65`), and a right press without a tool starts nothing
  (`src/game/src/editor/map_pointer.hpp:49`).
- A warrior is turned only before placing, by `UnitTool::rightClick` in 45 degree steps (Ctrl reverses,
  `unit_tool.cpp:73-81`, `town_page.cpp:102`). A placed group is turned by the panel buttons, `SelectionPage::reshape`
  (`selection.cpp:242-259`) and `mapdoc::reshapeGroup` (`src/mapdoc/src/units.cpp:125-161`).
- The in-game cursor is `GroupMarch` (`src/game/include/kr/game/group_march.hpp:69-121`,
  `src/game/src/group_march.cpp:75-182`): right press stores the pixel origin; `marchDirection` gives none within
  20 px; `marchClampedPointer` keeps the pointer within 32 px; left or middle press and focus loss cancel; release
  orders; `syncCursor` hides and warps the system cursor. The image is drawn only inside `GameUi::draw`
  (`game_ui.cpp:271-285`); the match confines the pointer while choosing (`match_screen.cpp:977-982`).
- The selection is type plus leader tile (`selection.hpp:29-36`); `follow()` closes the page when it no longer
  resolves (`selection.cpp:183`).

## Remake's map editor (Observable)

- Right release with a selected group, unit or house moves it to the cursor tile, one history checkpoint per move
  (`KM_InterfaceMapEditor.pas:1584-1626`, `:1441-1480`). Shift + right sets the group's starting order instead
  (`:1601-1623`).
- A unit moves only where its type can be placed (`KM_Units.pas:1596-1612`); a group is moved by its leader under the
  same test (`KM_UnitGroup.pas:602-608`).
- Left drag on an object moves it too, after 15 px (`KM_InterfaceMapEditor.pas:1146-1156`, `:1214-1224`,
  `:1295-1299`). Not asked for here.
- No direction choice on a move. The drag for facing is an extension (owner's decision), so it needs a line in
  `docs/design/deviations.md` (Polish).

## What is shared, not copied

| Piece | Now | Change |
|---|---|---|
| Direction state (origin, direction, clamp, warp, hide, image) | private in `GroupMarch` | extract `DirectionChoice`, used by both |
| Image drawing | inline in `GameUi::draw` | `GameUi::drawDirectionImage`, called by `draw` and the editor |
| Ghosts | lambda in `UnitTool::cursorSprites` (`unit_tool.cpp:157-194`) | free function used by both tools |
| Formation planning | `planGroup` | one internal planner that can ignore the moved group |

## Signatures

`group_march.hpp/.cpp` (same files, so no CMake change):

```cpp
class DirectionChoice {
public:
    enum class State : std::uint8_t { Idle, Choosing, Chosen, Cancelled };
    void start(platform::PointerPosition origin);
    // Once a frame while choosing. Chosen: the right button came up. Cancelled: left or middle press, focus lost.
    // Chosen and Cancelled are returned once.
    [[nodiscard]] State update(const platform::Input& input);
    [[nodiscard]] std::optional<sim::Direction> direction() const noexcept;
    void cancel() noexcept;
    [[nodiscard]] bool active() const noexcept;
    [[nodiscard]] std::optional<MarchImage> image() const noexcept;
    void syncCursor(platform::Window& window, bool hideCursor);
};
```

`GroupMarch` keeps its public interface and holds one; `tests/game/group_march*_test.cpp` must pass unchanged.

`mapdoc/units.hpp` (add `std::size_t member = 0;` as the last field of `GroupSlot`):

```cpp
// The men of group `index` in formation with the leader on `leader`; the group's own tiles count as free. Each slot
// names its member; off-map formation tiles are not listed. Empty when the leader cannot stand there.
std::vector<GroupSlot> planGroupMove(const content::MapDocument&, const sim::World& display, std::size_t index,
                                     sim::TilePos leader, sim::Direction direction);
// Keeps command, owner, each member's type and condition, and march orders. Members without a place are dropped;
// unitsPerRow is cut to those left. False, nothing written, when the plan is empty or nothing changes (same
// leader tile and direction: the men are not re-formed).
bool moveGroup(Stroke&, const sim::World& display, std::size_t index, sim::TilePos leader, sim::Direction);
bool canMoveUnit(const content::MapDocument&, const sim::World& display, std::size_t index, sim::TilePos);
bool moveUnit(Stroke&, const sim::World& display, std::size_t index, sim::TilePos, sim::Direction);
```

Traps for the planner:

- `planGroup` refuses `count > 200` and `columns > 25` (`units.cpp:201-202`). A loaded mission group may exceed them,
  so the move must not go through those limits.
- `planGroup` skips off-map positions (`units.cpp:224-226`), so list position is not member index.
- Ignore the moved group inside `TakenTiles` (`units.cpp:36-58`). Do not copy the document as `reshapeGroup` does
  (`units.cpp:132`): the preview plans every frame.
- Keep `Stroke::replace`, never remove plus add: `remove` drops the group's march order (`document.cpp:436-445`).

Editor:

```cpp
// map_tool.hpp, on MapTool
[[nodiscard]] virtual bool choosesDirection() const noexcept { return false; } // asked after a right press()
virtual void aim(std::optional<sim::Direction>) {}                              // each frame of the choice
// EditorSession
const data::UnitDatFile* unitDat = nullptr;   // for ghosts; set at editor_screen.cpp:172
// unit_tool.hpp
void addUnitGhosts(/* units as addStandingUnit takes them */, const sim::World&, const data::UnitDatFile&,
                   render::WorldSpriteLayer&); // sort key, kRevealGhost, animals kRevealFull
```

`SelectionPage::MoveTool` (nested like `FlagTool`): `usesLeftButton` false, `usesRightButton` true. `tool()` returns
it for a selected Unit or Group, the flag tool while `m_flagOn`, else null. `press(Right)` stores the pressed tile and
the target (the leader's tile when the pressed tile is one of the group's own). `release` applies `moveGroup` or
`moveUnit` with the aimed direction, else the current one, into `session.document.openStroke()`, then sets
`m_page->m_target->tile` to the new leader tile (otherwise `follow()` closes the page). `press(Left)` does nothing.
`choosesDirection` is true for groups and citizens, false for animals (open question 3).

Survives a move: owner, command (creation order), members' types and condition (the food), columns, the march order
(its target tile and facing stay). Fish count stays on a shoal. Because `MissionUnit` stores a direction that the map
file writes (`src/content/src/kr_map_json.cpp:189`), citizens do have a facing.

## Preview during the drag

- Ghosts of the men in formation at the pressed place and aimed facing, from `planGroupMove` (leader with flag), or
  one ghost for a citizen or animal. Same look as placing. The original stays drawn where it is until release.
- `cursorMarks` while stroking: `Block` on slots that are not free, or on the target when it is refused.
- Use the stored target, not the `tile` argument: the pointer moves during the choice.

## Call sites in `editor_screen.cpp` (the screen owns one `DirectionChoice`)

- `updatePointer` (`:511-540`): after `press`, if the button is right and `choosesDirection()`,
  `start(input.pointer())`. While active, before the release is handled: `update(input)`; Choosing or Chosen call
  `aim`; Cancelled calls `cancelStroke()`. A release step while the choice is still Choosing (page or selection gone)
  cancels.
- `endStroke` (`:591`): with a choice still active, cancel instead of release (leaving, Try, Save must not move).
- `cancelStroke` (`:607`): also `m_choice.cancel()`. Esc already reaches it (`:337-339`).
- `frame`: `syncCursor(window, true)` after the pointer step; confine with margin 0 while active (`:355`); draw the
  image after `drawTree` (`:370`).

## Steps

1. `mapdoc`: planner, `planGroupMove`, `moveGroup`, `canMoveUnit`, `moveUnit`, tests.
2. Extract `DirectionChoice` from `GroupMarch`; run the march tests.
3. `GameUi::drawDirectionImage`; `addUnitGhosts`.
4. `MapTool` hooks, `MoveTool`, screen wiring, `EditorSession::unitDat`.
5. `docs/design/editor.md` input table row "Right press and drag" (line 468); deviation entry in Polish.

## Critical tests (`tests/mapdoc/units_test.cpp`, fixture `peopledMap()` at line 19)

- `moveGroup` keeps command, owner, conditions, columns and the march order; the other group is untouched.
- A shift by one tile onto its own tiles keeps every man; the same place and facing writes nothing.
- A leader tile on water or another unit: false, document unchanged.
- One undo restores the group exactly; the mirrored display world equals a rebuilt one (`people()`, line 57).
- `moveUnit`: moves and turns; refused on a taken tile.

Checks: `tools/check.ps1 -Filter "^mapdoc\."`, then `"^game\."`.

## Done when

Select a group, right-drag elsewhere: image and ghosts follow, release teleports, the panel stays open, one Ctrl+Z
brings it back. Click without drag keeps facing; drag on the group turns it; Esc during the drag changes nothing;
citizens and animals move. The march cursor in a match behaves as before.

## Files

`src/mapdoc/include/kr/mapdoc/units.hpp`, `src/mapdoc/src/units.cpp`, `src/game/include/kr/game/group_march.hpp`,
`src/game/src/group_march.cpp`, `src/game/src/game_ui.{hpp,cpp}`, `src/game/src/editor/{map_tool.hpp,selection.hpp,
selection.cpp,unit_tool.hpp,unit_tool.cpp}`, `src/game/src/editor_screen.{hpp,cpp}`, `tests/mapdoc/units_test.cpp`,
`docs/design/{editor.md,deviations.md}`.

## Open questions

1. Is the group's own place any of its men (recommended, matches "on the group") or only the flag bearer? With "any",
   a one-tile shift needs a press outside the group.
2. A move where some men find no tile drops them, as placing does. Recommended instead: refuse the whole move, since
   it deletes men the author already has (one condition in `moveGroup`). The map above follows placing.
3. Do citizens get the direction drag? Recommended yes (their facing is stored and shown); animals no.
