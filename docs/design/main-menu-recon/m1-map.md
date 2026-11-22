pinned to commit 87c3f16

# M1 map: main page, GUIMain atlas, menu button, app switch

Mapping slice for M1 of [ADR-0024](../../decisions/0024-main-menu.md) / [main-menu.md](../main-menu.md). Paths relative to the repo root; excerpts trimmed to the load-bearing lines. The wider code map is [code-map.md](code-map.md) (pinned `df387d9`); only lines excerpted here were re-verified.

## 1. Atlas and sprites

**Reading.** `loadUiAssets` reads only GUI_a.rxx (src/game/src/game_ui.cpp:45-51); GUIMain is read nowhere.

```
45  const std::filesystem::path guiPath = dataDir / "Sprites" / "GUI_a.rxx";
46  auto gui = data::readRxx(guiPath, data::RxxLayout::Standard);
47  if (!gui.ok()) { warnNoUi(...); return std::nullopt; }
51  assets.gui = std::move(gui.file.sprites);
```

`UiFiles` (src/game/src/game_ui.hpp:36-43): `gui` (GUI.rxx sprites), `fonts` (`UiFonts = std::array<FntxFont, ui::kFontCount>`), `texts`, `language`, `atlasSet`. `GameUi::create` (game_ui.cpp:143-149) calls `render::UiRenderer::create(assets.gui, houses)` and returns nullopt (game runs without UI) on failure. `treeAssets` (game_ui.cpp:100-114) builds `ui::UiAssets{atlas, spriteSizes = ui::spriteSizesOf(assets.gui, render::uiFlagSprites(houses)), fonts[]}`.

**Atlas map** (src/render/include/kr/render/ui_atlas.hpp:18-38): slots = GUI sprites in order (number n = slot n-1), then 5 flags.

```
20  constexpr explicit UiAtlasMap(std::size_t guiSpriteCount) noexcept : m_guiCount(guiSpriteCount) {}
23  constexpr UiSpriteId gui(std::int32_t number) const noexcept {   // 1-based; kNoUiSprite outside
24      return number >= 1 && number <= m_guiCount ? number - 1 : kNoUiSprite; }
30  constexpr UiSpriteId flag(std::int32_t frame) const noexcept { ... m_guiCount + frame ... }
34  constexpr std::size_t slotCount() const noexcept { return m_guiCount + kUiFlagCount; }
```

**Packing** (src/render/src/ui_renderer.cpp:379-426): `create(gui, houses, pageSize=2048)` builds `archives{gui, flags}`, flattens to `sprites`, `packSprites(archives, pageSize)`, `uploadSpritePages(sprites, layout)`, then `impl->map.emplace(gui.size())` (426). Slots are consecutive over the flattened archives, so a third archive appended after the flags gets slots `gui+5 .. gui+5+guiMain-1`.

```
379 UiRendererCreateResult UiRenderer::create(std::span<const data::RxxSprite> gui,
380                                           std::span<const data::RxxSprite> houses, std::int32_t pageSize) {
383   const std::vector<data::RxxSprite> flags = uiFlagSprites(houses);
384   const std::array<std::span<const data::RxxSprite>, 2> archives{gui, flags};
395   SpriteAtlasLayout layout = packSprites(archives, std::clamp(pageSize, 1, std::max(maxSize, 1)));
424   impl->atlas = uploadSpritePages(sprites, layout);
426   impl->map.emplace(gui.size());
```

`ui::spriteSizesOf(gui, flags)` (src/ui/src/widgets.cpp:100-111) returns sizes in the same slot order, so it must also get the GUIMain archive. `UiAtlasMap` callers: 15 files (grep), mostly `atlas.gui(n)`; `UiAtlasMap{0}` default in `UiAssets` (widgets.hpp:57).

