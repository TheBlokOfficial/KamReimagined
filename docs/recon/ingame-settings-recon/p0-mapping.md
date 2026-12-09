# P0 mapping: in-game settings scroll and minimap widget

Mapping for queue row P0 (`docs/status.md`). Spec for part A (the form, widget table): [research.md](research.md) sections 1.2-1.3 plus this file. Paths relative to the repo; Remake paths under `D:\Projekty\kam_remake_ref\src`. Tags: **O** Observable, **I** Internal. I could not read binaries or run code: sprite sizes are inferred (marked).

## Size and split

| Part | Read (lines beyond the excerpts below) | Write | Notes |
|---|---|---|---|
| A scroll + slider label | ~120 | ~15 | two one-line fixes, no new widget |
| B minimap widget | ~500 | ~170 | new `ControlKind`, draw, hit test, input, PanelUi/GameUi/GameInput rewiring, remove `showsMinimap` |
| Total | **~620 / ~190** | | fits sonnet 150k: lines ~12k tokens, 88k fixed, 40k build/test |

Proposal: **one slice, two commits** (A first, trivial and checkable at once; B second). They share `panel_ui.cpp` and the settings popup draw order, which B changes, so separate agents would conflict. If the owner wants A shipped alone, A is a 15-line change.

## A. Root cause of the oversized scroll

Fact: sprite guiMain 18 is drawn by the menu as a 1071x822 frame at (-18,-18), no anchors (native size):
`src/menu/src/menu.cpp:15` `ui::addIcon(tree, {-18, -18, 1071, 822}, page)`; `src/ui/include/kr/ui/panel_kit.hpp:89-93` (`addIcon` sets all anchors false, comment line 88: "drawn at its own size, centred in the box, never stretched"); Remake `docs/research/kam-remake/menu-shell.md:38`. Native size 1071x822 is therefore inferred (not read from the binary); fallback rxGui 409 native size not determined (used at `src/game/src/panel_ui.cpp:126,141` with a `kMessageWindowWidth` x `kMessageScrollHeight` box).

Our form image is created with default anchors and a box set later:

```
src/game/src/panel_ui.cpp:447
        m_settingsForm = m_tree.addImage({}, m_tree.guiMain(kSettingsFormSprite), m_settingsRoot);
src/game/src/panel_ui.cpp:471
        m_tree.control(m_settingsForm).box = {formX, formY, kSettingsFormWidth, kSettingsFormHeight};
src/ui/include/kr/ui/widgets.hpp:97-102
    struct Anchors {
        bool left = true;
        bool top = true;
        bool right = false;
        bool bottom = false;
    };
src/ui/src/widgets.cpp:45-56
        Placement placeOnAxis(int span, int native, bool nearAnchor, bool farAnchor, bool tiled) {
            if (tiled || (nearAnchor && farAnchor)) {
                return {0, span};
            }
            if (nearAnchor) {
                return {0, native};
            }
            ...
src/ui/src/widgets.cpp:668-675 (drawImage)
        const SpriteSize native = m_assets.spriteSize(c.sprite);
        ...
        const Placement px = placeOnAxis(abs.width, native.width, c.anchors.left, c.anchors.right, c.tileX);
        const Placement py = placeOnAxis(abs.height, native.height, c.anchors.top, c.anchors.bottom, c.tileY);
```

Left+top only means the sprite is drawn at its native size from the box's top-left corner; the 670x640 box is ignored. Check by numbers: 1071/670 = 1.60 and 822/640 = 1.28, exactly the owner's "~1.6x wider, ~1.3x taller", with the empty part on the right and bottom. The popup recipe sets stretch anchors, ours does not:

```
src/ui/src/popup.cpp:30-31
        const ControlId background = tree.addImage(form, tree.guiMain(15), popup.root);
        tree.control(background).anchors = {true, true, true, true};
```

