# Campaign screens: every widget (Remake r16397)

Lossless widget tables for the campaign screens. Status: **partial** (see Open). Sources are in `D:\Projekty\kam_remake_ref\src`; all findings **Observable** unless marked. Positions are design pixels (1024x768) relative to the parent. Supersedes the positions-only [campaign-ui.md](campaign-ui.md) for styles.

## 0. Page background and widget styles

**Page background** (`gui/KM_InterfaceMainMenu.pas:118-124`). `Panel_Menu` is 1024x768 centred, `AnchorsCenter`. Under every menu page, including both campaign pages:

| Widget | Type | Sprite | Position, size | Notes |
|---|---|---|---|---|
| Panel_Background | TKMImage | rxGuiMain 17 | (0,0) in Panel_Menu, resized on every Resize to the full window (`:239-242`) | `Tiled = True`: sprite tiled from the centre of the window outward (`controls/KM_ControlsBase.pas:542-553`) |
| Frame image | TKMImage | rxGuiMain 18 | (-18,-18), 1071x822, `AnchorsCenter` | not stretched flag; drawn over the tiles |
| Version label | TKMLabel | | (8,8) on Panel_Main, `fntAntiqua`, taLeft | caption empty on all pages except the main menu (`:156`, `:274`) |

The campaign map page draws its own full-size image over this; the results screen draws image 7 plus a shape.

**Button, `TKMButton` (`controls/KM_ControlsBase.pas:646-660`, `:720-753`; `render/KM_RenderUI.pas:205-311`).**

- Defaults: font `fntMetal`, caption colour `icWhite` ($FFFFFFFF), disabled caption `icGray` ($FF808080), text `taCenter`, `tvaMiddle`, no padding (`CapOffsetX/Y` 0).
- Caption top = `AbsTop + Height div 2 - textHeight div 2 + 2`, +1 px x and y when pressed.
- **bsMenu** stone: rxGuiMain **9** (`:215-218`, comment "metal background used in main menu"). **bsGame** stone: rxGui **402**.
- The stone is **windowed by the button's screen position**, not stretched: UV start = (left, top) divided by 2 and by the sprite size, wrapped by `((left + width/2) div spriteWidth)` (`:231-240`). Two bsMenu buttons at different x therefore show different parts of the texture. This is Remake's look; a per-button identical stone would be unfaithful. Our `Control::screenStone` (`src/ui/include/kr/ui/widgets.hpp:121-124`) is the equivalent for the root panel.
- Bevel edges: chamfer = 2, or 3 when min(width, height) > 25 (so 3 for the 30 px campaign buttons). Four quads: top edge colour (c,c,c,0.7), left (c,c,c,0.6), right (d,d,d,0.5), bottom (d,d,d,0.4), with c = 1, d = 0 normally (light top-left, dark bottom-right); swapped when pressed (`:262-277`).
- Hover: white quad alpha 0.15 over the whole button. Disabled: black quad alpha 0.5 over it (`:291-307`). Caption of a disabled button is `icGray`.
- Our equivalents: `UiTree::addMenuButton`, `Control::background` and `Control::screenStone` in `src/ui/include/kr/ui/widgets.hpp:120-124`.

**TKMBevel** (`controls/KM_ControlsBase.pas:245-276`; `render/KM_RenderUI.pas:314-363`). Colour black, back alpha **0.4** (`DEF_BACK_ALPHA`, `:17`), edge alpha **0.75** (`DEF_EDGE_ALPHA`, `:18`). Fill inset by 1 px; bright edge (0.75*alpha, additive-style blend) on right and bottom, dark edge (black, alpha) on left and top. The render defaults `BEVEL_EDGE_ALPHA_DEF = 1`, `BEVEL_BACK_ALPHA_DEF = 0.5` (`render/KM_RenderTypes.pas:22-23`) apply to calls without alphas (memo, flat buttons, scroll bar uses its own 0.75/0.5). Ours: `ControlKind::Bevel`, `edgeAlpha`/`backAlpha` defaults 0.75/0.4 match.

**TKMShape** (`:280-293`): fill colour then 2 px outline (`LineWidth = 2`), colours set per instance.

**TKMLabel** (`:297-441`): colour default white $FFFFFFFF, disabled $FF888888, text align as given, vertical top, no word wrap, no padding; text is drawn from `AbsTop`.

