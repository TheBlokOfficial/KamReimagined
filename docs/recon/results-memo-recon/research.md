# Results-screen chart look and single-mission memo spacing: recon

Remake r16397 at `D:\Projekty\kam_remake_ref` (read only). Tags: O = Observable, I = Internal.

## A. Results charts

### A1. Remake: how the chart draws

| # | Finding | Tag | Source |
|---|---------|-----|--------|
| 1 | Plot rect G = (Left+40, Top, Left+Width-LegendWidth, Top+Height-20); SP results chart is 610x574, legend 150 | O | `src/controls/KM_ControlsChart.pas:473`, `src/gui/pages_game/KM_GUIGameResultsSP.pas:384,470` |
| 2 | Data line = one `GL_LINE_STRIP` through every sample, `glLineWidth(2)` (alt line 1, hovered line 3), **no smoothing**: "Smooth lines actually look odd in KaM" | O | `src/render/KM_RenderUI.pas:601-608`, `KM_ControlsChart.pas:429-431,503` |
| 3 | Vertex x = `I / High(values) * width`, y = `height - v / max * height` (floats, so segments are sloped, not stepped) | O | `KM_RenderUI.pas:607` |
| 4 | Sampling: one sample every 30 s of game time plus one at start; the chart gets all samples (`ChartCount`) | I/O | `src/hands/KM_HandStats.pas:62` (comment "1st UpdateState (30 sec)"), `:1037-1070`; `KM_GUIGameResultsSP.pas:246` |
| 5 | Line colour = `EnsureBrightness(colour, 0.3)` (HSB brightness floor 0.3); if close (<0.1) to highlight pink `$FFFF00FF` it becomes dark pink | O | `KM_ControlsChart.pas:394-402`, `KM_Defaults.pas:1061-1062,1008`, `KM_CommonUtils.pas:1173-1190` |
| 6 | Y scale top = `max(round(max*1.1), max+1)`; tick step = first of 1,5,10,50,100,... giving under 10 steps; dashed horizontal line + right-aligned `fntGame` label at each, "0" at bottom | O | `KM_ControlsChart.pas:346,476-494,512` |
| 7 | X axis: time ticks every first of 30 s,1,5,10,15,30 min... giving under 7 ticks; each has a 2x5 white tick below the plot, `fntGame` time label, dashed vertical line | O | `KM_ControlsChart.pas:347,353-392` |
| 8 | Dashes: `glLineStipple(2, $CCCC)`, horizontal colour `icDarkGray $FF606060`, vertical `icDarkGrayTrans $60606060` | O | `KM_ControlsChart.pas:360,493`, `KM_RenderUI.pas:692-716`, `KM_Defaults.pas:986-987,1063-1064` |
| 9 | Plot outline 1 px white; title `fCaption` in `fntOutline` at (G.Left+5, G.Top+5) | O | `KM_ControlsChart.pas:506,509`, ctor `:106` |
| 10 | Legend: box at G.Right+5, width LegendWidth, fill `icDarkestGrayTrans $20303030`, 1 px `icGray` outline; per line a checkbox (bevel + outline `icLightGrayTrans`, a "v" when visible, `fntGrey`) and the title in `fntGame` in the line colour; row height 20; clicking toggles the line; hover highlights it pink and draws it 3 px on top | O | `KM_ControlsChart.pas:404-465,319-341,423-424,501-503` |
| 11 | Peacetime mark (gold line and "PT end" label) when `Peacetime` is set (MP) | O | `KM_ControlsChart.pas:358-362,380-388` |
| 12 | `TrimToFirstVariation`: cut to 5 % before the first change, x-axis start time follows | O | `KM_ControlsChart.pas:210-245` |

Verbatim, the line draw (`KM_RenderUI.pas:601-608`):

```
//glEnable(GL_LINE_SMOOTH); //Smooth lines actually look odd in KaM
glTranslatef(aLeft, aTop, 0);
glLineWidth(aLineWidth);
glColor4ubv(@aColor);
glBegin(GL_LINE_STRIP);
  for I := 0 to High(aValues) do
    glVertex2f(I / High(aValues) * aWidth, aHeight - aValues[I] / aMaxValue * aHeight);
```

