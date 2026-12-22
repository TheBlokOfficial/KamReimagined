# Editor left panel

Design note, 2026-12-22. Layout of the editor's left panel (slice C4 of [editor.md](editor.md#slices)). Behaviour of
the panel stays as [editor.md](editor.md#panel) says; this note sets the composition.

**Status: proposed, variant B4.** B4 is one structure built from the match panel's own parts. **It is drawn as a
picture and accepted before any code.** The picture shows it twice at window height 768, with
[original game icons](#icons) and with the monochrome set on the bright stone, beside a real match panel on its build
page.

Open for the owner once the picture exists; none is decided:

| # | Decision | Recommendation |
|---|---|---|
| 1 | The look | judge from the picture |
| 2 | The new icon set, which is new graphics | judge from the picture |
| 3 | Ground swatches in two steps, family then kind | yes |
| 4 | Removing a player deletes their houses and units in one undo step | yes |

## Functions

Frequency: H many times a minute, M many times a session, L a few times a map. "Live" means needed while a tool is
active, so it never sits on a page that replaces the tool.

| Function | Kind | Freq. | Live | Where |
|---|---|:---:|:---:|---|
| Undo, redo | action | H | yes | foot |
| Active player (keys 1-8) | state + option | H | yes | player squares |
| Add a player | action | L | no | plus after the squares |
| Layers box (L; five layers: passability, areas, steepness, mine sites, grid) | toggle action | M | yes | foot; box over the map |
| Problem count; opens the list (F3) | readout + action | M | yes | foot |
| Try (Ctrl+T) | action | M | from any page | foot; also on Menu |
| Save (Ctrl+S), save as, new, open, settings, close | actions | L | no | Menu tab |
| Map name, unsaved mark | readout | M | yes | foot |
| Terrain, Town, Players, Menu; later Generator | pages | M | - | tabs |
| Kind, Height, Deposit, Tree, Object | tools | H | - | Terrain sub-tabs |
| Size, shape; slope, speed, mode, level; density | options | H | yes | tool's page |
| Ground swatches (24), deposit kinds, objects | content | H | yes | tool's page |
| Deposit and tree counts near the start | readout | M | yes | tool's page |
| Houses / Units | sub-page | M | - | Town sub-tabs |
| Road, field, vineyard, erase, 28 houses (Q W E R) | content | H | yes | Houses |
| Citizens, warriors, animals; count, columns; erase | content, options | M | yes | Units |
| Human, AI, default human, team, colour, start, remove | options | L | no | Players / settings |
| Counters and warnings of a player | readout | M | no | Players / surroundings |
| Validation list; selected house or group | pages without a tab | M | no | replace the content |
| Pointer tile and height | readout | H | yes | over the map |

## Why today's panel fails

- Pages, tools and actions are buttons of one size, and two rows of them read as two tab bars.
- The chosen tab looks lit, not pushed in, and the whole panel is flat.
- Icons are cut from unrelated game items, so nobody can tell what they do.
- Colour is everywhere and nothing has air.

## Rules

- **Levels run from top to bottom**, each lower in rank than the one above: players, tabs, smaller sub-tabs, content.
  Actions are in a foot.
- **It looks like the original game:** the match panel's background, widgets, fonts, sizes and steps, unchanged.
- **Calm comes from fewer elements, grouping and even gaps**, never from darkening.
- **Colour only where it carries meaning:** player, ground swatch, error. The rest is the match's own colouring.
- **The chosen tab and sub-tab are named in words** on the page.
- **Functions that do not exist yet are not shown.** Greyed is kept for real state (nothing to undo).
- A sub-tab row never has one entry, and there is no third level.
- Every icon-only control has its name in the hint bar. Texts exist in English and Polish; the Polish ones are below.

## Parts from the match

Paths are under `src/ui/` (`ui`) and `src/game/` (`game`).

| Part | Numbers | Source |
|---|---|---|
| Background 407 at the top, tiled stone 404 below; minimap 176x176 at (10, 10) | width 224 | `game/src/panel_backdrop.hpp:20-32`, `game/include/kr/game/panel_layout.hpp:14-40` |
| Tabs | 42x36 at x 9 + 46i | `panel_layout.hpp:44-51`, `game/include/kr/game/panel_ui.hpp:43-48` |
| Page | x 9, 180 wide | `panel_ui.hpp:95`, `ui/include/kr/ui/panel_kit.hpp:17` |
| Stone icon button (sub-tabs, foot) | 32x32, step 37; five fill the width | `panel_kit.hpp:22-24`; as the ratios tabs, `ui/src/ratios_panel.cpp:21-23` |
| Stone button with a caption | 180x30, step 36 | `panel_kit.hpp:20,34`, `ui/src/widgets.cpp:189-193,946-1027` |
| Flat button (content, options) | 32x32, grid step 37 x 36; chosen: white outline | `widgets.cpp:195-204,1032-1063` |
| Track bar | 20 high; 40 with its caption | `widgets.cpp:240-245,1131-1161`, `ratios_panel.hpp:59` |
| Checkbox; radio list | as they are | `widgets.cpp:255-260,1197-1223`; `widgets.cpp:262,1163-1173` |
| Label, gap under a label, gap between things | 16; 2; 6 | `panel_kit.hpp:28-30` |
| Build page (title, cost icons, road/field/vineyard/erase, 28 houses) | 180x332 | `ui/src/build_panel.cpp:12-46` |
| Frame on a chosen stone button | - | `game/src/editor/editor_page.hpp:47` |
| Fonts | Outline for titles (its own colour), Grey for text, Metal on buttons, tracks and checkboxes | `ui/include/kr/ui/widgets.hpp:45` |

A ground swatch is tileset sprite `baseTiles[kind].tileId + 1` (`game/src/game_ui.cpp:240-248`).

## Head

The panel takes the match's short-window arrangement (stone 404 from y 190, no swords) at every height, so that
controls never move when the window is resized and the pages fit at 768. On a taller window the stone tiles down and the
foot follows the bottom.

| Element | x | y | w x h | Part |
|---|---|---|---|---|
| Player square k (k from 0) | 8 + 23*(k%8) | 192 + 23*(k/8) | 21x21 | bevel with the player's colour inside, number k+1; chosen: white outline |
| Plus | next position, k = count | as squares | 21x21 | stone button, "+" |
| Tabs: Terrain, Town, Players, Menu | 9 + 46i | T | 42x36 | stone button; chosen: held down, with the frame |
| Sub-tabs | 9 + 37i | T+42 | 32x32 | stone button; chosen: held down, with the frame |
| Named line | 9 | T+80 | 180x16 | Outline, centred |

(`k/8` is integer division.) shown = count + 1 below 24 players (the plus), else count; rows = ceil(shown / 8);
T = 198 + 23*rows, which is 221, 244, 267 for 1, 2, 3 rows. The content starts at y0 = T+102.

The player square is the one part the match does not have.

- Sub-tabs: Terrain has kind, height, deposit, tree, object; Town has houses, units; Players has settings, surroundings.
  Menu has none: its named line is at T+42.
- Named line, the only page title apart from the build page's house name: "Teren: rodzaj podłoża", "Teren: wysokość",
  "Teren: złoża", "Teren: drzewa", "Teren: obiekty", "Wieś: domy", "Wieś: jednostki", "Gracz N: ustawienia",
  "Gracz N: okolica startu", "Menu".

## Player rules

- A player is a location of the map, numbered without a gap ([editor.md](editor.md#module-and-interfaces), "Players"
  and "Player limits"). A square's number is the player index + 1. Keys 1 to 8 pick the first eight players.
- **Plus:** adds a player after the last one, always the next number, in one undo step, and selects them. It is absent
  from 24 players on (`mapdoc::kMaxMapPlayers`). The lobby has 12 places, so players beyond that can only be computer
  players.
- An opened map may have up to 27 players; all are shown, from 25 in a fourth row.
- **Remove** (on Players, settings): removes the player with everything of theirs in one undo step; roads and fields
  stay. Later players move down by one with their content and colour, because every entry of the map's location list is
  a place in the menu and the lobby, so there are never gaps. The line under the button states how many houses and units
  go (omitted when they own none). Disabled when one player is left. The selection moves to the previous player, or
  stays on the first.
- TODO: what the Players and Town pages show on a new map, which has no players until the plus is pressed.

## Page bodies

y is relative to y0, x to the page (panel x = 9 + x). Room down to the foot at 768: 361, 338, 315 for 1, 2, 3 player
rows.

**Brush row** (every terrain tool): track bar "Pędzel" 0..16 at (0, 0), 105x40; circle and square, flat 32x32 at x 111
and 148, y 8.

**Kind** (ends 210)

| Element | y | Layout |
|---|---|---|
| "Rodzina" | 46 | label |
| 6 families, each showing its remembered kind | 64 | flat 32x32, 5 columns, 2 rows |
| "Odmiana" | 138 | label |
| Kinds of the chosen family (3 to 5) | 156 | flat 32x32 in one row |
| Chosen kind's name | 194 | label, centred |

Families, by kind number in `assets_src/terrain/terrain_kinds.json`, in cell order: grass 1, 2, 3; sand 4, 8, 5, 6, 7;
earth 9, 10, 23, 11; water 27, 28, 12, 13; snow 15, 16, 17, 18, 14; other 19, 22, 29. A family cell selects the kind
last used in that family (the first one before any). Alt+click on the map still picks a kind.

**Height** (ends 264)

| Element | y | Layout |
|---|---|---|
| Track bar "Nachylenie", 1..15, default 5 | 46 | 180x40 |
| Track bar "Szybkość", 1..150, default 40 | 92 | 180x40 |
| Radio list "Podnieś / obniż", "Wyrównaj", "Wygładź", "Stała wysokość" | 138 | 180x80 |
| Track bar "Poziom", 0..255, disabled unless the last mode | 224 | 180x40 |

**Deposit, Tree, Object**

| Page | Rows below the brush |
|---|---|
| Deposit | radio list "Kamień", "Węgiel", "Żelazo", "Złoto", "Ryby" at 46 (100 high); track bar "Ilość" (stage) at 152; "W pobliżu startu: N" at 198 |
| Tree | "Drzewa przy starcie: N" at 46. No density control in the first release |
| Object | flat 32x32 grid from 46, 5 columns, up to 6 rows, then paged; the first cell is "erase" |

TODO: which objects the Object grid offers and their pictures.

**Town: houses** (ends 312). The match's build page unchanged, its title (the chosen house's name) at y 0.

**Town: units.** Not designed. Remake's page needs about 390 px, more than there is, so it needs its own design
(scrolling, or fewer things at once).

**Players: settings** (ends 279)

| Element | y | Layout |
|---|---|---|
| Checkboxes "Człowiek", "Komputer" | 0, 22 | |
| "Drużyna"; flat buttons -, 1, 2, 3, 4 | 44; 62 | 32x32, step 37 |
| "Kolor"; 24 colours (first 24 of `assets_src/players/mp_player_colors.json`) | 100; 118 | squares as the player squares, without numbers, 8 per row, step 23 |
| Button "Ustaw start (x, y)" | 191 | 180x30 |
| Button "Usuń gracza N" | 227 | 180x30 |
| "także 6 domów, 14 ludzi" | 263 | label, centred |

TODO: the control for the default human has no place yet.

**Players: surroundings.** Name left and value right, rows of 18: kamień, węgiel, żelazo, złoto, ryby from 0; drzewa,
teren pod budowę, kopalnie żelaza, kopalnie złota, poza zasięgiem from 96. Warnings from 192; 6 lines fit with three
player rows, then "i jeszcze N".

**Menu** (from the named line + 22). Buttons 180x30, step 36: Nowa mapa, Otwórz, Zapisz, Zapisz jako, Wypróbuj,
Ustawienia; "Zamknij" apart by a further 30. The map name is in the foot and is not repeated.

**Pages without a tab.** The validation list and the selected house or group replace the content, keep the chosen tab,
show no sub-tabs and use the named line for their title. Not laid out here.

## Foot (anchored to the bottom, H = window height)

| Element | x | y | w x h |
|---|---|---|---|
| Undo, Redo, Layers, Problems, Try (stone buttons) | 9 + 37i | H-78 | 32x32 |
| Map name | 9 | H-40 | 180x16 |
| "Niezapisana, 1 błąd", the errors in the error colour | 9 | H-22 | 180x16 |

The number of layers on and the problem count are written on their buttons. In the picture, check that the foot does
not read as another row of sub-tabs.

## Icons

The picture compares two sources.

**Original game sprites** (`UiTree::gui` numbers). Those marked * have not been seen in our UI: check picture and size.

| Use | Sprite | Use | Sprite |
|---|---|---|---|
| Terrain, Town, Players, Menu | 381, 439, 392, 442 | Undo, Redo | 23*, 24* |
| Kind, Height, Deposit | 383, 388*, 352 | Layers, Problems | 382, 54* |
| Tree, Object | 666, 385* | Try | 585* |
| Houses, Units | 391*, 141* | Road, Field, Vineyard, Erase | 335, 337, 336, 340 |
| Circle, Square | 592, 593 | Settings, surroundings | TODO |

**Monochrome set:** 23 icons, 1-bit (white with alpha), each at 16, 20 and 24 px; tint TODO, from the picture. The
Players sub-tabs have no icon in it yet.

| Icon | Meaning | Shape |
|---|---|---|
| terrain | Terrain tab | two mountains (own) |
| town | Town tab | two houses (own) |
| players | Players tab | flag |
| menu | Menu tab | gear |
| kind | ground kind tool | paint brush |
| height | height tool | mound beside a vertical double arrow |
| deposit | deposit tool | pickaxe (own) |
| tree | tree tool | fir |
| object | object tool | broken trunk and rock (own) |
| houses | Houses sub-tab | house |
| units | Units sub-tab | person with a staff |
| road | place road | road running into the distance |
| field | place field | ear of grain (own) |
| vineyard | place vineyard | bunch of grapes (own) |
| erase | erase | eraser |
| circle, square | brush shape | circle, square |
| plus | add a player | plus |
| undo, redo | undo, redo | U-turn arrows, left and right |
| layers | layers box | stacked sheets |
| problems | problem list | warning triangle |
| try | try the map | play triangle |

The six marked "own" are own drawings. The shapes of the other 17 follow Phosphor Icons 2.1.1, fill weight (MIT), with
the pixels drawn anew; shipping them adds its notice to the third-party notices.

## To solve

- The height icon of the monochrome set reads as a person with a hat; its object, terrain and field icons are the
  weakest.
- The Units page does not fit at window height 768.
- With 25 to 27 players the build page does not fit at 768 (20 px short).

## Rejected

- **A** (match tab row kept, framed head): full to the last pixel. **B** (stone actions above the tabs): actions and
  tabs read as two tab bars. **C** (no tabs, one palette): ten equal buttons.
- **B2** (colourful item icons, 24 swatches at once): colour and clutter.
- **B3** (this structure with its own look): a dark field and darkened stone over the panel, home-made thin sliders and
  checkboxes, hardly any of the game's buttons, sizes off the game's grid; it does not look like the original.
