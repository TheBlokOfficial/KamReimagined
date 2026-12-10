# Shared control defaults for the MP menu (slice 7.1b-R, part 3)

Reference `D:\Projekty\kam_remake_ref` (checkout c24539f, r16397), paths below relative to `src/controls/` unless
noted. Tags: Observable (player sees it) / Internal (Remake's way). Colours are `$AABBGGRR`. Status: PARTIAL, see the
end.

## 0. Already documented (do not re-read; point here)

| Control | Where | Notes |
|---|---|---|
| `TKMButton` (bsMenu/bsGame: sprites rxGuiMain 9 / rxGui 402, chamfer 2/3, edge colours, hover 0.15, disabled 0.5, caption rules, default font fntMetal) | `docs/research/kam-remake/campaign-ui-widgets.md:17-25`, `docs/research/kam-remake/gui-widgets.md:15-31` | complete |
| `TKMButtonFlat`, `TKMBevel` (control 0.4/0.75, render 0.5/1), `TKMPercentBar`, `TKMImage` (HighlightCoef 0.4, flag colour), hint | `docs/research/kam-remake/gui-widgets.md:33-102` | complete |
| `TKMLabel` defaults (white, disabled `$FF888888`) | `campaign-ui-widgets.md:31` | |
| `TKMColumnBox` header 24 px, body, selection colours, scroll bar 20 px, `TKMMemo` frame | `campaign-ui-widgets.md:35-42` | extended in 3 below |
| Fonts (fntArial = Remake addition, `arial.fntx`, RGBA8, MP chat; text rules) | `docs/research/kam-remake/gui-fonts.md:15,75,98-110` | pixel metrics still unread (binary) |
| Trackbar caption font Metal, TEXT_COLOR, thumb sprite rxGui 132 | `docs/recon/ingame-settings-recon/p0-mapping.md:74,107` | extended in 2 below |
| Radio group box (CheckSize, bevel 0.3) | `docs/recon/house-panel-recon/pages.md:54` | confirmed in 1 |
| Project widgets: `src/ui/include/kr/ui/widgets.hpp:79-96` (ControlKind), `popup.hpp`, `edit_box.hpp`, `column_list.hpp` | | not compared in detail |

## 1. `TKMCheckBox` and `TKMRadioGroup` (`KM_ControlsSwitch.pas`)

All Observable.

| Item | Value | Source |
|---|---|---|
| Box side | `checkSize - 4`, with `checkSize = textHeight('x' in font) + 1` (font = the font given at Create; menu uses fntMetal/fntGrey) | :202,206,430,438 |
| Box paint | `WriteBevel(box, edgeAlpha 1, backAlpha)`. Checkbox back alpha = 0.35 when enabled and not semi-checked, else 0. Radio back alpha 0.3 always | :206,438 |
| Outline | only if `DrawOutline` / `DrawChkboxOutline` (default False); colour `clChkboxOutline` = `$80A0A0A0`, width 1 | :111-112,208,228-229; KM_Defaults.pas:1069 |
| Tick | the letter `x` in the control font, centred in the box (`AbsLeft + (checkSize-4) div 2`, y = `AbsTop - 1`), colour white enabled / `icGray2` `$FF888888` disabled; semi-checked `$FFCCCCCC` (disabled `$FF888888`) | :193-200,211-215 |
| Caption | x = `AbsLeft + checkSize`, y = `AbsTop`, width `Width - checkSize`, left aligned, same colour as the tick | :218 |
| Radio caption | x = `AbsLeft + checkSize`, width `Width - Round(LineHeight)`, rows `Round(i * Height/visibleCount)`; enabled colour `$FFFFFFFF`, disabled `$FF888888` (per item and per control) | :420-451 |
| Hit area | checkbox: whole control; radio: row, x from left to `LineHeight + textWidth` | :307-320 |
| Radio click | selects item unless disabled; clicking the selected item unchecks only when `AllowUncheck` (default False); fires OnChange and no OnClick | :266-297 |
| Hidden radio items | `Visible False` items take no row | :330-358 |

## 2. `TKMTrackBar` (`KM_ControlsTrackBar.pas`)

| Item | Value | Source |
|---|---|---|
| Fonts | caption and thumb text fntMetal (`Font`, `SliderFont`) | :80-81 |
| Height | track 20; with a non-blank caption height = 40 and track top at y+20; no caption: height 20 | :76,113-127 |
| Caption | drawn at (0,0) of the control, left, width = `CaptionWidth` or control width; colour `$FFFFFFFF`, disabled `$FF888888` | :233,240-248 |
| Track | three bevels: left of range min, active range, right of range max. Outer parts y+1, height 18, edge 0, back 0.3; active part y+2, height 16, default alphas (edge 1, back 0.5) | :250-255 |
| Thumb | sprite rxGui 132 stretched horizontally (anchors left+right) to `ThumbWidth`, at x = `(Width - ThumbWidth) * fraction` (assuming `Mix` is a linear blend, not verified), natural height from the sprite | :257-260 |
| Thumb text | `ThumbText` (default: position as integer), centred on the thumb, y = trackTop + 3, SliderFont, same colour rule | :261 |
| Default `ThumbWidth` | `textWidth(str(MaxValue)) + 24` (`THUMB_WIDTH_ADD`); recomputed whenever thumb text changes unless fixed; with `AutoThumbWidth` uses max of that and the thumb text width. NOTE: whether the lobby's explicit `ThumbWidth 45` survives text changes depends on `fFixedThumbWidth`; the property `FixedThumbWidth` reads `fAutoThumbWidth` (looks like a Remake bug) | :56-58,92-103,48-49 |
| Input | drag with left button while y within track; position = `min + Round((x - thumbW/2) / (Width - thumbW - 4) * (max-min)/Step) * Step`; mouse wheel moves by `Step * wheelStep` (wheel not handled by default unless focused control logic) | :166-228 |
| Default | position = (min+max) div 2, Step 1 | :77-84 |

## 3. Drop boxes (`KM_ControlsDrop.pas`) and lists (`KM_ControlsList.pas`)

| Item | Value | Source |
|---|---|---|
| Drop box frame | `WriteBevel(AbsLeft, AbsTop, Width, Height)` with default alphas (edge 1, back 0.5) | Drop:348 |
| Arrow button | a `TKMButton` Height x Height at the right end (`left+width-height`), icon rxGui 590 (down arrow), given style (bsMenu in lobby), no click sound. With `autoClose = False` the icon toggles 591/590 while the list is open | Drop:175-177,229-239 |
| Closing | fullscreen transparent `TKMShape` behind the list; click on it closes (only when autoClose) | Drop:179-182 |
| TKMDropList caption | x+4, y+4, width-8, control font, left; white, disabled `$FF888888` | Drop:589-594 |
| TKMDropList list | `TKMListBox`, item height 20, back alpha 0.85 (parameter), scroll bar only when needed, drop count default 10, list height = min(dropCount, count)*20; opens below (or above with `DropUp`), right-aligned to the box, list width = `DropWidth` (default = box width) | Drop:171,365-372,500-513; List:640 |
| ListBox paint | bevel (edge 1, back alpha), selection shape `$88888888` + white outline when focused, `$66666666` + `$FFA0A0A0` outline when not; text x+4 (`TXT_PAD_X`), y+3 (`TXT_PAD_Y`) | List:57-58,1037-1056; Defaults:1052-1055 |
| TKMDropColumns | list is a `TKMColumnBox` back alpha 0.85, optional header; height = min(dropCount, rows)*20 + header 24; closed box paints the selected row via the column box line painter at (box left, box top), width box minus button, only the columns flagged "show when hidden"; caption (`DefaultCaption`) drawn at +4,+4 when nothing selected | Drop:607-617,741-754,775-790 |
| `FadeImageWhenDisabled` | field exists on `TKMDropColumns` (default False); not used in paint code read | Drop:139 |
| Column box defaults | item height 20, header 24 (header width = box width - 20, full width when no scroll bar), edge 1, back 0.5 (propagated to header and scroll bar); header: edge 0.75, back 0.5 own default, text at column left+4, y = (24 - textH) div 2 + 2, width col-8, header hover shape `$20FFFFFF` when sortable, sort arrow rxGui 59 (up) / 60 (down), 10x11 at column right - 14, y+6 | List:1075-1076,1254-1270,1276-1298 |
| Column box row cell | x = row left + 4 (`COL_PAD_X`) + column offset (minus hidden-column widths), y = row top + 2 + (20 - textH) div 2 (`TXT_PAD_Y`); cell colour default `$FFFFFFFF`; highlight colour used on row hover only if `HighlightOnMouseOver` or cell flag; disabled box reduces brightness to 136/255; picture cells drawn at x+4+offset, y+1, avail width x 20, optionally tinted by the cell colour with lightness 0.4 on hover; cell with `SubTxt` draws caption at y+4 and the sub text at y+1+10 in `$FFB0B0B0` | List:378-391,1961-2045 |
| Column box click | cell disabled (`Enabled False`) ignores click and selection; OnChange only when the column's `TriggerOnChange` (default True) | List:1794-1830 |
| Scroll bar | 20 px wide, back 0.5 edge 0.75 (follow box); buttons: up rxGui 591, down rxGui 590, bsMenu look; track bevel between; thumb = 3D button without icon, size `trackLen * page / content`, min width/2, `trackLen = H - 2W`; thumb drawn only when max > min | Scroll:146-188,267-305,391-412 |

## 4. `TKMPopUpMenu` (`KM_ControlsPopUp.pas`)

Observable: a width-given list of rows 20 px high, no header, no scroll bar, font fntGrey, column box style bsMenu, back alpha 0.8 (edge 1), left aligned text at x+4, y+2+(20-textH) div 2. Height = 20 * item count. Shown with its top-left at the given point; a transparent fullscreen shape behind closes it on outside click; any mouse up hides it. Selection is reset to none on show. Mode `pmActOnMouseUp` fires on click and closes; `pmActOnMouseDownNMove` fires OnChange as the mouse moves with the button down (drag-select) and does not auto-close (:55-80,107-129,144-172).

## 5. `TKMEdit` (`KM_ControlsEdit.pas:533-699`)

Observable: bevel (default alphas) over the whole control; text at x+4, y+3, width-8, left, trimmed to width; colour white, disabled `$FF888888`, `BlockInput` `$FFA0A0A0`; max length default 256; ASCII/allowed-char sets by `AllowedChars` (default `acText`); optional outline (`DrawOutline`): two 1 px outlines at -1 and -2 px in `OutlineColor`; caret: 3 px wide shape at x+2+textWidth, y+2, height-4, colour = text colour with black outline, blinks every 500 ms while focused; `Masked` shows `*`; `ShowColors` renders `[$RRGGBB]text[]` markup; mouse cursor over it is `kmcEdit` (GUI #453). Enter, Esc, Tab, F-keys are not consumed. The paint code builds the masked string but then draws the unmasked text (line 685 overwrites `rText`): the mask may not show in r16397 (Internal, unverified at runtime).

## 6. Remaining (not read)

- Memo.Add and ScrollPanel: read, see section 7 below. Still open from it: the `[$RRGGBB]`/`[]` colour markup parser is
  not in `KM_ControlsMemo.pas` (Memo only stores text); it lives in the font code (`gRes.Fonts[...].WordWrap` and the
  text renderer), not read.
- Sprite pixel sizes (rxGuiMain 15/73/74/75/77/79/86, rxGui 59/60/590/591/132): the RXX files are binary; sizes need the project's importer.
- `TKMShape` default colours; `TKMNumericEdit` (used by the RMG seed field).
- Comparison with the project's `widgets.hpp`/`edit_box.hpp`/`popup.hpp` behaviour.
- No changelog entry after r16397 checked for these controls (the gui-widgets note covers the 17-21 entries: none touch UI).

## 7. `TKMMemo.Add` and `TKMScrollPanel` rules (`KM_ControlsMemo.pas`, `KM_ControlsScroll.pas`)

Memo (all Observable):
- `Add(item)` appends `'|'` (only when the text is not empty) and then the item to the stored text, so `|` is the
  line break in KaM text; it then re-runs `SetText` and `UpdateScrollBar` and fires `OnChange` (Memo:460-472).
- `SetText` stores the text and reformats: with word wrap, the font wraps to `Width - scrollbarWidth - 8` (the
  `True` argument and `IndentAfterNL` are passed to the font's `WordWrap`); every `|` is then replaced by a newline
  and the result becomes the row list (Memo:209-221). Colour markup is not handled here (open, see section 6).
- Scroll bar: page size = `Height div itemHeight`; max = rows - visible rows; visible only when the memo is visible
  and max differs from min (Memo:231-238).
- Auto-scroll (`fScrollDown` memos, i.e. chat): after an add the view jumps to the bottom only if the thumb was within
  2 positions of the old maximum; otherwise it stays (Memo:240-244). Other memos keep their position (:246).
- `Clear` empties text and rows, resets selection, updates the scroll bar, fires `OnChange` (Memo:475-484).
  `ScrollToBottom` sets top index to the row count, which clamps to the bottom (:487-490).

ScrollPanel:
- Children added to it go to an inner child panel; each child's height, width, position, visibility and enable
  changes re-trigger the scroll update; the panel never reacts while it is itself not visible (Scroll:449-464, 524-533).
- Vertical bar is shown (`fScrollBarV.Visible`) only when the children's bounding height plus top and bottom padding
  exceeds the clip height; its max = children height - clip height + paddings, page size = clip height. When it
  fits, position resets to 0 and the panel returns to the clip top (Scroll:598-621).
- When the bar appears or disappears the child panel width changes by 20 px (bar width) (Scroll:624-628).
- The bar's own height = panel height minus its top and bottom pads (Scroll:623).
- Wheel: scrolls vertically if vertical scrolling is enabled and its bar is visible, else horizontally likewise, else
  default (Scroll:490-498). The horizontal bar follows the same rules (`UpdateScrollH`, Scroll:542-581, not read in
  detail).
- When shown with left or top padding > 0 the bars are set to the padding position (Scroll:469-487).