**Proposed change (no ABI worry, all callers are in-tree).** `UiRenderer::create(gui, houses, guiMain = {}, pageSize)`; `UiAtlasMap(guiCount, guiMainCount)` with
`guiMain(n) = n in [1, m_guiMainCount] ? m_guiCount + kUiFlagCount + n - 1 : kNoUiSprite`; `slotCount()` adds `m_guiMainCount`; `spriteSizesOf(gui, flags, guiMain)`; `UiFiles::guiMain`; `UiTree::guiMain(n)` next to `gui(n)` (widgets.hpp:182). Default `guiMain` empty keeps all existing tests green.

**Does `parseRxx`/`readRxx` read GUIMain? Yes, nothing is missing.** Verified from code and the research:
- The .rxx stores already-expanded RGBA; the per-sprite palette table `RX_GUIMAIN_PAL[1..40]` belongs to the `.rx` -> RGBA conversion (docs/research/kam-remake/data-formats.md:65-68), not to the .rxx reader. GUIMain has no team colours (data-formats.md:54), so `hasMask` is 0 per sprite, which the reader accepts (src/data/src/rxx_file.cpp:170-179: `hasMask > 1` is the only error, `mask` read only when 1).
- Layout is `RxxLayout::Standard` (only Units use `WithBodyBounds`; rxx_file.hpp:29-34).
- tests/data/rxx_kam_remake_test.cpp:120-146 "Every KaM Remake .rxx archive parses" iterates every `.rxx` in `data/sprites` (so GUIMain.rxx is covered by that opt-in real-data test; I did not run it).
- Not verified (binary): the sprite sizes of GUIMain #4/#5/#6/#9/#17/#18. menu-shell.md gives logo 423x164, decorations 218x291 and 207x295, frame sized 1071x822; #9 and #17 sizes are an open research point (gui-widgets.md:225-229, "UV clamp vs last texel for a button larger than the sprite"). The existing 3D button code already clamps UVs to the sprite (widgets.cpp:420-423), so #9 follows the same rule as #402; the implementer checks the look in game.

**File in the install** (listing of `D:\Gry\KaM Remake Beta r16397\data\Sprites`): `GUIMain.rxx` (no `GUIMain_a.rxx`, no `.rxa` for it), next to `GUI.rxx`, `GUI_a.rxx`, `GUI.rxa`, `Houses*.rxx/.rxa`, `Trees*`, `Units*`, `Tileset.rxx`. Path in code: `dataDir / "Sprites" / "GUIMain.rxx"` (dataDir = `kamDir / "data"`, game_ui.cpp:41). Note the research (data-formats.md:111-114) loads `<RX>_a.rxx` when soft shadows are on; for GUIMain only `GUIMain.rxx` exists.

## 2. Fonts

`FontId` (src/ui/include/kr/ui/widgets.hpp:38-41):

```
40  enum class FontId : std::uint8_t { Outline, Grey, Metal, Game, Mini, Count };
41  inline constexpr std::size_t kFontCount = static_cast<std::size_t>(FontId::Count);
```

Loading (src/game/src/game_ui.cpp:15-16, 80-91): file name = array entry by `FontId` index, `dataDir/gfx/fonts/<name>.fntx`, `data::readFntx(path, atlasSet)`, any failure aborts all UI.

```
15  constexpr std::array<std::string_view, ui::kFontCount> kFontFileNames{"outline", "grey", "metal", "game", "mini"};
84  dataDir / "gfx" / "fonts" / (std::string(kFontFileNames[i]) + ".fntx");
```

Glyph mode per font (game_ui.cpp:107-110): `Game` and `Mini` are `UiGlyphMode::Mask`, the rest `Multiply`; `firstPage` accumulates over `fonts[i].atlases.size()` and `GameUi` ctor pushes the pages in the same order (game_ui.cpp:121-127). `kFontCount` sizes `UiFonts`, `UiAssets::fonts` and `PanelUi`.