Note (I): a non-smoothed wide GL line is as thick as its width in the minor axis (2 px tall for x-major segments, 2 px wide for y-major ones), joined end to end with no gaps. That is what the player knows as the "hard" Remake look. No changelog entry after r16397 touches the chart (not searched exhaustively: unverified).

### A2. Ours

- Widget: `src/ui/src/widgets.cpp:1182-1262` (`UiTree::drawChart`), state `src/ui/include/kr/ui/widgets.hpp:275-290`, fed by `src/game/src/panel_ui.cpp:335-372` (`showResults`, `makeLine` `:249-260`), sim samples `src/sim/src/goal.cpp:173-199`.
- Size of the chart in our results screen: 559x363 at `src/game/include/kr/game/panel_ui.hpp:171-178` (Remake 610x574; a layout difference, not checked against deviations.md, which has no chart entry).
- Verbatim, the segment draw (`widgets.cpp:1252-1256`):

```
for (std::size_t i = line.first + 1; i < line.values.size(); ++i) {
    const render::UiPoint from = at(i - 1);
    const render::UiPoint to = at(i);
    list.quad({{from, to, {to.x, to.y + 2}, {from.x, from.y + 2}}, color});
}
```

- `UiDrawList` has only axis-aligned `UiLine` (`src/render/include/kr/render/ui_draw_list.hpp:112-124`), so a slope is drawn as one quad per segment (`ui_renderer.cpp:228-236`, integer corners, no MSAA anywhere: no `GLFW_SAMPLES`/`GL_MULTISAMPLE` found in `src`).

### A3. Cause (Internal, partly inferred)

1. **Thickness depends on slope.** The quad is always 2 px tall (vertical offset only), so its true thickness is `2*cos(angle)`: a steep segment is about 1 px or hairline wide, a flat one 2 px. GL wide lines switch the offset axis for y-major lines; ours never does. Adjacent segments of different slopes therefore look like separate stiff sticks of uneven weight, and steep joints leave notches (no join or cap). Verified from code.
2. **Smoothing by the UI scale filter (inferred).** At UI scale above 100 % the list goes to a 2x offscreen target filtered down bilinear (`ui_renderer.cpp:565-571`, `:416`), which blurs every diagonal edge of these 1 to 2 px strokes: the "anti-aliased" look. At 100 % the edges are hard stairs. I could not confirm which scale the owner uses. Remake's wide lines also stay unsmoothed, but they are aliased 2 px bands, which survive scaling better.
3. Our y values are integer-truncated per vertex (`widgets.cpp:1249-1250`), a sub-pixel difference from Remake's float vertices; minor.

### A4. Gap list (ours vs Remake)

| Gap | Ours | Remake | Priority |
|-----|------|--------|----------|
| Stroke thickness | 2 px vertical offset always | 2 px on the minor axis, joined | the bug |
| Line colour | raw colour | brightness floor 0.3 (row 5) | small |
| Y axis | exactly 5 steps of peak, no 1.1 margin | nice steps under 10, top = max*1.1 (row 6) | medium |
| X axis | 5 steps, no tick marks | nice time steps under 7, white 2x5 ticks (row 7) | medium |
| Grid dash colours | one grey `0.5,0.5,0.5,0.6`, dash 3 on 3 off | H `$606060` opaque, V `$60606060`, stipple `$CCCC` factor 2 (4 px on, 4 px off, see note) | small |
| Legend | swatch, no box, no toggle, no hover | box + outline, checkbox toggle, hover highlight, row 20 | feature, owner decision |
| Outline | none | 1 px white around the plot | small |
| Title font | `Grey` at (6,6) | `Outline` at (G.Left+5, G.Top+5) | small |
| Peacetime, TrimToFirstVariation | `first` trim only, no 5 % margin rule check | rows 11, 12 | out of scope |

Stipple note: `glLineStipple(2, $CCCC)` repeats each bit twice; `$CCCC` = 1100 1100 ... so 4 px on, 4 px off (low bit first). Our 3 on / 3 off differs slightly.

### A5. Fix slice A (proposed)

