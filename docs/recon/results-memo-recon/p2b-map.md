# P2b map: results chart, remaining part

Source research: [research.md](research.md) sections A1-A4. Remake r16397 at `D:\Projekty\kam_remake_ref` (read only).
Tags: O = Observable, I = Internal. Line numbers are of the current tree of this session.

## 0. Verdict

- **Fits one slice.** About 351 lines read (including ~123 excerpt lines) and ~172 lines written, about 523 lines in
  total. That is inside the ~22k tokens left per implementer after the fixed ~88k and the build ~40k.
- **Blocked on one owner decision:** the 610x574 chart does not fit beside our current left panel (row 14). The
  implementer should not move the panel without the owner's answer (section 5, Q1).
- **Split only on the decision, not for size:** if the owner accepts the Remake layout, P2b2 (size and clipping) can
  be split from P2b1 (legend and hover). Sizes are in section 4.
- **Research is partly stale.** Research A2 and A4 list gaps that are already in code: the brightness floor
  (`widgets.cpp:1280-1287`), the 10 % margin and nice Y steps (`:1218-1226`), the outline (`:1264-1267`) and the
  axis-aligned stroke fix (`:1295-1303`). That is the P2a part. P2b starts from the current code.

## 1. Spec rows

| # | Observable behaviour (Remake r16397) | Tag | Remake source | Ours now | Gap |
|---|---|---|---|---|---|
| S1 | Clicking a legend row toggles that line's visibility. Click counts only when the pointer is in the legend column (x >= plot right + 5) and on a row. | O | `src/controls/KM_ControlsChart.pas:324-341` (MouseUp) | no click; swatch only (`widgets.cpp:1305`) | add toggle |
| S2 | A hidden line is not drawn in the plot. Its legend row stays, with the checkbox empty and the title still in the line colour. | O | `KM_ControlsChart.pas:427-432` (plot), `:443-444` ("v" only when visible), `:447` (title always) | all lines drawn | hide |
| S3 | Y scale uses visible lines only (max over visible lines, then top = max(round(max*1.1), max+1)). With none visible the peak is 0. | O | `KM_ControlsChart.pas:270-280` (UpdateMaxValue), `:476` | peak over all lines (`widgets.cpp:1212-1216`) | visible-only peak |
| S4 | Hover on a legend row: that row's checkbox "v", title and plot turn pink `$FFFF00FF` (`icPink`) and the plot is redrawn 3 px wide on top. Hovering a hidden line turns only its legend pink (the plot is not drawn). Outside the legend column nothing highlights. | O | `KM_ControlsChart.pas:314-321` (MouseMove), `:423-424`, `:444`, `:447`, `:499-503` (3 px redraw requires Visible); colour `KM_Defaults.pas:1008` | none | hover |
| S5 | A line colour within distance 0.1 of pink is drawn dark pink `$FFAA00AA` (`icDarkPink`) instead. | O | `KM_ControlsChart.pas:397-402` (GetLineColor), `KM_Defaults.pas:1009` | brightness floor only (`widgets.cpp:1280-1287`) | add dark-pink swap |
| S6 | Legend hit rows are 3 px higher than the drawn rows: a row is hit from AbsTop+5+20*i, drawn from AbsTop+8+20*i. Clicking the 3 px strip above a row's text toggles that row. | O (quirk) | hit `KM_ControlsChart.pas:289-308` (lineTop = AbsTop+5, `:295`); draw `:415`, `:448` | n/a | decide (Q4) |
| S7 | Legend column: box at G.Right+5, width LegendWidth 150; checkbox at G.Right+10; row height 20; first row at G.Top+8. | O | `KM_ControlsChart.pas:414-415`, `:448`, `:473`; research A1 row 10 | box at x = right-145, width 140 (`widgets.cpp:1268-1276`), swatch at +6 | width 150, checkbox |
| S8 | Plot rectangle G = (AbsLeft+40, AbsTop, AbsLeft+Width-150, AbsTop+Height-20). Title "Caption" inside the plot at G.Left+5, G.Top+5. | O | `KM_ControlsChart.pas:473`, `:506`, `:509` | left +50, top +28, bottom -24, right -160 (`widgets.cpp:1190-1210`) | plot rect |
| S9 | Clipping (TrimToFirstVariation). Over **all** lines (visible or not): find the first sample K that differs from the line's first value; store K-1; keep the smallest stored value, but a later line replaces it only when its K is strictly less than the stored value (so the rule is not exactly min(K-1): a line with K equal to the stored value does not replace it). No trim when the stored value is <= 0 (then start time 0). Otherwise start = stored - max(1, round(0.05*(maxLength - stored))), clamped at 0. All lines drop their first `start` samples; the time axis starts at round(start/maxLength * maxTime) and maxLength shrinks by start. | O | `KM_ControlsChart.pas:210-245` (the stored-value comparison is at `:223`) | per line, no margin (`panel_ui.cpp:249-260`), x axis from 0 (`widgets.cpp:1255-1258`) | chart-level trim |
| S10 | Peacetime marker (gold line and "PT end"): drawn only when `Peacetime` is set. Remake's SP results never set it (no `Peacetime` assignment in `KM_GUIGameResultsSP.pas`; it is set only in `KM_GUIGameResultsMP.pas:1535,1613,1770`). | O | `KM_ControlsChart.pas:358-362`, `:380-388` | none | **not in SP: skip** (Q3) |
| S11 | Size: SP results chart Width 610, Height 574, at (400, 100+46) in the results page; legend 150. The stats panel stays at x 10..395 (backplate -10, width 385). | O | `KM_GUIGameResultsSP.pas:435`, `:470`, `:410`, `:414` | 559x363 at (435, 172) (`panel_ui.hpp:183-190`), rows backplate at x 30..415 (`panel_ui.cpp:206`) | size and layout (Q1) |
| S12 | Chart tabs in Remake are a 2x2 grid of 208x20 flat buttons at x 40 and 252, y 0 and 22 (Army, Citizens; Houses, Resources). | O | `KM_GUIGameResultsSP.pas:438-468` | one row of four 136x32 tabs (`panel_ui.hpp:185-186`, `panel_ui.cpp:223-229`) | out of P2b list (Q2) |