**`fntAntiqua` on disk is `antiqua.fntx`** (listing of `data\gfx\fonts`: `antiqua.fntx` plus `antiqua.1250/1251/1252/1254/1257.fnt`; also unused `arial.fntx`, `consolas8.fntx`). Spec: docs/research/kam-remake/gui-fonts.md:69: "`fntAntiqua` | `antiqua.fntx` | pal0 -> RGB5A1 | coloured glyph x text colour (Multiply)". So: add `Antiqua` to `FontId` before `Count` (Multiply, the default branch), `"antiqua"` to `kFontFileNames`. All `std::array<..., kFontCount>` follow automatically; check that no test pins `kFontCount == 5` (not grepped).

## 3. Widgets

`Control` (widgets.hpp:96-150), the fields a menu button/image/label needs:

```
 98  Box box; ControlId parent; bool visible = true; bool enabled = true; bool down = false;
103  bool flat = false;                       // Button: TKMButtonFlat
108  render::UiSpriteId sprite = kNoUiSprite; // Image, Button icon
114  Anchors anchors;                         // Image: {left,top,right,bottom}; both opposite = stretch, none = centre
115  bool tileX = false; bool tileY = false;  // Image: tiled axis fills the box from its top-left corner
117  float lightness = 0.0F;
125  std::string text;                        // Label, and the caption of a Button (drawn when it has no icon)
126  FontId font = FontId::Outline; TextAlign align = Left; bool wrap; bool middle;
130  std::uint32_t textColor = kWhite;
```

Builders (widgets.cpp:150-188; `addButton` defaults caption font to Metal; `ControlKind` enum widgets.hpp:74-84):

```
150 ControlId UiTree::addImage(Box box, render::UiSpriteId sprite, ControlId parent) {...kind Image, .sprite = sprite}
156 ControlId UiTree::addButton(Box box, render::UiSpriteId icon, ControlId parent) {...kind Button, .sprite = icon, .font = FontId::Metal}
182 ControlId UiTree::addLabel(Box box, std::string text, FontId font, ControlId parent, TextAlign align) {...}
```

**Image stretch / tile / centre** (widgets.cpp:374-395): `placeOnAxis(boxExtent, nativeExtent, anchorLo, anchorHi, tiled)` decides offset and extent per axis; `drawImage` writes a `render::UiSprite`:

```
379 const bool tiled = c.tileX || c.tileY;
380 const Placement px = placeOnAxis(abs.width, native.width, c.anchors.left, c.anchors.right, c.tileX);
381 const Placement py = placeOnAxis(abs.height, native.height, c.anchors.top, c.anchors.bottom, c.tileY);
386 sprite.tiled = tiled;
389 (tiled ? sprite.width : sprite.drawWidth) = px.extent;   // tiled: renderer ignores drawWidth/Height
390 (tiled ? sprite.height : sprite.drawHeight) = py.extent;
```

So: background #17 = `addImage(window box)` with `tileX = tileY = true`; frame #18 = image with anchors `{false,false,false,false}` (centre) in a 1071x822 box at (-18,-18) of the centred panel, or box = native size; decorations #5/#6 = image with box 283x378 / 269x383 and anchors all true (stretch, `drawWidth/Height`). The image box sizes in px come from `UiAssets::spriteSize(slot)`, which needs the GUIMain sizes added in `spriteSizesOf`.