Remake (**O**): `controls/KM_ControlsForm.pas:119-121`
```
  Image_Background := TKMImage.Create(Self, 0, 0, desiredWidth, desiredHeight, BG_ID[fBackground], BG_RX[fBackground]);
  Image_Background.AnchorsStretch;
  Image_Background.ImageStretch;
```
Form size (`KM_ControlsForm.pas:99-100`): width = content + 2*side, height = content + top + bottom; fbYellow margins side 35, top 80, bottom 50 (`:153,161,169`); BG table `:94-95` (fbYellow = rxGuiMain 18, fbScroll = rxGui 409, fbGray = rxGuiMain 15). Position `:101-102` centred, `Max(0, ...)`. Items panel `:132` at (margin side, margin top), size form minus margins. Caption `:140` label at (0,-25) in items panel, width = panel width, height 20, `DEFAULT_CAPTION_FONT`, taCenter. Game form call `gui/pages_common/KM_GUICommonGameOptions.pas:50-52`: content 600x510, `fbYellow`, no cross, no content bevel, `CapOffsetY := -5`.

Our constants already match (`src/game/include/kr/game/panel_ui.hpp:105-114`: sprite 18, margins 35/80/50, form 670x640, title y -30, dim extent 5000), the content is 600x510 (`src/menu/include/kr/menu/game_options_page.hpp:18-19`). So the geometry is right; only the stretch is missing.

**Fix A1:** after `panel_ui.cpp:447` set `m_tree.control(m_settingsForm).anchors = {true, true, true, true};`.

Owner's "~330x310 at 1x" figure does not match any Remake number (the form is 670x640 at 1x, content 600x510); treat the owner's estimate as a visual guess and take the Remake numbers above. Close button: ours at (0, 510-30-20 = 460) of the items panel (`src/menu/src/game_options_page.cpp:134`), Remake the same (research.md 1.3); with the stretch fix it sits 50+20 px above the form's bottom edge as in Remake.

### Slider label font and colour