Notes on S9 and S3: the caller of `TrimToFirstVariation` was not traced in this map (not checked whether it runs for SP
results every time). Research row 12 says the rule is observable; the code above is verified.

## 2. Code to change (verbatim, current tree)

### 2.1 `src/game/src/panel_ui.cpp:249-260` (makeLine: per-line trim; becomes chart-level, S9)

```
        ui::ChartLine makeLine(std::uint32_t color, std::string name, std::vector<std::uint32_t> values) {
            const auto change =
                std::ranges::find_if(values, [&](std::uint32_t v) { return v != values.front(); });
            ui::ChartLine line;
            line.color = 0xFF000000U | static_cast<std::uint32_t>(color);
            line.name = std::move(name);
            line.first = change == values.end() || change == values.begin()
                             ? 0
                             : static_cast<std::size_t>(change - values.begin()) - 1;
            line.values = std::move(values);
            return line;
        }
```

### 2.2 `src/game/src/panel_ui.cpp:335-337` (showResults: ChartState rebuilt on every call)

```
        ui::ChartState& chart = m_tree.chart(m_chart);
        chart = {};
        chart.maxSeconds = static_cast<std::uint32_t>(m_tickCount / 10);
```

`showResults` runs every frame: it is called from `phaseInput` (`src/game/src/match_screen.cpp:438`, inside
`phaseInput` which starts at `match_screen.cpp:339`). So anything stored in `ChartState` is wiped each frame. Legend
toggles must live in `PanelUi` or `UiTree`, keyed so they survive the rebuild (Q5).

### 2.3 `src/ui/src/widgets.cpp:1207-1219` (plot origin and scale; peak over visible lines, S3/S8)

```
        const int left = abs.x + kLeft;
        const int top = abs.y + kTop;
        const int width = abs.width - kLegendWidth - kLeft - 10;
        const int height = abs.height - kTop - kBottom;
        text(FontId::Outline, state.yTitle, left + 5, top + 5, TextAlign::Left, width);
        std::uint64_t peak = 1;
        std::size_t samples = 0;
        for (const ChartLine& line : state.lines) {
            peak = std::max<std::uint64_t>(peak, *std::ranges::max_element(line.values));
            samples = std::max(samples, line.values.size());
        }
        // The scale tops out 10 % above the peak, at least one unit above it.
        const std::uint64_t scaleTop = std::max((peak * 11 + 5) / 10, peak + 1);
```

### 2.4 `src/ui/src/widgets.cpp:1277-1307` (legend and line draw: toggle, hover, dark pink, 3 px hover)