Minimal fix (the owner's complaint): in `drawChart` replace the vertical-offset quad with a minor-axis one: if `abs(dx) >= abs(dy)` offset the far corners by +2 in y (as now), else by +2 in x. Optionally extend each segment end by the offset so joins overlap. Add colour floor (row 5) and the plot outline, the 1.1 margin and nice ticks (rows 6, 7) as a second step if the owner wants fidelity. No new graphics. No test needed beyond a `UiDrawList` golden if one exists (parser/determinism tests are not touched); CLAUDE.md says no pixel tests of visual choices before the owner accepts.

- Files: `src/ui/src/widgets.cpp` (drawChart); for rows 6-7 also the same function; `docs/design/deviations.md` only if the owner keeps a difference.
- Size: **read 150 / write 25** for the stroke fix alone (`widgets.cpp:1180-1262` is the only code read); with colour floor, outline, 1.1 margin and nice axes: **read 220 / write 90** (needs an HSB brightness helper, `KM_CommonUtils.pas:1173-1190` as behaviour reference).
- Owner check: draw the results of a long game at 100 % and at a higher UI scale; strokes should stay 2 px wide on steep and flat parts.

## B. Single-mission page, description spacing

### B1. Remake

- Memo is created with the default item height: `Memo_Desc := TKMMemo.Create(Panel_Desc, 0, 20, half, 300, fntMetal, bsMenu); ... WordWrap := True;` and no `ItemHeight` line (`src/gui/pages_menu/KM_GUIMenuSingleMap.pas:213-215`). O.
- The default is 20: `fItemHeight := 20;` (`src/controls/KM_ControlsMemo.pas:115`). Lines are drawn at `AbsTop + I * fItemHeight + 3` (`:777`), visible rows `Height div fItemHeight` (`:226`), wrap width `Width - scrollbar - 8` (`:214`). O: so the line advance is 20 px, 15 rows in the 300 px box.
- Other memos set 16 explicitly: the map editor (`src/gui/pages_menu/KM_GUIMenuMapEditor.pas:306`) and the campaigns page (`KM_GUIMenuCampaigns.pas:110`). The single-map page does not.

### B2. Ours

- `tree.addMemo({kPadSide, kPadVert + 20, kHalf, kDescriptionHeight}, ui::FontId::Metal, page);` (`src/menu/src/single_map_page.cpp:109-110`), height 300 (`:26`).
- `addMemo` always sets `state.rowHeight = kMemoRowHeight;` (`src/ui/src/memo.cpp:14`) and `static constexpr int kMemoRowHeight = 16;` (`src/ui/include/kr/ui/widgets.hpp:384`); `drawMemo` places row i at `abs.y + 3 + (row - topRow) * state.rowHeight` (`src/ui/src/widgets.cpp:1165`). The text layout's own line height (`src/ui/src/text_layout.cpp:204,210`) is subtracted out (`- line.y`), so it plays no part.

### B3. Cause

The memo's row height is a single constant, 16, which is the value of the two Remake pages that override the default (map editor, campaigns). The single-map page uses Remake's default of 20, so our lines are 4 px too close together and the box shows 18 rows instead of 15. The campaigns page in ours also goes through `addMemo` (`src/menu/src/campaigns_page.cpp:54`, font `Game`) and needs 16.

### B4. Fix slice B

Give the row height to the caller: `addMemo(Box, FontId, ControlId parent = kNoControl, int rowHeight = kMemoRowHeight)` with `kMemoRowHeight = 20` (Remake default), campaigns passing 16, single map using the default. Update the comment at `widgets.hpp:380-384` (it says "unless the owner changes it"). Memo state is in `ColumnListState::rowHeight`, so scrollbar rows follow. Check the map-editor page, if ported, passes 16.

- Files: `src/ui/include/kr/ui/widgets.hpp` (decl + constant + comment), `src/ui/src/memo.cpp:9-15`, `src/menu/src/campaigns_page.cpp:54`; `single_map_page.cpp` needs no edit.
- Size: **read 60 / write 8**. Deviation #69 text (memo without selection/caret) is unaffected. No test needed.
- Owner check: open "single mission", select a map with a long description: line pitch 20 px, 15 lines visible, scrollbar appears accordingly; the campaigns description is unchanged.

## Open points

- The UI scale the owner used is unknown (A3 point 2 is an inference).
- Whether a vertex-integer rounding or `UiLine`-style rasteriser is preferred over adding a general line primitive to `UiDrawList` is an internal choice; the minor-axis quad is the smallest change.