**TKMImage** (`:471-563`): flag colour $FFFF00FF; `Lightness` 0; hover/Highlight add `0.4 * (over + highlight)` lightness (`CTRL_HIGHLIGHT_COEF_DEF`, `controls/KM_ControlsTypes.pas:17`); texture 0 draws nothing. Default image anchors left+top; `ImageStretch` = all four.

**TKMColumnBox** (`controls/KM_ControlsList.pas:1276-1298`, `:2048-2098`, header `:1234-1272`).

- Header: `TKMListHeader`, **24 px** high, width = list width - 20 (scroll bar) while the bar shows, else full width; one bevel per column (edge 0.75, back 0.5), header text at column left + 4, top = (24 - textHeight) div 2 + 2, width column - 8, left aligned, in the header font given to `SetColumns` (campaigns: `fntOutline`).
- Body: starts below the header, one bevel (edge 1, back 0.5), `fItemHeight` 20, no grid lines (`ShowLines` never set, so false), selection = shape $88888888 plus 1 px outline white when focused, $66666666 plus light-grey outline when not (`common/KM_Defaults.pas:1052-1055`).
- Cell text: x = row left + `COL_PAD_X` 4 + column offset, y = row top + `TXT_PAD_Y` 2 + (20 - textHeight) div 2, list font (`fntGrey` here), left aligned, colour from the row ($FFFFFFFF for the campaign rows, `KM_GUIMenuCampaigns.pas:140`).
- Scroll bar: `TKMScrollBar`, 20 px wide, at the right edge, full list height, style from the list (bsMenu): two 20x20 bsMenu buttons (arrows rxGui 591 up, 590 down), track bevel (edge 0.75, back 0.5) between them, thumb = bsMenu 3D button with no icon. Shown only when rows exceed the visible rows.

**TKMMemo** (`controls/KM_ControlsMemo.pas:112-124`, `:722-779`): bevel with edge **1**, back **0.5** over the box minus the scroll bar; text left aligned in the given font, white, x + 4, y + row*itemHeight + 3, width - 8; own 20 px scroll bar (bsMenu) on the right when the text overflows; text is selectable (caret, selection shape).

## 1. Campaigns list screen (`KM_GUIMenuCampaigns.pas`)

Order is paint order. Parent of every widget below `Panel_Campaigns` is the content panel at (80, 60), 864 x (768 - 100) = 668, `AnchorsStretch` (`:86-89`). Its parent `Panel_CampSelect` is the full page, `AnchorsStretch`. Neither panel draws anything. Behind them: section 0 background.

| # | Widget | Type | Style | Position, size | Font, colour, align | Anchors | libx | Source |
|---|---|---|---|---|---|---|---|---|
| 1 | Header | TKMLabel | | (0,0) 864x20 | `fntOutline`, white, taCenter | centre | TX 228 | `:91` |
| 2 | Campaign list | TKMColumnBox | style bsMenu (scroll bar buttons), list font `fntGrey`, edge 1, back 0.5 | (0,30) 505x540 | header `fntOutline` (white, left, header bevels); cells `fntGrey` white left; columns at x 0/305/405 | centre | headers TX 325, 326, 327 | `:92-99`, `:140` |
| 3 | Preview bevel | TKMBevel | black, back 0.4, edge 0.75 | (519,30) 345x260 | | centre | | `:102` |
| 4 | Preview image | TKMImage | stretched to the box, tex 0 until selection; sprite = the campaign's `BackGroundPic` (rxCustom, first sprite of `images.rxx`) | (523,34) 337x252 | | centre | | `:103-105`, `:174-175` |
| 5 | Description | TKMMemo | bsMenu scroll bar, bevel edge 1 / back 0.5, `ItemHeight` 16, word wrap, selectable | (519,294) 345x276 | `fntGame`, white, left, text offset (4,3) | centre | campaign libx 2 | `:107-110`, `:177` |
| 6 | Hint | TKMLabel | word wrap | (0, 585) 864x40 (list bottom 570 + 15) | `fntGrey`, white, taCenter | centre | TX 795 | `:112-116` |
| 7 | Back | TKMButton | **bsMenu**, rxGuiMain 9 stone | (40,620) 300x30 | `fntMetal`, white, centred | centre | TX 232 | `:118-120` |
| 8 | Start | TKMButton | **bsMenu**, rxGuiMain 9 stone; disabled while no row is selected | (524,620) 300x30 | `fntMetal`, white (grey when disabled) | centre | TX 229 | `:122-124`, `:149-152` |