```
        int legendY = top + 2;
        for (const ChartLine& line : state.lines) {
            UiColor color = colorOf(line.color);
            // A line is never darker than brightness 0.3 (HSB value), so it stays readable on the plot.
            const float brightest = std::max({color.r, color.g, color.b});
            if (brightest < 0.3F) {
                const float lift = brightest > 0.0F ? 0.3F / brightest : 0.0F;
                color.r = brightest > 0.0F ? color.r * lift : 0.3F;
                color.g = brightest > 0.0F ? color.g * lift : 0.3F;
                color.b = brightest > 0.0F ? color.b * lift : 0.3F;
            }
            const auto at = [&](std::size_t index) {
                const std::size_t span = std::max<std::size_t>(samples, 2) - 1;
                return render::UiPoint{
                    left + static_cast<int>(width * index / span),
                    top + height -
                        static_cast<int>(height * static_cast<std::uint64_t>(line.values[index]) / scaleTop)};
            };
            // A GL wide line is 2 px thick across its minor axis: a steep segment is 2 px wide, not 2 px tall
            // (and so about 1 px thick), and the segments join without gaps.
            for (std::size_t i = line.first + 1; i < line.values.size(); ++i) {
                const render::UiPoint from = at(i - 1);
                const render::UiPoint to = at(i);
                const bool flat = std::abs(to.x - from.x) >= std::abs(to.y - from.y);
                const int dx = flat ? 0 : 2;
                const int dy = flat ? 2 : 0;
                list.quad({{from, to, {to.x + dx, to.y + dy}, {from.x + dx, from.y + dy}}, color});
            }
            list.fillRect({legendX + 6, legendY + 4, 10, 10, color});
            text(FontId::Game, line.name, legendX + 22, legendY + 2, TextAlign::Left, kLegendWidth - 34);
            legendY += kRowHeight;
        }
```

Note: `at()` spans the full sample vector, so trimming with `first` alone leaves blank space on the left (no x-axis
start). The trim must move the axis start too (S9).

### 2.5 `src/ui/include/kr/ui/widgets.hpp:276-291` (ChartLine and ChartState)

```
    // One line of a chart: `values` are the samples, evenly spread over the chart's width; those before
    // `first` are not drawn (the flat start of a series).
    struct ChartLine {
        std::uint32_t color = kWhite; // ABGR, as Control::textColor
        std::string name;             // its legend entry
        std::vector<std::uint32_t> values;
        std::size_t first = 0;
    };

    // The state of a chart (TKMChart): the lines, the time the x axis ends at, and the two texts it can show.
    struct ChartState {
        std::vector<ChartLine> lines;
        std::uint32_t maxSeconds = 0;
        std::string yTitle;
        std::string noData; // shown instead of the plot when there is no line
    };
```

### 2.6 `src/game/include/kr/game/panel_ui.hpp:161-165` and `:183-190` (layout, S11)

```
    inline constexpr std::int32_t kResultsRowsX =
        40; // the parchment starts 10 px left of it, at the 30 px margin
    inline constexpr std::int32_t kResultsRowsY = 146;
    inline constexpr std::int32_t kResultsBackplateWidth = 385;
    inline constexpr std::int32_t kResultsBackplateHeight = 399;
```

```
    inline constexpr std::int32_t kChartPanelX = 435;
    inline constexpr std::int32_t kChartPanelY = 136;
    inline constexpr std::int32_t kChartTabWidth = 136;
    inline constexpr std::int32_t kChartTabHeight = 32;
    inline constexpr std::int32_t kChartTabGap = 5;
    inline constexpr std::int32_t kChartY = 36;
    inline constexpr std::int32_t kChartWidth = 559;
    inline constexpr std::int32_t kChartHeight = 363;
```

Overlap check: the chart at 610 wide must start at x 400 (Remake), which is inside the current backplate (30..415).

## 3. Read beyond the excerpts, and write, per file

Line counts. "Read" = excerpts above plus the lines below. "Write" = lines an implementer rewrites or adds.