Remake `controls/KM_ControlsTrackBar.pas:80-81` `Font := fntMetal; SliderFont := fntMetal;`, `:233` `TEXT_COLOR: array [Boolean] of TColor4 = ($FF888888, $FFFFFFFF)` (disabled grey, enabled white, multiplies the font's own colours), caption drawn at `:247` `WriteText(AbsLeft, AbsTop, capWidth, fCaption, fFont, taLeft, TEXT_COLOR[Enabled])`, thumb value `:261` in `SliderFont`.

Ours: `src/ui/src/widgets.cpp:222-227`
```
    ControlId UiTree::addTrackBar(Box box, int maxValue, ControlId parent) {
        const ControlId id = add(ControlKind::TrackBar, box, parent);
        m_controls[id].maxValue = std::max(maxValue, 1);
        m_controls[id].font = FontId::Grey;
        return id;
    }
```
and the caption is drawn in `c.font` (`widgets.cpp:850-856`), the thumb value always in Metal (`:874-878`). Root cause: the track bar caption defaults to the Grey font (the other widgets add Metal: checkbox `:240`, radio `:246`). Other callers: `src/menu/src/section_layout.cpp:73` (main-menu options, also Remake's Metal), `src/ui/src/ratios_panel.cpp:35` (house ratios; its caption is empty or its own, not verified).

**Fix A2:** set `control.font = ui::FontId::Metal;` in `Block::slider` (`src/menu/src/game_options_page.cpp:43-51`), or change the default in `addTrackBar` after checking `section_layout.cpp:73` and `ratios_panel.cpp:35` (menu options sliders should be Metal too in Remake: `KM_GUICommonOptions.pas` creates the same `TKMTrackBar` without setting `Font`). Recommended: the default, plus a look at the ratios panel.

### Widget table (lossless; sizes are 1x logical px; positions in the items panel unless marked "form")

Container chain (Remake `KM_ControlsForm.pas:99-142`, ours `panel_ui.cpp:441-476`):

| Widget | Type / style | Sprite | Font | Colour | Align | Anchors | Position | Size | Source |
|---|---|---|---|---|---|---|---|---|---|
| Dim | TKMBevel default (black, back 0.4, edge 0.75) | none | | | | default | (-5000,-5000) in form | 10000x10000 | CF:117; ours panel_ui.cpp:444-446 |
| Form background | TKMImage, stretched | rxGuiMain 18 | | | | all four | (0,0) in form; form centred in the window, `max(0, (W-670)/2)` and `max(0, (H-640)/2)` | 670x640 | CF:119-121,99-102 |
| Items panel | TKMPanel | none | | | | all four | form (35,80) | 600x510 | CF:132 |
| Caption | TKMLabel TX 1531 | | Outline | white default | center | default | (0,-30) (`-25` + `CapOffsetY -5`) | 600x20 | CF:140; GCGO:52 |
| Settings panel | TKMPanel | none | | | | default | (0,0) | 600x510 | GCGO:54 |

Sections (each: a header label at (6,0) 270x20, Outline, taLeft, white, default anchors; a TKMBevel at (0,20) of 280 x (h-20), default black 0.4/0.75, default anchors; margins: rows at x 10, 256-260 wide; positions within the section; section origin in the settings panel):

| Section origin (x,y) / height | Row | Type / style | Font | Colour | Position | Size | Source |
|---|---|---|---|---|---|---|---|
| Graphics (0,0) h125 | HD movements TX 1516 | TKMCheckBox, disabled placeholder | Metal | white; disabled 0xFF888888 | (10,30) | 260x20 | GCO:294 |
| | HD animations TX 1526 | CheckBox | Metal | same | (10,50) | 260x20 | GCO:298 |
| | Brightness TX 306 | TKMTrackBar 0..20, caption top, strip 20 high at y+20, thumb gui 132 | Metal (caption and value) | white; disabled 0xFF888888 | (10,70) | 256x40 | GCO:302,314; CT:233-261 |
| Sound (0,143) h175 | SFX TX 118 | TrackBar 0..20 | Metal | white | (10,27) | 256x40 | GCO:374,378 |
| | Music TX 121 | TrackBar | Metal | white | (10,77) | 256x40 | GCO:375,379 |
| | Disable music TX 304 | CheckBox | Metal | white | (10,127) | 256x20 | GCO:376 |
| | Shuffle TX 593 | CheckBox | Metal | white | (10,147) | 256x20 | GCO:377 |
| Video clips (0,336) h95 | Enable 1399 / Stretch 1400 / Startup 1401 | CheckBox x3, placeholders | Metal | white | (10,30),(10,50),(10,70) | 260x20 | GCO:334-338 |
| Controls (300,0) h120 | Scroll speed TX 591 | TrackBar 0..20 | Metal | white | (10,27) | 256x40 | GCO:396 |
| | Key bindings TX 838 | Button bsMenu (ours: omitted, space left) | Metal | white | (10,77) | 260x30 | GCO:401 |
| Gameplay (300,143) h205 (+20 per wrapped line) | Autosave 123, At end 1221, Savepoints 1429, Ware distribution 1600 | CheckBox x4 | Metal | white | (10,27),(10,47),(10,67),(10,87) | 256x20 (wrapped: +20) | GCO:437-448 |
| | Players colors TX 1248 | TKMLabel | Metal | white | (10,topLabel) | 256x20 | GCO:464 |
| | Colour mode TX 1249-1251 | TKMRadioGroup Metal, 3 items, placeholder | Metal | white | (10,topRadio) | 256x60 | GCO:469 |
| Mods (300,gameplay bottom+8) h50 | Snow houses TX 1405 | CheckBox placeholder; header TX 1404 + ":" | Metal | white | (10,27) | 256x20 | GCO:532-535 |
| Close | Button bsMenu TX 1117 | stone gui main 9 (`kMenuBackground`) | Metal | white | (0,460) in settings panel | 280x30, anchors Left | GCO:227-229 |

Ours matches these rows in `game_options_page.cpp:72-136` except the two defects above (checkbox, label, bevel and button code reviewed there; checkbox font `widgets.cpp:240`, text `:898-917`). Disabled rows draw grey `kLabelDisabled = 0xFF888888` (`widgets.cpp:18`), as Remake.

## B. Minimap

### Where it is drawn and how it is wired now

```
src/game/src/game_ui.cpp:224-241
    void GameUi::draw(render::Viewport framebuffer, const std::optional<MarchImage>& march) {
        m_list.clear();
        const std::int32_t height = framebuffer.height * 100 / m_scale; // logical, the UI's pixels
        m_panel.relayout(height);
        m_panel.draw(m_list, height);
        if (m_panel.showsMinimap()) {
            m_list.image({kMinimapX, kMinimapY, kMinimapSize, kMinimapSize});
            const std::int32_t factor = render::UiRenderer::rasterFactor(m_scale);
            for (const std::optional<MinimapSegment>& edge : m_minimapView) {
                if (edge) {
                    m_list.fillRect({kMinimapX + edge->x0 / factor, kMinimapY + edge->y0 / factor,
                                     edge->x1 / factor - edge->x0 / factor + 1,
                                     edge->y1 / factor - edge->y0 / factor + 1, render::UiColor{}});
                }
            }
        }
```
The minimap is drawn after the whole tree, so it is above everything the tree draws (including the settings dim). This is why `showsMinimap()` exists:

```
src/game/include/kr/game/panel_ui.hpp:494-501
        // Whether the page in view shows the minimap: not the full-window Options and results pages, ...
        [[nodiscard]] bool showsMinimap() const noexcept {
            const auto open = [this](ui::ControlId root) {
                return root != ui::kNoControl && m_tree.control(root).visible;
            };
            return !open(m_settingsRoot) && !open(m_resultsRoot);
        }
```
`showsMinimap` callers: only `game_ui.cpp:229` (grep over `src`). Its comment is stale: the settings form is no longer full-window opaque (dim bevel, `panel_ui.cpp:444-446`), so Options page and form now should show it, as Remake (Remake: `MinimapView` is a child of `Panel_Main`, created right after `Sidebar_Top/Middle` images, `gui/KM_InterfaceGamePlay.pas:847-853`, at (10,10) 176x176; disabled, not hidden, during cinematics `:1519`; **O** the form's dim bevel is created later and draws over it, research.md 1.1).

The image and view data come from other places (stay as they are, only the draw moves):
- `src/game/src/game_ui.hpp:98-108` `minimapImageSize()` (= 176 * `UiRenderer::rasterFactor(m_scale)`), `setMinimapImage`, `setMinimapView(const MinimapViewEdges&)`; members `:168-169` `m_minimapView`, `m_minimapSide`; `game_ui.cpp:255-261` uploads via `m_renderer.setDynamicImage`.
- `src/game/src/match_screen.cpp:661-683` rebuilds the image and sets the view edges.
- `src/render/include/kr/render/ui_draw_list.hpp:154-177` `UiImage` (the renderer's dynamic image stretched over a logical rect, nearest) and `UiDrawList::image`.
- Constants `src/game/include/kr/game/panel_layout.hpp:23-26` `kMinimapX = 10`, `kMinimapY = 10`, `kMinimapSize = 176`.

### Input now

```
src/game/src/panel_ui.cpp:811-838
        {
            const auto factor = static_cast<float>(m_scale) / 100.0F;
            const platform::PointerPosition pointer = input.pointer();
            result.overMinimap = input.pointerInside() &&
                                 pointer.x >= static_cast<float>(kMinimapX) * factor && ... (176 box)
            const bool pressed = input.wasPressed(platform::MouseButton::Left);
            if (input.focusLost() || (!pressed && !input.isDown(platform::MouseButton::Left))) {
                m_minimapDrag = false;
            } else if (pressed && result.overMinimap) {
                m_minimapDrag = true;
            }
            if (result.overMinimap && input.wasPressed(platform::MouseButton::Right)) {
                result.minimapOrder = PointerPosition{pointer.x / factor - kMinimapX, pointer.y / factor - kMinimapY};
            }
            if (m_minimapDrag) {
                result.minimapAim = PointerPosition{...same...};
                m_minimapDrag = input.isDown(platform::MouseButton::Left);
            }
        }
```
This is raw-pointer code beside the tree: it ignores the tree's modal and hit-testing, so a click on the minimap's spot while the settings form (modal) or another popup is open still aims the camera. Found, not in the brief: B fixes it for free when the hit test goes through the tree.

Consumers: `src/game/include/kr/game/panel_ui.hpp:62-69` (`PanelUpdate::overMinimap`, `minimapAim`, `minimapOrder`; all in logical px relative to the image); `src/game/src/game_input.cpp:354-377` (aim -> `centreCamera`, order -> march order via `minimapAimTile`), `:124` and `:336,354` (`m_wheelOnMinimap`: wheel zooms from the map centre), `game_input.hpp:131-133,271-273`. Also `m_minimapDrag` at `panel_ui.hpp:630`. These consumers can stay unchanged if `PanelUi::update` keeps filling the same three fields from the widget.

### What the widget needs (tree facts)

- `ControlKind` enum `src/ui/include/kr/ui/widgets.hpp:79-95`: add `Minimap`. `Control` fields (`:104-160`): box, visible, enabled, hint, interactive (no minimap field today; the view rect edges need a place: a `UiTree` map like `m_charts` or a setter that stores them on the control).
- Draw order is creation order (`m_order`); the widget created right after `m_bottom` / swords images (`panel_ui.cpp:18-19`) and before tab row (`:28-32`) matches Remake (`IGP:847-853`), so the settings dim (created in `attachSettings`) and the results wall (`panel_ui.cpp:188-198`) draw over it by order; no visibility flag is needed (the results wall is an opaque guiMain wall, `:190`, so it hides it; confirm in game).
- Draw switch `src/ui/src/widgets.cpp:1278-1320`: add `case ControlKind::Minimap` emitting `list.image({abs.x, abs.y, abs.width, abs.height})` plus the edge `fillRect`s (the edges are in image pixels; divide by the raster factor as `game_ui.cpp:233-239` does, so the tree needs the factor or GameUi passes edges already in logical px).
- Hit test `widgets.cpp:465-483`: `takes` lists kinds; add `Minimap` (or set `interactive`), under a modal only the modal subtree counts (`:456-471`), which is the wanted behaviour. `UiTree::update` (`:521-`): hover = `m_hovered`; the drag logic for track bars (`:540-564`) is the pattern: left press on the widget sets `m_pressed`, the held button continues, `focusLost` cancels. Right press: `clickable` (`:442-450`) plus the `UiClick` loop (`:601-`) already supports the right button for Button/Image kinds.
- `src/game/src/panel_ui.cpp` also: `relayout` (`:483-506`) needs no change (fixed position (10,10)); wheel-over-minimap = `m_tree.hovered() == minimap` (check that accessor exists).
- GameUi: drop the `if (showsMinimap())` block in `draw`, call `m_panel` setters for the view edges and image presence; `m_list.image` currently draws the renderer's single dynamic image, so the widget draws only when an image exists (`m_minimapSide > 0`; today it draws before the first `setMinimapImage` too, check blank behaviour).
- Tests: `tests/game/minimap_test.cpp` covers the minimap maths only (not UI); CLAUDE.md asks for no layout/pixel tests; none required. A `UiTree` test for modal blocking is optional.

### Slice plan

1. Commit A: anchors on `m_settingsForm`, Metal caption font for the options sliders (and decide the `addTrackBar` default). Owner check: scroll hugs the content 670x640, Close near the bottom edge, slider captions in the metal look.
2. Commit B: minimap widget, remove `showsMinimap()`, wire input through the tree (fixes the click-through under modals), dim now covers the minimap. Owner check: minimap visible under Options tab and settings form (dimmed), results page covers it; drag and right-click orders still work; wheel over it zooms.