Hidden or implicit parts: the list's own header (24 px, per-column bevels) and scroll bar are widgets 2a and 2b of the list; the memo's scroll bar likewise. There is no bevel behind the hint or the header label, and no shape.

Ours (`src/menu/src/campaigns_page.cpp:36-59`) differs: header and row heights are both 20 (Remake header 24, row 20); the description is a plain wrapped label (no bevel, no scroll bar, no 4/3 text padding); the preview image is hidden until a campaign image is found (Remake draws the bevel always, image only with tex <> 0, same); the back and start buttons use `addMenuButton`.

## 2. Campaign map screen (`KM_GUIMenuCampaign.pas`)

Parent: `Panel_Campaign`, full page, `AnchorsStretch` (`:94-95`). Drawn on top of the section 0 background.

| # | Widget | Type | Style | Position, size | Font, colour, align | Anchors | libx | Source |
|---|---|---|---|---|---|---|---|---|
| 1 | Map background | TKMImage | stretched; sprite = campaign `BackGroundPic` (rxCustom); resized by `Resize` to 1024*s x min(768, H), centred (s = min(768,H)/768) | (0,0) 1024x768 | | image stretch | | `:96-97`, `:172-173`, `:377-388` |
| 2 | Flags panel | TKMPanel | invisible, scaled by s | (0,0) page size | | stretch | | `:99-100` |
| 3 | Flag x N | TKMImage | rxGuiMain 10 locked / 11 unlocked; highlight (+0.4 lightness) when selected or hovered (hover only if unlocked) | 23x29, bottom-middle pivot at `Maps[i].Flag` | | left+top | | `:103-105`, `:160`, `:181-182`, `:190-191` |
| 4 | Flag number | TKMLabel | not hit-testable; visible only if unlocked | at flag pos + (10, 7), no size, `fntMini`, taCenter; colour `icLightGray2` $FFD0D0D0 by default, else `DIFFICULTY_LEVELS_COLOR[BestCompletedDifficulty]` | | | number i+1 | `:107-109`, `:193-194`, `:268-271` |
| 5 | Path dot x nodes | TKMImage | rxGuiMain 16, centred, 0x0 size, shown one per 5 ticks | at `Maps[sel].Nodes[i]` | | left+top | | `:113-114`, `:277-282` |
| 6 | Scroll panel | TKMPanel | invisible container, 360 x (70 + text height + 70 [+25 if bottom-right and difficulty list]) capped growth, bottom aligned; left (x 0) or right (W-360) by `TextPos` | (0, H - height) | | left+bottom | | `:117-118`, `:287-301` |
| 6a | Scroll image | TKMImage | rxGui **410**, `ClipToBounds`, image anchors left+right+top (+bottom only when the panel exceeds 430 -> stretch) | (0,0) 360x430 in the panel | | stretch | | `:120-123`, `:295-298` |
| 6b | Close | TKMImage | rxGui 52, hover highlight | (300,10) 32x32 | | top+right | | `:125-128` |
| 6c | Mission title | TKMLabel | | (20,46) 325x20 | `fntOutline`, white, taCenter | default | mission title template | `:130` |
| 6d | Briefing text | TKMLabel | word wrap, no scroll bar | (20,70) 323x290 | `fntAntiqua`, white, taLeft | default | libx 10+i | `:132-133` |
| 7 | Restore tab | TKMImage | rxGuiMain 491, hover highlight; shown only while the scroll is closed; top = H - 103 (- 32 if difficulty list) | (W-50, H-103) 30x48 | | bottom+right | | `:135-138`, `:303` |
| 8 | Difficulty label | TKMLabel | **not used by us**, hidden unless the map has levels | (W-250, H-78) | `fntOutline`, white, taRight | left+bottom | TX 1233 | `:140-142` |
| 9 | Difficulty drop list | TKMDropList | **not used by us**, bsMenu | (W-240, H-80) 220x20 | `fntMetal` | left+bottom | hint TX 1173 | `:143-146` |
| 10 | Start Mission | TKMButton | **bsMenu** rxGuiMain 9 | (W-240, H-50) 220x30 | `fntMetal`, white, centred | left+bottom | TX 286 | `:148-150` |
| 11 | Back | TKMButton | **bsMenu** rxGuiMain 9 | (20, H-50) 220x30 | same | left+bottom | TX 232 | `:152-154` |