| File | Read beyond excerpts | Write | What to read / write |
|---|---|---|---|
| `src/ui/src/widgets.cpp` | 163 | ~100 | read 1189-1206 (signature, empty-state), 1220-1276 (grid, ticks, plot outline, legend box), 1308-1309; read 448-457 (`clickable`, add Chart), 471-490 (`hitTest`, add Chart), 540-552 (pointer position, hovered), 608-648 (release handling, Checkbox branch at `:632-635` is the model), 1379-1380 (`drawControl` Chart case). Write: drawChart scale over visible lines, plot rect (S8), time axis from minSeconds, legend checkbox/hover/dark pink/row hit, click toggle branch, hover row, `clickable`/`hitTest` for Chart. |
| `src/ui/include/kr/ui/widgets.hpp` | 15 | ~15 | read 376-379 (`addChart` doc), 500-510 (`m_hovered`, members). Write: `ChartLine::hidden` (or `visible`), `ChartState::minSeconds`, `ChartState::hoverLine`, UiTree member for toggles if kept there. |
| `src/game/src/panel_ui.cpp` | 40 | ~47 | read 206-232 (backplate, rows, tab and chart creation), 900-912 (tab click, model for a chart toggle if handled in PanelUi). Write: makeLine replaced by chart-level trim (S9), showResults start time and toggle persistence (2.2), backplate x (206). |
| `src/game/include/kr/game/panel_ui.hpp` | 10 | ~10 | read 620-622 (chart members), 390-391 (`showResults` signature). Write: chart size 610x574 (`:189-190`), chart x 400 (`:183`), rows x (`:161-162`), member for toggles. |
| `src/game/src/match_screen.cpp` | 0 | 0 | no change expected (`:438-440` unchanged). |
| **Total** | **228** | **~172** | with the 123 excerpt lines: **read 351 / write 172** (523 lines). |

Tests: none required by CLAUDE.md (visual choices, no pixel tests before owner acceptance; the trim is presentation).
Build and quick suite only. If a golden test of `UiDrawList` exists it may change; the implementer checks, does not
add pixel tests.

## 4. Size and fit

- One slice: 351 read / 172 write, about 523 lines. About 6 to 7k tokens of code to read, 2 to 3k to write, against
  ~22k left after the fixed 88k and build 40k.
- Split only if the owner accepts the layout move (Q1):
  - **P2b1 (behaviour, no layout change):** S1, S2, S3, S4, S5, S7, S8, S9 except the x-axis start (the trim is
    tested visually with the old 559 size). Sizes: read ~230 / write ~110.
  - **P2b2 (size and layout):** S11 and the x-axis start of S9. Sizes: read ~120 / write ~60. Touches
    `panel_ui.cpp` and `panel_ui.hpp` layout shared with the rows (other slices' accepted layout).
- Both halves leave `main` green: each builds with its own constants. P2b2 is the one that needs the owner's answer.
- Not in P2b (listed for the owner): S10 (skipped), S12 (tab grid).

## 5. Owner decisions

Each has a recommendation. Where Remake's behaviour is clear, it is the default.

- **Q1 Layout for 610x574 (blocking for the size).** Remake places the stats backplate at x 10..395 and the chart at
  x 400..1010 of a 1024 page (`KM_GUIGameResultsSP.pas:410, 414, 435, 470`). Ours is at x 30..415 and the chart at
  x 435..994. A 610-wide chart cannot start at x 384 without overlapping the backplate. **Recommendation:** adopt
  Remake's positions (backplate and rows 20 px left, chart at x 400, right edge 1010, 14 px inside the 1024 page).
  Alternative: keep our left panel and shrink the chart, which the owner has not asked for.
- **Q2 Chart tab grid (not in P2b).** Remake uses a 2x2 grid of 208x20 tabs (S12); ours is one row of four 136x32 tabs.
  **Recommendation:** leave as is in P2b and decide separately, since the list in the brief does not name tabs.
- **Q3 End-of-peace marker.** Remake's SP results never set Peacetime (`KM_GUIGameResultsMP.pas:1535,1613,1770` set it;
  SP does not). **Recommendation:** skip it in SP and say so in `deviations.md`-style notes only if the owner wants
  the record; no MP exists in our game.
- **Q4 Hit rows 3 px high (S6).** Remake's hit rows start 3 px above the drawn rows (`KM_ControlsChart.pas:295` vs
  `:415`). **Recommendation:** match the drawn rows (no visible difference; a Remake quirk a player will not see).
- **Q5 Legend toggles across refreshes.** Ours rebuilds the chart every frame (section 2.2), so toggles must be kept
  outside it. Remake's `Reinit` clears and re-adds the lines (`KM_GUIGameResultsSP.pas:242-245`) and runs while the
  page is visible and the game has not ended (`:375-378`). The caller chain that makes this run every UI update during
  play was not traced (not verified). **Recommendation:** keep toggles while the results screen stays open (reset when
  it is opened), because a per-frame reset would make the toggle unusable. Owner decides.
- **Q6 Clipping quirk (S9).** Remake compares K against the stored K-1 (`KM_ControlsChart.pas:223`), so a tie can keep
  a sample one step late. **Recommendation:** reproduce Remake's rule exactly (Remake default, no visible
  difference in most games).
