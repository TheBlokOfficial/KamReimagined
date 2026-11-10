# Sprite soft shadows: Remake vs ours

Scope: why our sprites might show checkerboard shadows while Remake r16397 shows smooth ones. Paths `Ref\` = `D:\Projekty\kam_remake_ref` (checkout `c24539f`), `Inst\` = `D:\Gry\KaM Remake Beta r16397`. Tags: [O] observable, [I] internal (from code). Binary files were not read; layouts come from code.

**Headline.** The guess is half right. The original KaM sprites do encode shadows as a black checkerboard, and Remake converts them to soft alpha. But the conversion is **baked offline into `*_a.rxx` / `*.rxa`, which the installation already contains**, and our game **already loads `Trees_a.rxx`, `Houses_a.rxx`, `Units_a.rxx` and renders RGBA8 with straight alpha**. By the code alone we should already show soft shadows. The cause of the checkerboard the owner sees is therefore NOT identified (see Open points); a fix cannot be sized until it is.

## 1. Remake: storage and conversion

**Storage [O/I].** Plain `Houses.rxx`, `Units.rxx`, `Trees.rxx` (and `GUI.rxx`) keep the original shadow as pixels of pure black `$FF000000` in a checkerboard; non-black opaque pixels are the object (`Ref\src\utils\algorithms\KM_SoftShadows.pas:69-89`, comment "old style KaM checkerboard shadows", `Ref\src\res\KM_ResSprites.pas:383`). Installed files in `Inst\data\sprites\`: `Houses.rxx`, `Houses_a.rxx`, `Houses.rxa`, same trio for `Units` and `Trees`, `GUI.rxx` + `GUI_a.rxx` + `GUI.rxa`, plus `GUIMain.rxx`, `Tileset.rxx` (no `_a`, no `.rxa`) (Glob of the install). `_a.rxx` = same sprites with soft shadow in the alpha channel; `.rxa` = `_a` content plus interpolated "HD animation" frames (`Ref\Utils\RXXPacker\KM_RXXPacker.pas:195-214`; also [animation-interpolation.md](animation-interpolation.md)). Not verified at byte level that the installed `_a` files contain the softened alpha; the packer code says so.

**Algorithm, `TKMSoftShadowConverter` [I]** (`KM_SoftShadows.pas`):
- Constants: `BLUR_RADIUS = 2.0`, `SHADING_LEVEL = 150` (alpha of full shadow out of 255, about 59%) (`:40-41`).
- Shadow candidate (`IsShadow`, `:98-132`): in "only shadows" mode a pixel is black iff it equals `$FF000000`; in "whole" mode any non-transparent pixel counts as black. A black pixel next to transparency is shadow if more than 2 of its 4 neighbours are transparent-or-object; a transparent pixel next to black is shadow if more than 2 of its 4 neighbours are non-transparent. This fills both halves of the checkerboard.
- Clean-up (`PrepareShadows`, `:342-366`): a non-object shadow pixel with exactly one shadow-ish 4-neighbour pattern (`ShadowsNearby = 1`) is dropped, which removes isolated specks.
- Alpha (`GetBlurredShadow`, `:191-225` and `:273`): for each shadow-or-transparent non-object pixel, a cone blur over a 5x5 window with weight `2.0 - distance` (centre 2, axial neighbour 1, diagonal 0.59); numerator sums weights of cells that are shadow or opaque (object counts as shadow, so the shadow fades under objects and blurs outward at edges), denominator sums all weights in range even outside the image; result 0 if no real shadow cell was in the window. `alpha = min(Round(blur * 150), 255)`.
- Colour: "only shadows" mode writes RGB 0 (black) with that alpha and leaves object pixels untouched; "whole" mode (smoke, flames, thought bubbles, death animations) keeps the pixel colour, filling transparent gaps with the average of up to 8 neighbours (`:276-298`, `:227-251`).
- Reads from a copy so writes do not feed later reads (`:264-267`, `:304`).

**Which sprites [I]** (`KM_ResSprites.pas:309-348`, and the packer `KM_RXXPacker.pas:149-193`):
- Houses: all sprites shadow-only, except ids 889-892 (smoke) and 1615-1638 (flames) which are "whole".
- Units: all shadow-only; thought bubbles 6251-6322 and every frame of every human death animation are "whole" (first whole, then shadow-only pass in the packer).
- Trees (map objects): all, shadow-only.
- GUI: only ids 105-128 (field plans), 249-281 (house tablets), 461-468 (field fences), 660 (woodcutter point sign). "Shadow softening messes up other rxGui sprites".
- Not converted: `Tileset`, `GUIMain`, campaign `images.rxx`, terrain tiles.
- Extra post-passes at load: `RemoveSnowHouseShadows`, `RemoveMarketWaresShadows` use the same converter to delete shadow pixels (`KM_ResSprites.pas:437-454,555-568`); the converter also computes `SizeNoShadow` (unit body bounds, `KM_SoftShadows.pas:149-169`), which our `RxxSprite::bodyBounds` mirrors.

**When it runs [I].** Three places:
1. Offline in Utils\RXXPacker: `SoftenShadowsRange` then `SaveToRXXFile(..._a.rxx)` and optionally `.rxa` (`KM_RXXPacker.pas:148-214`). This is what the installation ships.
2. At runtime only for modder PNG overrides from the `Sprites` / `Modding graphics` folders (`OverloadGeneratedFromFolder` / `OverloadRXDataFromFolder`, `KM_ResSprites.pas:987-989,1054-1056`).
3. Never on the plain `.rxx` at load time.

**Setting [I/O].** `GFX.AlphaShadows` (XML attribute `AlphaShadows`, default `True`) (`Ref\src\settings\KM_GameSettings.pas:25,406,611`). When True the loader tries `<RX>.rxa`, else `<RX>_a.rxx`, else `<RX>.rxx` (`KM_ResSprites.pas:1968-1976,2033-2043`); textures are RGBA8 for Trees/Houses/Units/GUI/Tiles (`:1300-1303`). When False it loads plain `.rxx` with RGB5A1 textures, i.e. the black checkerboard. Prior research reached the same: [map-objects-render.md](map-objects-render.md) section 4 rows at lines 91-102.

**After r16397.** Top section of `Ref\Changelog.txt:17-21` lists only terrain-connectivity, replay and animal fixes; nothing about shadows. (Earlier, line 311, "Fixed soft shadows generation bug that lead to wider shadows" predates r16397; whether the shipped `_a` files were rebuilt after it is unknown.)

## 2. Ours: import and treatment today

[I] There is no importer step for sprites: the game reads Remake's files directly at startup (`src\game\src\application.cpp:208-247`):
- `Trees_a.rxx`, `Houses_a.rxx` (layout Standard), `Units_a.rxx` (layout WithBodyBounds), `GUI.rxx` (plain, for world cursor marks, `:249-251`). Failure to read only logs a warning and skips drawing; there is no fallback to the plain `.rxx`.
- Reader `src\data\src\rxx_file.cpp` (inflates zlib; RGBA straight alpha, 4 bytes per pixel, `src\data\include\kr\data\rxx_file.hpp:58`); no shadow logic, no alpha edits, no palette step.
- Upload: `GL_RGBA8` atlas, nearest filtering (`src\render\src\sprite_atlas_gl.cpp:29,38-39`, `:16-17`).
- Draw: shader `texelFetch` (nearest), `fragColour = vec4(base.rgb * base.a * (1-mask) + team*mask, ...)`, blend `ONE, ONE_MINUS_SRC_ALPHA`, no alpha discard (`src\render\src\sprite_renderer.cpp:73-89,453-454`). So the alpha channel of `_a` sprites is honoured; a 0..150 alpha ramp would render as a soft shadow.
- Tests check geometry only: `tests\data\rxx_kam_remake_test.cpp:148` (Units_a has same geometry as Units), none check alpha values (Grep for alpha/shadow in those tests: no hits).
- GUI sprites use plain `GUI.rxx` (not `GUI_a.rxx`): the field plan, fence, house-tablet and woodcutter-sign ids that Remake softens (ids above) would keep the checkerboard in our world layer if we draw them from `GUI.rxx`. [I] Likely a real difference for plan markup and fences; not checked in-game.
- Other `Shadow` hits in `src` are UI frame lines and terrain light, unrelated (`src\ui\src\widgets.cpp:80-95`, `src\render\src\terrain_shaders.hpp:269`).

## 3. Fix options (high level)

Because the pipeline already consumes `_a.rxx`, the first step is diagnosis, not a transform:

1. **Diagnose (small, first).** Dump alpha histograms of a few shadow sprites from `Houses_a.rxx`/`Units_a.rxx` as our reader returns them, plus a 1:1 zoom screenshot. Outcomes: alpha only 0/255 means the data (or reader) is wrong; many values up to about 150 means the checkerboard comes from rendering (nearest sampling at fractional zoom, see [water-dither-notes.md](../../design/water-dither-notes.md) for the same effect on water), or from the GUI sprites below. Size: an hour of work, no product change.
2. **GUI ids use `GUI_a.rxx`.** If the visible checkerboard is on plan markup, fences, tablets or the woodcutter sign, load `GUI_a.rxx` (or `GUI.rxa`) for the world layer instead of `GUI.rxx`; Remake does the same under AlphaShadows. Size: one path change plus check that the other GUI sprites (the file softens only the four id ranges) are unaffected. Note `GUI.rxx` is also read by the UI (`application.cpp:251`); only one of them needs to change.
3. **Import-time transform (only if we must not read `_a`).** Port the algorithm above (about 150 lines of C++, integer or fixed-point weights are easy: cone weights 2.0/1.0/0.586; Remake uses floats at import, harmless since sprites are not sim state). Needed only for plain `.rxx` input or to avoid depending on the shipped `_a` files. Size: small module in the asset step plus tests. A shader approach (dither-to-alpha at draw time) is not recommended: the blur needs neighbours across sprite borders and the "only black counts" rule needs the original index data.
4. **Fractional zoom.** If the cause is nearest sampling at non-integer scale, a Remake-matching fix is none (Remake draws nearest too, per the water notes); anything else is a deviation.

**Deviation status.** Making shadows match Remake's `AlphaShadows = True` look is not a deviation: Remake's default is the soft shadow and the owner reference is Remake r16397 (`CLAUDE.md` Reference). Keeping the black checkerboard would be the deviation (it is Remake's `AlphaShadows = False` look). Anything beyond Remake (different blur, shadow strength, shadow direction) needs an entry in `docs/design/deviations.md` first.

## Outcome (session 77)

The owner saw the checkerboard only on plan markup and fences. Decoding with our reader confirmed it: in plain
`GUI.rxx`, sprites 105, 108, 117 and 467 have only alpha 0 or 255 with 16-116 black dither pixels, and in `GUI_a.rxx`
the same sprites have 66-273 black pixels with alpha up to 50-150 and no black pixels at 255. `Houses_a` #1 and
`Units_a` #100 already carry soft alpha (984 and 237 in-between pixels). The fix loads `GUI_a.rxx` for both the world
layer and the UI, as Remake does under `AlphaShadows`. Option 1 is done, and options 3 and 4 are not needed.

## Open points

- Whether the installed `_a.rxx` were rebuilt after the "wider shadows" fix (Changelog.txt:311): unknown without reading bytes.
- Remake with `.rxa` present loads `.rxa`, we load `_a.rxx`; content is stated to be identical for base sprites (packer code), the byte-level check is open (also open in animation-interpolation.md).