W and H are the page size (`aParent.Width/Height`, 1024x768 in the design). No bevel, shape or panel image exists on this page other than 6a. The buttons float over the map image, with no backing panel, and their stone is windowed by screen position (section 0), so Back and Start show different texture parts by design.

## 3. Single-player results screen (`KM_GUIGameResultsSP.pas`)

Parent `Panel_Results`, full page (`:392-393`). In a campaign match the page is `grWin`, `grDefeat` or `grCancel`; the controls shown:

| # | Widget | Type | Style | Position, size | Font, colour, align | Source |
|---|---|---|---|---|---|---|
| 1 | Background | TKMImage | rxGuiMain 7, stretched, centre anchors | (0,0) full page | | `:395-399` |
| 2 | Fade | TKMShape | fill $A0000000 (black, 62.5%), outline default `LineColor` (not read) | (0,0) full page | | `:401-405` |
| 3 | Title | TKMLabel | "Victory/Defeat/Mission cancelled" + " - " + mission name + optional " (difficulty)" | (`RESULTS_X_PADDING`, 70) 900x20 | `fntMetal`, white, taCenter, anchors left only | `:407-408`, `:191-210` |
| 4 | Stats backplate | TKMImage | rxGuiMain 18, stretched, centre anchors | (-10,-10) 385x399 in Panel_Stats | | `:414-418` |
| 5 | Stat captions x 10 | TKMLabel | | in Panel_Stats at x 20, width 240, y = running (25 per row, +15 before rows 4, 7, 8, +45 before row 10) | `fntMetal`, white, taLeft | `:420-433` |
| 6 | Stat values x 10 | TKMLabel | initial "00" | x 260, width 80, same y | `fntMetal`, white, taRight | `:432` |
| 7 | Graph tab buttons x 4 | TKMButtonFlat | flat, bevel edge 1 / back 0.5, hover shape $40FFFFFF | in Panel_StatsCharts (400,100): Army (40,0) 208x20 rxGui 53, Citizens (40,22) rxGui 588, Houses (252,0) rxGui 587, Wares (252,22) rxGui 360 | caption `fntGame`, offsets in `:438-468` | `:438-468` |
| 8 | Charts x 4 | TKMChart | one visible | (0,46) 610x574 in Panel_StatsCharts, legend 150 | not read | `:470-488` |
| 9 | More stats | TKMButtonFlat | rxGui 663 | (610-150+2, 0) 150x42 in Panel_StatsCharts | caption offsets (12,-20) | `:490-497` |
| 10 | Continue | TKMButton | **bsMenu** | (30, **570**) 280x30 | `fntMetal` | `:499-501` |
| 11 | Restart | TKMButton | **bsMenu** | (30, 620) 280x30 | `fntMetal` | `:503-505` |
| 12 | Back | TKMButton | **bsMenu** | (30, 670) 280x30 | `fntMetal` | `:507-509` |

**Which buttons show in a campaign match** (`:175-189`):

| Result | Continue (y 570) | Restart (y 620) | Back (y 670) |
|---|---|---|---|
| Win | visible, caption TX 238 "Continue" (`TX_MENU_MISSION_NEXT`) | hidden | visible, TX 232 |
| Defeat, cancel | visible, caption TX 1535 "To Campaign Map" | visible, TX 239 | visible, TX 232 |

Continue is visible when a campaign is active and the result is not replay-end or game-continues. The campaign-mission layout therefore matches our guess of y 570 for Continue, and on a win the row at 620 stays empty. Back goes to the main menu with no campaign id (see campaign-ui.md section 3). Chart and stat panel internals were not verified further.

## Open

- `RESULTS_X_PADDING` value, `TKMChart` look, `TKMShape` default `LineColor` on the fade: not read (budget).
- Exact text of TX 238, 239, 1535 not re-checked in the libx here; taken from campaign-ui.md section 3.
- Our results screen code and `addMenuButton` internals (which stone, whether windowed by position) were not read; check `src/ui` against section 0 before the UI slice.
- Hover/pressed colours of the 3D button follow from section 0 and need no further research.
- Possible discrepancies vs the owner's list: button stone is rxGuiMain 9 for every bsMenu button but windowed by position (so Back and Start look different in Remake too, only their sampling offset); preview has a bevel (0.4/0.75) behind the image; fonts: description `fntGame`, hint `fntGrey`, list header `fntOutline`, list cells `fntGrey`, buttons `fntMetal`.