**Button draw** (widgets.cpp:397-473), the part a menu style changes is the background sprite only (research: `bsMenu` uses the same `Write3DButton`, only background GUIMain #9 instead of GUI #402; gui-widgets.md:20, 216). Today it is hard-coded:

```
12-17 constants: kHoverLift 0.4F, kButtonHover 0.15F, kButtonDisabled 0.5F, kStoneBackground = 402, kGray = 0xFF808080U, kLabelDisabled = 0xFF888888U
405  const render::UiSpriteId stone = m_assets.atlas.gui(kStoneBackground);
406  const SpriteSize back = m_assets.spriteSize(stone);
408-423  texel window = 2x magnified, follows the button's screen position, clamped to the sprite (sprite.source = UiTexelRect{...})
428-442  four chamfer quads (chamfer = min(w,h) > 25 ? 3 : 2), shades c1/c2 by `down`
444-454  icon, centred, drawImage(... c.imageEnabled ...)
456-458  if (hover) fillRect white alpha kButtonHover
459-461  if (!c.enabled) fillRect black alpha kButtonDisabled
463-472  caption (only when no icon):
        options.align = TextAlign::Center; options.boxWidth = w;
        options.defaultColor = c.enabled ? c.textColor : kGray;
        const int textHeight = measureText(*source.font, source.atlasSet, c.text).height;
        drawText(list, c.font, c.text, abs.x + d, abs.y + h / 2 - textHeight / 2 + 2 + d, options, w);
```

`drawControl` (widgets.cpp:592-599): `drawButton(list, c, abs, over, c.down || (over && m_pressed == id))` where `over = m_hovered == id && c.enabled`; a disabled button cannot start a press (widgets.hpp:211).

**Menu button style, what is needed.** A `Control` field, e.g. `render::UiSpriteId background = kNoUiSprite` (or `bool menuStyle`), that `drawButton` uses instead of `atlas.gui(kStoneBackground)` (line 405) when set; `addMenuButton(box, caption, parent)` sets it to `atlas.guiMain(9)`, `text`, `font = FontId::Metal` (spec: caption font default `fntMetal`, colour `icWhite`, so the existing `Metal` default and `kWhite` already match). Everything else (hover 0.15 white, disabled 0.5 black overlay + `icGray` caption, chamfer, caption offset, press shift) is the same code path and spec as the game button. Spec rows (docs/research/kam-remake/gui-widgets.md:20-30, Observable):
- `bsMenu` background = GUIMain #9, 2x magnification, UV clamped to the sprite rect, position follows the screen position (line 21).
- Normal: top white 0.70, left white 0.60, right black 0.50, bottom black 0.40; chamfer 2 px, 3 px when `min(w,h) > 25` (350x30 gets 3) (lines 23-24).
- Hover: white overlay 0.15, only when enabled (27). Disabled: black overlay 0.50 and caption `icGray $FF808080` (28). Caption: centred horizontally, vertical `Height/2 - textH/2 + 2`, +1,+1 when pressed, font `fntMetal`, colour white (30). Click sound is out of scope (no audio).

**Pages** (src/ui/include/kr/ui/panel_kit.hpp:15-31): `addPage(tree, box)` = hidden panel; `placePage(tree, page, x, y)` moves it; `showPage(tree, page, shown)` sets `visible` and returns `shown`. A control draws and reacts only while all ancestors are visible (widgets.hpp:93-95), and `box` is relative to the parent, so centring the 1024x768 panel is `placePage(tree, panel, (W-1024)/2, (H-768)/2)` per frame (no anchoring logic in the tree: widgets "anchor in pixels", code-map.md:197-199). The window-filling background and the version label at (8,8) are children of the root, not of the centred panel.

**Colours**: `textColor`, `frameColor` are ABGR `std::uint32_t` (`kWhite`, `kGray` in widgets.cpp:16). Disabled `Label` colour `kLabelDisabled` (not needed here).

### Spec rows for the main page (docs/research/kam-remake/menu-shell.md:30-65, Observable; Remake "Remake" label becomes "Reimagined", deviation #51)

| Element | x,y | size | Detail |
|---|---|---|---|
| Menu panel | centred | 1024x768 (height min(window,768)) | not scaled; line 36, 42 |
| Background | window origin | whole window | `rxGuiMain` #17 tiled; line 37 |
| Frame | -18,-18 on the panel | 1071x822 | #18, centred anchors, drawn on every page; line 38 |
| Version label | 8,8 of the window | | `fntAntiqua`, left; only on the main page; line 39-40 (ours: "KaM Reimagined - <version>") |
| Logo | 300,120 | 423x164 | #4 |
| Label | 512,300 centred | | `fntMetal`, "Reimagined" (literal, not localised) |
| Left decoration | 50,220 | 283x378 (218x291 x1.3) | #5 stretched |
| Right decoration | 705,220 | 269x383 (207x295 x1.3) | #6 stretched |
| Button panel | 337,340 | 350x400 | buttons x=0, 350x30, `bsMenu` |

| y | Button | TX id | English | M1 state |
|---|---|---|---|---|
| 0 | Single Player | 284 | Single Player | enabled, starts the match |
| 40 | Multiplayer | 234 | Multiplayer | disabled |
| 80 | Map Editor | 285 | Map Editor | disabled |
| 120 | Replays | 625 | Replay Viewer | disabled |
| 160 | Options | 235 | Options | disabled until M10 (proposal) |
| 200 | Credits | 236 | Credits | disabled |
| 290 | Exit | 237 | Exit Game | `window.requestClose()` at once, no confirmation |

Resize (menu-shell.md:42): panel keeps 1024 width, height = min(window height, 768), vertically centred; pages are not scaled; background fills the whole window; the minimum window is 1024x768. Esc does nothing on the main page (menu-shell.md:7). Widget textures use `GL_NEAREST` (gui-widgets.md:201; our UiRenderer already samples nearest, ui_renderer.hpp:26-27).

## 4. Application

Constants and creation (src/game/src/application.cpp:61-62, 520-525):

```
61  constexpr int kInitialWidth = 1280;
62  constexpr int kInitialHeight = 720;
520 auto created = platform::Window::create(kInitialWidth, kInitialHeight, std::string(core::engineName()));
```

`platform::Window` (src/platform/include/kr/platform/window.hpp:41-60): `create(width, height, title)`, `pollEvents()`, `input()`, `shouldClose()`, `requestClose()`, `framebufferSize()`, `setTitle`, `swapBuffers()`; resizable; **no minimum-size API** (no `glfwSetWindowSizeLimits` anywhere in src/platform: grep). The 1024x768 minimum is therefore a small `platform` addition (e.g. `Window::setMinimumSize(int, int)`), which is outside M1's file list in the Slices table.

`runApplication` order (application.cpp:497-583) as in code-map.md section 1, with the points that matter for the switch (all verified at these lines):

```
499 auto assets = loadStartupAssets(options, error);       // sim/import data, tileset, trees, houses, units, GUI.rxx
507-511 scenario = loadStartingScenario(...)  or  start = loadStartingMap(...)   // fails the run (return 1) on error
519 auto uiAssets = loadUiAssets(resolveKamDir(options), options.language);        // GUI_a.rxx, texts, fonts
520 auto created = platform::Window::create(...)           // the GL context exists only from here
526 auto terrainRenderer = render::TerrainRenderer::create(assets->tileset, ...)   // needs GL, consumes assets->baseTiles/importData.transitions
537 auto sprites = createWorldSpriteLayer(*assets);
543 ui = GameUi::create(std::move(*uiAssets), assets->houses);                       // UiRenderer needs `houses` (flags) and GL
557 sim::World world = scenario ? ... : buildWorld(*start, assets->sim, matchSeed);
567 assets.reset();
568 GameSession session(...);   580 Application application(std::move(*created.window), options, std::move(session), std::move(ui), inputOptions, description);
582 return application.run();
```

`Application::run` (288-309): `while (!m_window.shouldClose()) { phaseWindow(); beginFrame; phaseInput; phaseSimulation; phaseStatus; phaseEvents; phaseCursor; phaseRender(); ++frames; ... if (m_options.maxFrames && frames >= *m_options.maxFrames) break; }`. `phaseWindow` = `pollEvents()` + `updateLayout()` (321-324); `phaseRender` = `render(); swapBuffers()` (398-401). `phaseInput` Esc: `if (input.wasPressed(Key::Escape) && !m_input.buildOpen() && !m_input.joining()) m_window.requestClose();` (339-344).

**Where the smallest switch fits.** Facts that constrain it: (a) `Window` is created after the heavy asset load and the starting-map load, and the `UiRenderer` (needs GL) is created from `assets->houses`; (b) `assets` is reset at line 567, before the loop; (c) `Application` holds one `GameSession` by value and is constructed only with a ready world; (d) `GameUi` has only the in-game panel (`GameUi::draw` draws `m_panel` then the march image; no way to draw another tree).

Proposal (smallest, no Shell yet): split `runApplication` into two stages and add a pre-match menu loop between them, inside `game` (module `menu` only builds the page and returns a request; it holds no sim types).
1. Order: `loadStartupAssets` -> `Window::create` (move earlier, or keep after the map load if the map is not yet needed) -> `loadUiAssets` (+ GUIMain) -> `GameUi::create`-like step that makes the `UiRenderer`.
2. If `options` select a match (see below), skip the menu. Otherwise run `runMainMenu(window, uiRenderer, fonts, texts, atlas) -> MenuResult {Exit, SinglePlayer}` as its own small loop (`pollEvents`, `tree.update(input)`, draw, `swapBuffers`, `shouldClose`, honour `--frames`). `Exit`: return 0. `SinglePlayer`: continue to today's code with the default generated world (`loadStartingMap` with empty `mapPath`), i.e. the match is built lazily after the click. This needs `loadStartingMap`, `TerrainRenderer::create`, `buildWorld` to run after the menu; `assets` must therefore live until the click (it already does, `assets.reset()` is at 567).
3. `UiRenderer` is currently created inside `GameUi::create` and moved into `GameUi`; the menu needs the same renderer and fonts. Cheapest: create `GameUi` first (as today, line 543, but before the map/world work), give `menu` a draw function over `GameUi`'s renderer + a `UiTree` the menu owns, and hand `GameUi` on to the `Application` after the click. This adds to `GameUi` an accessor `renderer()`/`drawTree(UiTree&, Viewport)`, or a `drawMenu(UiTree&, Viewport)` that builds its list the same way (game_ui.cpp:152-165). Without a UI (`uiAssets` failed) there is nothing to show a menu with: fall through to the match, as `--frames` smoke runs do today.

**Bypassing the menu (decision proposal).** ADR-0024 line 92-93 already decides: `--map` and `--scenario` start a match directly; "the generated test world needs `--map-size` or `--map-seed`"; no arguments open the menu. `--frames` alone must still work: it should run N menu frames (a menu smoke test). Problem: `ApplicationOptions` cannot tell "no flag" from "default value" for the generated world (`mapSeed = kDefaultMapSeed`, `mapWidth = mapHeight = kDefaultMapEdge`, application.hpp:32-36); the parser has local `mapSeedGiven` and `mapSizeGiven` (command_line.cpp:123,149,225-226). Proposal: add `bool startMatch = false;` to `ApplicationOptions`, set in the parser when `--map`, `--scenario`, `--map-seed`/`--seed`? or `--map-size` is given (note `--seed` is the match seed and also fills `mapSeed` at command_line.cpp:138-149: decide whether it counts; a replay of a run needs `--seed` together with the same selection, so it should not by itself skip the menu, which means keeping the two flags apart), and `runApplication` skips the menu when `startMatch`. `--hand`, `--smooth-units`, `--terrain-editor`, `--lang` do not select a match. The usage text (application.hpp:75-78) and README.md:65 (`--frames`) and tests/game/command_line_test.cpp need the new rule (test lines 53-96, 199 pass `--frames`/`--smooth-units` alone: those cases keep parsing, only `startMatch` is new).

**Version string.** There is one source: `kr::core::engineVersion()` returns `{0, 0, 1}` (src/core/src/version.cpp:5-7), `kr::core::engineName()` = "KaM Reimagined" (9-11); CMake `project(... VERSION 0.0.1)` (CMakeLists.txt:3-4) is a second, unlinked copy. The window title already builds `name major.minor.patch` (application.cpp:403-408):

```
404 const auto version = core::engineVersion();
405 std::string title = std::string(core::engineName()) + " " + std::to_string(version.major) + "." + std::to_string(version.minor) + "." + std::to_string(version.patch);
```

The version label can use exactly that: `"KaM Reimagined - 0.0.1"`; M1 does not need a build id. (`core` is a menu dependency, so `menu` can call `engineVersion()` itself.) The two version copies drift; not an M1 concern, listed under open points.

## 5. Module plumbing

`kr_add_module` (cmake/KrModule.cmake:21-36): static library `kr_<name>`, alias `kr::<name>`, PUBLIC include dir `include`, PRIVATE `src`, each `DEPS` linked PUBLIC, `-Werror` warnings.

Existing module for shape, src/ui/CMakeLists.txt (all):

```
kr_add_module(ui
        DEPS core platform data render
        SOURCES
        src/army_panel.cpp
        ...
        src/widgets.cpp)
```

src/CMakeLists.txt (all): `add_subdirectory(core) ... render ... ui ... game ... app` in dependency order; add `add_subdirectory(menu)` after `ui` and before `game`. src/game/CMakeLists.txt:1-2 has `DEPS core platform data sim content render ui`; add `menu` there (`game` may depend on "wszystkie powyzej", overview.md:54). Module headers `src/menu/include/kr/menu/*.hpp`, namespace `kr::menu`.

Overview entry (docs/architecture/overview.md:40-58, Polish, the `menu` row already exists since the ADR; M1 only changes it if the real DEPS or text differ):

```
53 | `menu` | Strony menu głównego (główna, jeden gracz, lista map, wczytanie, opcje, błąd); zwraca własne żądania, niczego nie czyta ze stanu symulacji, [ADR-0024](../decisions/0024-main-menu.md) | core, platform, data, render, ui, content |
58 Moduły dodajemy do builda dopiero, gdy dostają prawdziwy kod. Krawędź spoza tabeli wymaga ADR-a.
```

**Boundary test.** Script tests/ui/no_sim_include.cmake (all, 27 lines): takes `-DUI_DIR=<src/ui>`, globs `*.hpp *.cpp *.h *.inl` recursively (fails if none, so it cannot pass vacuously), and `file(STRINGS ... REGEX "^[ \t]*#[ \t]*include[ \t]*[<\"][ \t]*kr/sim/")` per file, fatal on any hit. Registration, tests/CMakeLists.txt:167-168:

```
167 add_test(NAME ui.boundary.no_sim_include
168     COMMAND ${CMAKE_COMMAND} -DUI_DIR=${PROJECT_SOURCE_DIR}/src/ui -P ${CMAKE_CURRENT_SOURCE_DIR}/ui/no_sim_include.cmake)
```

Simplest for `menu`: generalise the script (variable `MODULE_DIR` and the module name in the messages; keep `UI_DIR` accepted or change the ui registration too), register `menu.boundary.no_sim_include` the same way, and put the script in tests/menu/ or reuse tests/ui/. Why the script and not the linker: CMake links deps PUBLIC, so `kr/sim/` is reachable through `content` and `render`, and the compiler would not object (the comment at no_sim_include.cmake:1-3). Note: `menu` depends on `content`, which depends on `sim` (overview.md:52): `menu` may link it but must not include `kr/sim/`; M1 uses nothing from `content` (the map list comes in a later slice), so M1's DEPS could stay `core platform data render ui` and add `content` with M5.

## 6. Texts

`data::LocalizedTexts` (src/data/include/kr/data/localized_texts.hpp:21-32): chosen language, fallback, English; `text(id)` returns the first non-empty text or `~~~String <id> out of range!~~~`; `find(id)` returns `const std::string*` or nullptr.

```
29 [[nodiscard]] std::string text(std::uint32_t id) const;
32 [[nodiscard]] const std::string* find(std::uint32_t id) const noexcept;
```

`UiFiles::texts` (game_ui.hpp:39) is loaded in `loadUiAssets` (game_ui.cpp:72-78: `data::loadLocalizedTexts(dataDir, assets.language)`) and today moved into `PanelUi` (`m_panel(treeAssets(...), std::move(assets.texts))`, game_ui.cpp:120); `GameUi::texts()` returns it (game_ui.hpp:66). Existing use: `m_texts.text(kBackHintText)` (src/game/src/panel_ui.cpp:42). So the menu takes `const data::LocalizedTexts&` and calls `texts.text(284)` etc. Since `UiFiles::texts` is moved into `PanelUi` before the menu would use it, the menu reads `GameUi::texts()` (needs `GameUi` built first) or the texts are copied out before the move.

## Design findings

- **No blocker.** `readRxx(..., Standard)` reads GUIMain.rxx as is; the palette table is a `.rx` import concern. Only the sprites sizes are unverified (binary).
- **Size and split.** M1 as listed is over the slice limit (atlas + `UiAtlasMap` + `spriteSizesOf` + `UiFiles` + font + `drawButton` style + new module with page, build wiring, boundary test + app split + CLI rule + window minimum). Proposed split:
  - **M1a (~150 lines, `render/ui_atlas*`, `ui/widgets*`, `game/game_ui*`, tests):** `UiAtlasMap::guiMain`, `UiRenderer::create(gui, houses, guiMain)`, `spriteSizesOf` + `UiFiles::guiMain` read from `GUIMain.rxx`, `FontId::Antiqua` (+ `antiqua.fntx`), menu button background (`Control` field + `addMenuButton`). Verifiable by a GPU test (existing `tests/render/ui_gpu_test.cpp`) and the draw-list tests.
  - **M1b (~200 lines, new `src/menu/`, cmake, `game/application*`, `game/command_line*`, tests):** `kr::menu` main page (background, frame, logo, decorations, label, version, seven buttons, Exit), the menu loop before the match with `ApplicationOptions::startMatch`, default window 1024x768, boundary test.
  - **Optional M1c:** `platform::Window` minimum size 1024x768 (`glfwSetWindowSizeLimits`), if the owner wants the minimum enforced in M1; otherwise the layout still works because the panel is placed per frame with the window clipped.
- **Open decisions** (for the orchestrator/owner): (1) Options button in M1: disabled until M10 (the proposal) or hidden; (2) what counts as "a match was selected" for the menu bypass: `--map`, `--scenario`, `--map-seed`, `--map-size` (ADR text) but `--seed` separately, and `--frames` alone runs the menu; (3) `menu` DEPS in M1: `content` is not used until the map list, the brief lists it (the overview row too); (4) the 1024x768 minimum needs a `platform` change outside the M1 file list; (5) default `--lang` is `"pol"` (application.hpp:54), so the menu shows Polish captions by default (TX ids exist in `text.pol.libx`; not verified), versus the Remake default; (6) window creation moves before the starting-map load or after; (7) two version copies (CMake and `engineVersion()`).
- **Hazards for the implementer.** `UiAssets::atlas` defaults to `UiAtlasMap{0}` (widgets.hpp:57), so a tree built without GUIMain gets `kNoUiSprite` and draws nothing for those images (safe). `GameUi` moves after construction while the tree points at `m_fonts` on the heap (game_ui.hpp:76), so a menu `UiTree` must also take fonts from the same heap object. The title is rewritten each second by `TitleStats` (application.cpp:69-104): the menu loop sets its own title or leaves the engine name.
