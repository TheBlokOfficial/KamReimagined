# Editor left panel

Design note, 2026-12-22. Look and composition of the editor's left panel (slice C4 of [editor.md](editor.md#slices)).
Behaviour of the panel stays as [editor.md](editor.md#panel) says, except where this note differs.

**Status: accepted.** Two points are open: the [layout of the ground swatches](#ground-swatches-open) and the
[problems button](#problems-button-open).

**The editor is a plain set of tools.** It does not analyse the map or advise its author; that belongs to the map
generator. So it shows no resource counts and no balance warnings.

## Rules

- **Two kinds of buttons** (decided by the owner, 2026-12-22):
  - A raised stone button leads somewhere or does something: tabs, sub-tabs, the foot, "Ustaw start", "Usuń gracza".
  - A dark flat field with an outline is one item of a row or grid to pick from: houses and the rest of the match's build
    grid, ground swatches, brush shape, team buttons, player colours, player squares and the plus after the last player.
- **A chosen stone button is the pressed one with a darker face, without a white frame.** The white outline is only for
  flat fields (decided by the owner, 2026-12-22).
- **Tabs, tools and the foot have our own monochrome [icons](#icons)** instead of the game's sprites (decided by the
  owner, 2026-12-22).
- **Levels run from top to bottom**, each lower in rank than the one above: players, tabs, smaller sub-tabs, content.
  Actions are in a foot.
- **It looks like the original game:** the match panel's background, widgets, fonts and steps, apart from the two points
  above.
- **Calm comes from fewer elements, grouping and even gaps**, never from darkening the panel.
- **Colour only where it carries meaning:** player, ground swatch, error. The rest is the match's own colouring.
- **The chosen tab and sub-tab are named in words** in the title.
- **Functions that do not exist yet are not shown.** Greyed is kept for real state (nothing to undo).
- A sub-tab row never has one entry, and there is no third level.
- Every icon-only control has its name in the hint bar. Texts exist in English and Polish; the Polish ones are below.

## Functions

Frequency: H many times a minute, M many times a session, L a few times a map. "Live" means needed while a tool is
active, so it never sits on a page that replaces the tool.

| Function | Kind | Freq. | Live | Where |
|---|---|:---:|:---:|---|
| Undo, redo | action | H | yes | foot |
| Active player (keys 1-8) | state + option | H | yes | player squares |
| Add a player | action | L | no | plus after the squares |
| Layers box (L; five layers: passability, areas, steepness, mine sites, grid) | toggle action | M | yes | foot; box over the map |
| Problem count, opens the list (F3); [open](#problems-button-open) | readout + action | M | yes | foot |
| Try (Ctrl+T) | action | M | from any page | foot; also on Menu |
| Save (Ctrl+S), save as, new, open, settings, close | actions | L | no | Menu tab |
| Map name, unsaved mark | readout | M | yes | foot |
| Terrain, Town, Players, Menu; later Generator | pages | M | - | tabs |
| Kind, Height, Deposit, Tree, Object | tools | H | - | Terrain sub-tabs |
| Size, shape; slope, speed, mode, level | options | H | yes | tool's page |
| Ground swatches (24), deposit kinds, objects | content | H | yes | tool's page |
| Houses / Units | sub-page | M | - | Town sub-tabs |
| Road, field, vineyard, erase, 28 houses (Q W E R) | content | H | yes | Houses |
| Citizens, warriors, animals; count, columns; erase | content, options | M | yes | Units |
| Human, AI, default human, team, colour, start, remove | options | L | no | Players |
| Validation list; selected house or group | pages without a tab | M | no | replace the content |
| Pointer tile and height | readout | H | yes | over the map |

## Drawing

Coordinates are panel pixels: x absolute, H the window height (the layout is checked at 768).

The background is that of a match without swords at every height: 407 at the top, stone 404 tiled from y 190, the
minimap 176x176 at (10, 10), no overlay. So controls never move when the window is resized and the pages fit at 768; on
a taller window the stone tiles down and the foot follows the bottom.

| Style | Drawing | Chosen | Disabled |
|---|---|---|---|
| Stone button | `addButton`, stone 402, chamfer | pressed with a darker face (below) | black 50 % |
| Flat field | `addFlatButton` (edge 1.0, back 0.5) | `down`: the game's 1 px white outline, no shift | - |
| Swatch | flat field with the tileset sprite at 32x32 | as a flat field | - |
| Player square | bevel, the player's colour 1 px inside, number in Grey, white | white frame 2 px, 25x25 | - |
| Caption on small buttons and fields | Grey font, centred (Metal is too wide: "Ustawienia" is 99 px, in Grey 80) | | |
| Caption on a large stone button (180x30) | Metal, the `addButton` default | | |
| Title | Outline font in its own yellow, centred in x 9, width 180 | | |
| Track bar, checkbox, radio list | as in `widgets.cpp` | unchanged | unchanged |
| Icon | monochrome PNG tinted 250,250,244 with a copy at (+1, +1) in 20,16,10 at 75 %, the look of the match's tab sprites 439-442 | | |

**Pressed stone button**, layers from bottom to top:

1. Stone 402 with its screen-position texture window, shifted by (+1, +1), as `UiTree::drawButton` does for `down`.
2. Chamfer (3 px; 2 px if a side is 25 or less), inverted: top and left black (alpha 0.7, 0.6), bottom and right white
   (0.5, 0.4).
3. Black, alpha 0.3, over the face inside the chamfer (the rectangle inset by the chamfer width on all sides).
4. Icon or caption at (+1, +1), at full brightness.
5. Hover overlay, then disabled overlay.

`down` already draws all layers but the third, which is the only addition to the widget. It applies to every chosen
stone button. A disabled button stays different: black 50 % over the whole button, bevel and icon included, the bevel
not inverted.

A ground swatch is tileset sprite `baseTiles[kind].tileId + 1` (`src/game/src/game_ui.cpp`). The match's parts are in
`src/ui/` (`widgets.cpp`, `build_panel.cpp`) and `src/game/include/kr/game/panel_layout.hpp`.

## Head

`shown = count + 1` below 24 players (the plus), else `count`; `rows = ceil(shown / 8)`; `T = 198 + 23 * rows`, which is
221, 244 and 267 for 1, 2 and 3 rows. `k / 8` is integer division.

| Element | x | y | w x h | Style and source of size |
|---|---|---|---|---|
| Player square k (from 0), number k+1 | 8 + 23*(k%8) | 192 + 23*(k/8) | 21x21 | player square; the one part the match does not have |
| Plus (k = count) | as the squares | | 21x21 | flat field, icon `plus` |
| Tabs Terrain, Town, Players, Menu | 9 + 46i | T | 42x36 | stone, icon 24; the match's tabs (`kTab*`) |
| Title | 9 | T+44 | 180x16 | title; where the match puts its page title |

Titles: "Teren: rodzaj podłoża", "Teren: wysokość", "Teren: złoża", "Teren: drzewa", "Teren: obiekty", "Wieś: domy",
"Wieś: jednostki", "Gracz N: ustawienia", "Menu". The build page also keeps its house-name title.

## Sub-tabs

| Row | x | y | w x h | Style |
|---|---|---|---|---|
| Terrain: kind, height, deposit, tree, object | 14 + 35i | T+68 | 30x26 | stone, icon 20 |
| Town: "Domy", "Jednostki" | 9, 101 | T+68 | 88x26 | stone, Grey caption |

Players and Menu have none.

## Player rules

- A player is a location of the map, numbered without a gap ([editor.md](editor.md#module-and-interfaces), "Players"
  and "Player limits"). A square's number is the player index + 1. Keys 1 to 8 pick the first eight players.
- **Plus:** adds a player after the last one, always the next number, in one undo step, and selects them. It is absent
  from 24 players on (`mapdoc::kMaxMapPlayers`). The lobby has 12 places, so players beyond that can only be computer
  players.
- An opened map may have up to 27 players; all are shown, from 25 in a fourth row.
- **Remove** (decided by the owner, 2026-12-22): removes the player together with their houses and units in one undo
  step; roads and fields stay. Later players move down by one with their content and colour, because every entry of the
  map's location list is a place in the menu and the lobby, so there are never gaps. The line under the button states how
  many houses and units go (omitted when they own none). Disabled when one player is left. The selection moves to the
  previous player, or stays on the first.
- TODO: what the Players and Town pages show on a new map, which has no players until the plus is pressed.

## Page bodies

y is relative to y0: T+104 on a page with sub-tabs, T+68 on Players and Menu. x is absolute. "Ends" is the lowest y a
page uses.

### Terrain tools

| Page | Element | x | y | w x h | Notes |
|---|---|---|---|---|---|
| every tool | track bar "Pędzel" 0..16 | 9 | 0 | 105x40 | 20 + 20 caption |
| | circle, square | 120, 157 | 8 | 32x32 | flat field, icons 16 |
| Height (ends 268) | track bar "Nachylenie" 1..15, default 5 | 9 | 46 | 180x40 | |
| | track bar "Szybkość" 1..150, default 40 | 9 | 92 | 180x40 | |
| | radio "Podnieś / obniż", "Wyrównaj", "Wygładź", "Stała wysokość" | 9 | 142 | 180x80 | |
| | track bar "Poziom" 0..255 | 9 | 228 | 180x40 | disabled unless the last mode |

| Page | Rows below the brush |
|---|---|
| Kind | [ground swatches](#ground-swatches-open) |
| Deposit | radio list "Kamień", "Węgiel", "Żelazo", "Złoto", "Ryby" at 46 (100 high); track bar "Ilość" (stage) at 152 |
| Tree | none; no density control in the first release |
| Object | flat 32x32 grid from 46, 5 columns, up to 6 rows, then paged; the first cell is "erase" |

TODO: which objects the Object grid offers and their pictures.

### Ground swatches (open)

A swatch is 32x32 in the columns of the match's grid (x = 9 + 37c, c 0..4); the chosen one has the white outline inside
its own cell. Kind numbers are those of `assets_src/terrain/terrain_kinds.json`, by family: grass (Trawa) 1, 2, 3; sand
(Piasek) 4, 8, 5, 6, 7; earth (Ziemia) 9, 10, 23, 11; water (Woda) 27, 28, 12, 13; snow (Śnieg) 15, 16, 17, 18, 14;
other (Inne) 19, 22, 29. Alt+click on the map picks a kind in either layout.

**Open: the owner has not chosen between two layouts.**

- **A, two steps, left-aligned** (ends 224): "Rodzina" (Metal) at (9, 48); six families at x 9 + 37c (c 0..2),
  y 68 + 37r, with the tiles of kinds 1, 4, 9, 27, 15, 19; "Odmiany: <family>" (Metal) at (9, 148); the family's kinds in
  one row at x 9 + 37i, y 168; the chosen kind's name (Grey, left) at (9, 208).
- **B, all 24 kinds at once** (ends 289): one family per row r, x 9 + 37i, y 48 + 37r, no family step and no captions;
  the chosen kind's name (Grey, left) at (9, 273). With three rows of players this ends at panel y 660, above the foot
  at 694.

### Town

**Houses** (ends 310): the match's build page unchanged (180x312), its house-name title at (9, -2); inside it the cost
icons are at +22, the road, field, vineyard and erase row at +60, the house grid at +100.

**Units:** not designed. Remake's page needs about 390 px, more than there is, so it needs its own design (scrolling, or
fewer things at once).

### Players (ends 287)

| Element | x | y | w x h | Notes |
|---|---|---|---|---|
| Checkboxes "Człowiek", "Komputer" | 9 | 0; 22 | | |
| "Drużyna"; fields -, 1, 2, 3, 4 | 9; 9 + 37i | 46; 66 | 32x32 | flat field, Grey caption; the house grid's columns |
| "Kolor"; 24 colours (first 24 of `assets_src/players/mp_player_colors.json`) | 9; 8 + 23c | 106; 126 + 23r | 21x21 | player squares without numbers, 8 per row |
| "Ustaw start (x, y)"; "Usuń gracza N" | 9 | 200; 236 | 180x30 | stone, Metal; the match's menu buttons |
| "także 6 domów, 14 ludzi" (Grey, centred) | 9 | 271 | 180x16 | |

TODO: the control for the default human has no place yet.

### Menu and pages without a tab

**Menu:** buttons 180x30, step 36: Nowa mapa, Otwórz, Zapisz, Zapisz jako, Wypróbuj, Ustawienia; "Zamknij" apart by a
further 30. The map name is in the foot and is not repeated.

**Pages without a tab.** The validation list and the selected house or group replace the content, keep the chosen tab,
show no sub-tabs and use the title line for their title. Not laid out here.

## Foot

Anchored to the bottom of the window.

| Element | x | y | w x h | Notes |
|---|---|---|---|---|
| Undo, Redo, Layers, Problems, Try | 9, 41, 81, 113, 159 | H-74 | 30x26 | stone, icon 20; three groups by the gaps |
| Layers count, problem count (Mini; white, orange) | ends 4 px inside the button's right edge | button y+15 | plate (text+3)x9 | black 70 % plate under the number |
| Map name (Grey, centred) | 9 | H-40 | 180x16 | |
| "Niezapisana," white and "1 błąd" orange | 9 | H-22 | 180x16 | |

The Layers button is pressed while layers are on.

### Problems button (open)

**Open:** the owner is deciding whether the problems button stays, as a bare check that the map can start, or goes. The
button, its count, the error text in the foot, the validation list and F3 depend on the answer.

## Icons

New graphics, accepted by the owner: a monochrome set, white with alpha. The shapes follow Phosphor Icons 2.1.1, fill
weight (MIT), with pixels drawn anew; some are own drawings. Shipping them adds the Phosphor notice to the third-party
notices. Files are named `<name>_<size>.png`. TODO: their place in the repository.

| Size | Icon: shape |
|---|---|
| 24 | `terrain`: two mountains (own); `town`: two houses (own); `players`: flag; `menu`: gear |
| 20 | `kind`: paint brush; `height`: heavy up-down arrow on a ground line; `deposit`: pickaxe (own); `tree`: fir; `object`: broken trunk and rock (own) |
| 20 | `undo`, `redo`: U-turn arrows, left and right; `layers`: stacked sheets; `problems`: warning triangle; `try`: play triangle |
| 16 | `circle`, `square`: brush shapes; `plus`: add a player |

## Known weaknesses

- With 8 or more players the full-brightness squares are the loudest thing on the panel.
- Short pages leave bare stone below the content, as in the match.
- The object icon is the weakest tool icon; the team fields are not a control the match has.
- Kind 22 (abyss) is a plain black tile; the 1 px outline is weak on the brightest sand and snow tiles.
- The Units page does not fit at window height 768.
- With 25 to 27 players the build page runs 10 px into the foot at 768.
- Not yet seen in a picture: hover, hint bar, 25 to 27 players, and the Units, Deposit, Tree, Object and Menu pages.

## Rejected

- The match's tab row under a framed head: full to the last pixel.
- Stone action buttons above the tabs, or 32x32 sub-tabs: they read as two tab bars.
- No tabs, one palette: ten equal buttons.
- Original game sprites or colourful item pictures as icons: unrelated items, and colour everywhere.
- A look of our own (darkened panel, thin sliders and checkboxes of our own, sizes off the game's grid): it does not
  look like the original.
- Icon sub-tabs for Town: words are clearer.
