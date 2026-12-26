# Editor left panel

Design note, 2026-12-22. Look and composition of the editor's left panel (slice C4 of [editor.md](editor.md#slices)).
Behaviour of the panel stays as [editor.md](editor.md#panel) says, except where this note differs.

**Status: accepted.**

**The editor is a plain set of tools.** It does not analyse the map or advise its author; that belongs to the map
generator. So it shows no resource counts and no balance warnings, only [map problems](editor.md#map-problems).

## Rules

- **Two kinds of buttons** (decided by the owner, 2026-12-22):
  - A raised stone button leads somewhere or does something: tabs, sub-tabs, the foot, a start's coordinates, "Usuń gracza".
  - A dark flat field with an outline is one item of a row or grid to pick from: houses and the rest of the match's build
    grid, ground swatches, brush shape, team buttons, player colours, player squares and the plus after the last player.
    These are one widget, differing in size and in what is inside (a picture, a number or a colour).
- **The editor uses the match's widgets, not its own versions.** A chosen stone button is the match's pressed one,
  without a darker face or a white frame; the white outline is only for flat fields.
- **Tabs, tools and the foot take the game's sprites**; the editor has its own [icon](#icons) only where the original
  has none.
- **Levels run from top to bottom**, each lower in rank than the one above: players, tabs, smaller sub-tabs, content.
  Actions are in a foot.
- **It looks like the original game:** the match panel's background, widgets, fonts and steps.
- **Calm comes from fewer elements, grouping and even gaps**, never from darkening the panel.
- **Colour only where it carries meaning:** player, ground swatch, error. The rest is the match's own colouring.
- **The title names the content** of the chosen tab or sub-tab, without the section in front of it.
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
| Layers box (L; two layers: passability, grid) | toggle action | M | yes | foot; box over the map |
| Count of [map problems](editor.md#map-problems), opens the list (F3) | readout + action | M | yes | foot |
| Try (Ctrl+T) | action | M | from any page | Menu tab |
| Save (Ctrl+S), settings, close | actions | L | no | Menu tab |
| Map name | readout | M | yes | over the map |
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

The background is the match's: 407 at the top, stone 404 tiled below, the minimap 176x176 at (10, 10), no overlay. The
player squares stand right under the minimap on every tab, because the chosen player is the core of the navigation; so
the panel has no room for the match's swords. The background is the same at every window height, so controls never move
when the window is resized and the pages fit at 768; on a taller window the stone tiles down and the foot follows the
bottom.

| Style | Drawing | Chosen | Disabled |
|---|---|---|---|
| Stone button | `addButton`, stone 402, chamfer | the match's pressed button | black 50 % |
| Flat field | `addFlatButton` (edge 1.0, back 0.5) | `down`: the game's 1 px white outline, no shift; hover: white 25 % one pixel inside | - |
| Swatch | flat field 30x30 with the tileset sprite shrunk to 28x28, so 1 px of bevel shows | as a flat field | - |
| Player square, colour | flat field 21x21 filled with the colour 1 px inside; a player's number in Grey | as a flat field | - |
| Caption on small buttons and fields | Grey font, centred (Metal is too wide: "Ustawienia" is 99 px, in Grey 80) | | |
| Caption on a large stone button (180x30) | Metal, the `addButton` default | | |
| Title | Outline font in its own yellow, centred in x 9, width 180 | | |
| Track bar, checkbox, radio list | as in `widgets.cpp` | unchanged | unchanged |
| Own icon | monochrome PNG tinted 250,250,244 with a copy at (+1, +1) in 20,16,10 at 75 % | | |

A ground swatch is tileset sprite `baseTiles[kind].tileId + 1` (`src/game/src/game_ui.cpp`). The match's parts are in
`src/ui/` (`widgets.cpp`, `build_panel.cpp`) and `src/game/include/kr/game/panel_layout.hpp`.

## Head

The head always keeps room for three rows of squares, the most the editor can add, plus 8 px: `T = 267` for any number
of players, so nothing below moves when a player is added or removed. The squares grow downwards into that room, eight to
a row with the plus after the last one below 24 players. On an opened map with 25 to 27 players only the first 24 have a
square. `k / 8` is integer division.

| Element | x | y | w x h | Style and source of size |
|---|---|---|---|---|
| Player square k (from 0), number k+1 | 8 + 23*(k%8) | 192 + 23*(k/8) | 21x21 | player square; the one part the match does not have |
| Plus (k = count) | as the squares | | 21x21 | flat field, own icon `plus` |
| Tabs Terrain, Town, Players, Menu | 9 + 46i | T | 42x36 | stone, GUI sprites 381, 589, 392, 442; the match's tabs (`kTab*`) |
| Title | 9 | T+82 under sub-tabs, T+44 on Menu | 180x16 | title; right above the content it names |

The Town tab's hint is "Planowanie osady", our own text in place of the game's, because the player's village is called
"osada".

A click on the open tab closes it, as in a match: no tab is pressed, the content is empty, no tool works and a click on
the map does what it does on a page without a tool. The closed tab keeps its sub-tab. On the menu's name entry or
question the Menu tab leads back to the menu instead.

A click on the pressed Terrain sub-tab, or Esc, puts its tool away: no sub-tab is pressed, the content is empty under the
title "Edycja terenu" and a click on the map selects. A selection made then gives way to the same empty page.

Titles: "Malowanie", "Wysokość", "Obiekty", "Ustawienia gracza" (also the Players tab's hint). The Menu page has none;
its name entry is headed "Zapis mapy".
On Town both sub-tabs have their title line at T+102: on Houses the chosen house's or tool's name, as in the match (empty
with nothing chosen), on Units the chosen unit's or the eraser's name, and "Jednostki" with nothing chosen.
The title never stands between the tabs and the sub-tabs, because there it separates the two rows.

## Sub-tabs

A sub-tab is smaller than a tab and in its proportions, so the two rows do not read as equals: 32x28 at a step of 37,
the columns of the build grid, five of which fill the content width. Button i (from 0) stands at x 9 + 37i; a shorter
row stays at the left.

| Row | x | y | w x h | Style |
|---|---|---|---|---|
| Terrain: painting, height, objects | 9, 46, 83 | T+40 | 32x28 | stone; GUI sprites 383, 388, 385, unscaled |
| Town: houses, units | 9, 46 | T+40 | 32x28 | stone; GUI sprites 391, 141, those of Remake's town tabs |

| Players: settings, house locks, unit locks, trade locks | 9, 46, 83, 120 | T+40 | 32x28 | stone; settings GUI 656 (a player at a computer), locks GUI 38, 141, 327, those of Remake's lock pages |

Menu has none. Placing and locking are apart (decided by the owner, 2026-12-22): Town puts things on the map, a lock is a
rule of the player and lies nowhere on it, and one grid for both would make a click mean two things.

## Player rules

- A player is a location of the map, numbered without a gap ([editor.md](editor.md#module-and-interfaces), "Players"
  and "Player limits"). A square's number is the player index + 1. Keys 1 to 8 pick the first eight players.
- **Plus:** adds a player after the last one, always the next number, in one undo step, and selects them. It is absent
  from 24 players on (`mapdoc::kMaxMapPlayers`). The lobby has 12 places, so players beyond that can only be computer
  players.
- An opened map may have up to 27 players. Those past 24 have no square and cannot be selected (if the map's default
  human is one of them, player 1 is selected on opening); they stay in the document and are saved with the map. Removing
  an earlier player moves them down, into the squares. None of the installed maps has more than 24.
- **Remove** (decided by the owner, 2026-12-22): removes the player together with their houses and units in one undo
  step; roads and fields stay. Later players move down by one with their content and colour, because every entry of the
  map's location list is a place in the menu and the lobby, so there are never gaps. The button's hint states how many
  houses and units go (none when they own none). Disabled when one player is left. The selection moves to the
  previous player, or stays on the first.
- A map in the editor always has at least one player (decided by the owner). A new map, and an opened map that names
  none, gets player 1 as the plus would add them, selected; it is neither an undo step nor an unsaved change. The
  Players and Town pages therefore always have a player to show.

## Content box

Every page lives in one box, x 9 to 189, the width of the buttons, with the same margin on both sides. Positions are
relative to it. No widget leaves it and no caption leaves its widget, in any language: checkboxes, radio lists and
running text wrap, a caption is shortened where the wrapped form looks clumsy, and a map name is cut.
`tests/game/editor_layout_kam_remake_test.cpp` checks the pages against the installed fonts.

## Page bodies

y is relative to y0: T+104 on a page with sub-tabs, T+68 on Menu. x is absolute. "Ends" is the lowest y a
page uses.

### Terrain tools

| Page | Element | x | y | w x h | Notes |
|---|---|---|---|---|---|
| every tool | track bar "Pędzel": Painting and Objects 0..32, the side in tiles (0 is one vertex when painting, one tile for objects; default 5); Height 0..16, the radius around a vertex | 9 | 0 | 130x40 | 20 + 20 caption |
| | circle, square | 145, 168 | 19 | 21x21 | flat field, GUI sprites 592, 593; as large as a player square |
| Height (ends 268) | track bar "Nachylenie" 1..15, default 5 | 9 | 46 | 180x40 | |
| | track bar "Szybkość" 1..255, default 40 | 9 | 92 | 180x40 | |
| | radio "Podnieś / obniż", "Pofałduj/równaj", "Wygładź", "Stała wysokość" | 9 | 142 | 180x80 | the hint names what the buttons do in the row under the mouse; the last two rows have none |
| | track bar "Poziom" 0..255 | 9 | 228 | 180x40 | disabled unless the last mode |

| Page | Rows below the brush |
|---|---|
| Painting (ends 320) | track bar "Nachylenie" 0..4 (default 4) at 40, 180x40: how much the ore falls towards the rim, 0 not at all; [ground swatches](#ground-swatches) from 84; checkboxes from 240, a row of 20 each, in the order "Dodaj obiekty" (off by default), "Losowe elementy", "Losowy obrót", "Maska" (ends 320) |
| Objects | [objects page](#objects-page) |

### Objects page

Buttons are 34x34 at a step of 36 both ways (x = 10 + 36c, c 0..4).

| Rows | What |
|---|---|
| 46, 82 | the ten categories: trees, mixed, flowers, mushrooms, stumps, deadwood, stones, bushes, cacti, ruins; one is chosen |
| 120 | the density of the chosen category: five buttons 1..5, 34x24, the current one pressed (5, 10, 20, 35, 50 % of tiles; default 2, trees 3) |
| 146 | checkbox "Zastąp obiekty": the brush first removes every object of its area |
| 170 (trees) | the age: young, medium, big, full-grown, each a picture of that stage of one species at a common scale, and "?" for mixed (default) |
| 206..278 (trees) | the 13 species, each at the chosen age (full-grown with mixed); none picked by default |
| 170..278 (others) | the objects of the category, 5 x 4; with more than 20, pages of 19 and ">" in the last cell |

Mixed offers the placeable objects that are in no group and are no tree or stump. Ids 80 and 81, red no-entry signs, are
markers and no scenery: `object_groups.json` lists them as `markers`, because nothing in the object definitions tells
them apart.

A picked object is stamped on the tile under the pointer, ignoring size, density and replace; a second click on it, or
on a category, lets it go. With no species picked the trees suit the ground under each tile. A picked species is strewn
like the category, this species only, at the chosen density and age, on any ground where a tree may stand; it is let go
of the same way. Right drag erases. Alt and a left click take the category and the object or species under the pointer.
"Dodaj obiekty" on the Painting page scatters the objects that suit the painted ground, and trees, at the chosen
category's density, the trees' age and the picked species.

### Ground swatches

A swatch is 30x30, six to a row edge to edge (x = 9 + 30c, c 0..5; y 84 + 30r, r 0..4); the chosen one has the white
outline. A right click on the map, or a second click on the chosen swatch,
lets go of the kind: no swatch is marked, nothing is previewed, a drag paints nothing and a left click selects. Kind numbers are those of `assets_src/terrain/terrain_kinds.json`, by family: grass (Trawa) 1, 2, 3; sand (Piasek) 4, 8,
5, 6, 7; earth (Ziemia) 9, 10, 23, 11; water (Woda) 27, 28, 12, 13; snow (Śnieg) 15, 16, 17, 18, 14; other (Inne) 19, 22,
29. Alt+click on the map picks a kind.

All 24 kinds and three ores stand at once (ends 234), with no captions, a family after another in the order above,
running on across the rows. The last three are coal, iron ore and gold ore; stone is among the kinds. Stone and the
three ores lay their deposit with
the ground, with the brush, preview and undo of any kind. Each of these four shows the amount it lays, 1 to 5 (5 at
first, one for each), as the field button shows its stage: the first click takes the kind, further left and right
clicks step the amount, wrapping, so a second click does not let go of these. A name is the hint over its swatch, for
these four with the amount after it.
Rejected: choosing the family first and then its kind, because the second row did not read as depending on the first.

"Maska" keeps a stroke on the kind of ground it started on, its scattered objects included; its hint says so.

"Losowe elementy" (on at first) lets the painted tiles take the variants of the kind's picture; off, they show the
kind's one picture, and an ore tile the first picture of its amount. "Losowy obrót" turns each painted tile by its
place; it is remembered for each kind while the editor runs, off at first for Water, FastWater and GrassyWater so that
a river flows one way. Off, R turns by a quarter clockwise the direction of the tiles laid from then on, which the
brush preview shows; the hint names the key. With no kind chosen the box is disabled. Painting a kind over itself
applies the present choices, under the mask and in the stroke's undo step. A choice goes with the tiles around the
painted vertices on which the kind lies lowest, so a river's shores turn with its water; a two-kind tile keeps the
rotation its corners give, and the water and grass tile with three water corners takes the opposite animation where
the direction asks for it.

### Town

**Houses** (ends 310): the match's build page unchanged (180x312), its house-name title at (9, -2) as the page's only title; inside it the cost
icons are at +22, the road, field, vineyard and erase row at +60, the house grid at +100.

The house grid offers every house. Field and vineyard show the growth stage as a number, from 1; the first click takes
the tool, further left and right clicks step the stage, wrapping, as in Remake; the button's hint says what the number
is ("Pole uprawne, etap wzrostu 3 z 7"). Esc lets go of the tool, and so does a
second click on the chosen house, road or erase button. On the map the left button places (one house a press; roads and
fields while dragged), and with the erase tool a click or drag erases whatever stands there, houses included. A right
click on the map lets go of the tool and never erases; with no tool, a left click selects, and the pointer is the
match's magnifier over what it would select. After a house the tool stays the same house. The pointer carries the match's build marks; an
erase marks everything that would go, a house with all its ground.

**Units** (ends 336): one page (decided by the owner), in groups under white Grey captions, no caption over the first.
Its body starts under the title, at T+124, 20 px below y0; y in the table is relative to that. A flat field here is 32x30
at a step of 37 across and 31 down, five to a row; the pictures are Remake's
([editor-town.md](../research/kam-remake/editor-town.md), section 3), the order of people that of the unit locks.

| Element | y | Notes |
|---|---|---|
| 14 citizens in the school's order, then "erase" | 0, 31, 62 | in the player's colour |
| "W warowni"; 9 warriors | 91; 105, 136 | |
| "W ratuszu"; 5 warriors | 165; 179 | |
| "Zwierzęta"; 8 animals | 208; 222, 253 | |
| "Liczba" and "Kolumny", or "Ryby" | 283; 296 | number fields with minus and plus, 20 high, repeating while held (after 200 ms, every 100 ms); count 1..200 and columns 1..25 for a warrior, fish 1..255 (default 10) for the fish, nothing for the rest |

A placed citizen faces south and has Remake's default condition (60 %), a group 50 %. The pointer carries a ghost of the
unit or the whole group, half transparent; an animal's is drawn whole, because at half strength the small water animals
vanish into the water. A group member whose formation tile is taken shows its ghost on the tile it would move to and a
red mark on its formation tile; a single unit that cannot stand shows the mark only. The right button turns a group
before it is placed, one of eight steps a click, Ctrl the other way; with any other choice it lets go of it. It never
erases. The page has no keys. While erasing, the unit under the pointer, or its whole group with the flag, is drawn in red, team colour
included, as in Remake, with no mark on the ground; a tile with nothing to erase shows the red cross.

### Locks

Three sub-tabs of Players with the titles "Blokada budynków", "Blokada jednostek", "Blokada handlu" (also their
hints), for the active player. A field is 32x32 at a step of 37 both ways, five to a row: houses in the build menu's
order, units in the groups and order of the Units page without erase and animals (white Grey captions "W warowni" and
"W ratuszu", 5 px under the group above), trade the storehouse's 28 wares. A 16x16 mark at (15, 15) of a field shows the
state (GUI main 32 red cross, 33 green tick). A hint names the item and its state: "Zablokowany", "Dostępny od
początku", "Dostępny po wymaganym budynku" (a house left normal) or "Dostępny" (an allowed unit or ware). A field is one
widget, a picture with an optional mark (`picture_field.hpp`), shared with the Units page.

| Page | States | Left click | Right click |
|---|---|---|---|
| Houses | normal, locked, granted from the start (only the required house is skipped) | next in that order | previous |
| Units, trade | allowed, locked | the other one | the other one |

### Players: settings (ends 336)

The first sub-tab of Players, so y0 is T+104. The start marker, the reveal markers and the minimap's circles show only
here. On the map, the start marker (GUI 391), the reveal markers (GUI 394) and their areas are those of the chosen player
only, in their colour. An area is a circle of the marker's radius around the middle of its tile, 48 segments laid on the
ground: a one-pixel line and a tint of alpha 32.

The house button and the sun button work alike: a press takes the tool, the button stays down while it is held, and
another press or Esc lets it go. With the house button down, a left click sets the start to that tile and a right click
lets the tool go. With the sun button down, a left click places a marker of the bar's radius (replacing one on that
tile), the right button, pressed or dragged, removes those under the pointer, Ctrl with the wheel steps the radius and a
circle in the chosen player's colour, tinted half as strongly, shows the area under the pointer. Taking one tool lets the
other go, and so does changing the sub-tab. A start cannot be removed, only moved.

| Element | x | y | w x h | Notes |
|---|---|---|---|---|
| Checkboxes "Człowiek", "SI" | 9 | 0; 22 | | |
| "Drużyna"; fields -, 1 to 7 | 9; the eight colour columns | 44; 63 | 21x21 | flat field, Grey caption |
| "Kolor"; 26 colours (the lobby's list, `content::kMpColors`) | 9; spread over 9..189 | 89; 108 + 23r | 21x21 | 8 per row, four rows; the hint is the colour's name; a map's own colour outside the list marks none |
| Reveal markers | 9 | 201 | 33x33 | flat button, GUI 394, down while placing; hint "Odsłonięty obszar" |
| Radius | 46 | 207 | 143x20 | track bar without a caption, radius 1..64 tiles on its thumb, 8 at first; what the next click places |
| "Pokaż całość" (Remake text 423) | 9 | 236 | 180x36 | checkbox: the whole map is revealed for the player; wraps to two lines in some languages |
| Start | 9 | 272 | 33x33 | flat button, GUI 391, down while setting; hint Remake text 421 |
| Start's coordinates | 46 | 272 | 143x33 | stone, "(x;y)" counted from 1; centres the camera on the start (hint Remake text 420); "-", disabled, without one |
| "Usuń gracza" | 9 | 306 | 180x30 | stone, Metal. Hint: "Usuwa też: 6 domów, 14 ludzi" |

TODO: the control for the default human has no place yet.

### Menu and pages without a tab

**Menu:** the match's menu page cut to what belongs in the editor, with the same widgets, sizes, spacing and positions
under the tabs, without a title: "Zapisz mapę", "Test mapy", "Rozmiar mapy", "Ustawienia mapy" and, after the larger gap, "Ustawienia" and "Zamknij edytor". Opening and creating maps
belongs to the main menu's editor page. Music and the map's name do not belong here; the name already stands over the
map. A save or test failure shows under the buttons. Settings opens the match's settings form.

"Zapisz mapę" opens the name entry under its own title. For a map that may be written over, the field holds its name and
confirming that name saves in place; another name writes a copy, which the editor goes on with. Closing with unsaved
changes first asks on the match's page for leaving. Esc and the Menu tab lead back.

**Map size** (under its own title): four rows, one per side (left, top, right, bottom), each a minus, a number field and
a plus (left click 1, right or Shift 10; a number below 0 cuts), then the new size, a message, "Zastosuj" and "Powrót".
The message is a hint while all sides are 0, the allowed sides (32 to 256) when a new side is outside them, otherwise
the houses, units and start positions a cut removes. "Zastosuj" is disabled in the first two cases. While the page
shows, the minimap draws the new bounds as a frame, shrinking the picture if they reach past the map. Enter in a field
only leaves it, so no stray key cuts the map; Esc leads back.

"Ustawienia mapy" replaces the menu with a view under its own title, one section per kind of setting. The fog's section: the
caption "Mgła wojny", the checkboxes "Dynamiczna" (checked for a map that says nothing) and "Zablokuj w lobby", each with a
hint naming the fog of war in full. "Wróć" follows; Esc and the Menu tab lead back too. Each change is one undo step.

**Pages without a tab.** The validation list and the selected house or group replace the content, keep the chosen tab,
show no sub-tabs and use the title line for their title.

**Validation list:** a column list of ten rows of 36 px over the page's width, without a header: the problem's name and
under it, grey, the player, the tile and the size of a patch; errors in red, the one last gone to in yellow. An empty
list reads "Brak problemów". The foot's button opens and closes it.

**A selected house, unit or group** opens in the match's own panel for it; the house panel already lays itself out for each type, so
no house gets a page of its own. Selecting makes the owner the active player, except for animals. What can be edited is what
Remake's editor edits ([editor-town.md](../research/kam-remake/editor-town.md), section 6): health, repair, delivery and
closed for the worker of a house, its wares in and out, the storehouse's wares, the barracks' weapons and recruits, the town hall's
gold, the flag point; condition with "Domyślne", direction, count and columns of units; fish in a shoal. A value gets a
minus and a plus with Remake's steps: left 1, right 10, Shift 100 and 1000; turn and column buttons step as in a match. One
held button is one undo step. Production orders and the rest a map does not keep are not shown.

A ware row of a house is a minus, the number, a plus and the ware's name, without ware icons; a house that takes orders lists
its outputs as such rows. A storehouse and barracks have one minus and plus under their cells for the chosen one; barracks
also have the flag point button, after which a left click on the map sets the point.

The unit panel is packed from the top: the flag beside the centred name; the picture with the condition bar, minus and plus,
and "Domyślne" beside it. The bar carries the value over the maximum, as the house panel's health bar does; the condition
steps down to 1, and "Domyślne" is disabled while the value is the default. For a group the two turn buttons, the
formation between the column buttons, and the member count with its minus and plus. An animal
shows its name only, without flag, picture or condition; a shoal also its fish under the name. The panel's name line stands on the title line. On the map a selected group's flag is highlighted, as in a match;
houses, citizens and animals get no mark.

## Foot

Anchored to the bottom of the window, with the margin below it that the frame of a match's pages leaves at height 768.

| Element | x | y | w x h | Notes |
|---|---|---|---|---|
| Undo, Redo, Layers, Problems | 9, 55, 101, 147 | H-60 | 42x36 | stone on the tabs' grid, GUI sprites 23, 24, 382, 54 |
| Problem count (Mini; orange) | ends 4 px inside the button's right edge | button y+25 | plate (text+3)x9 | black 70 % plate under the number |

The Layers button is pressed while layers are on. The box it opens over the map is black at 57 %, and everything in it is
flat, the closing X included.

**The lowest y a page may use is H-60, panel y 708 at height 768.** The Town page's house grid must fit above it: the
content of a page with sub-tabs starts at 371 and has 337 px, 27 px more than the Houses page takes.
## Icons

The sprites named above are the game's (GUI.rxx). One has no original and is the editor's own, monochrome, white with
alpha, in `assets_src/ui/icons/`: `plus_16` (add a player). Its shape is an own
drawing or follows Phosphor Icons 2.1.1, fill weight (MIT), with pixels drawn anew; the notice ships with them. Files are
named `<name>_<size>.png`.

## Known weaknesses

- With 8 or more players the full-brightness squares are the loudest thing on the panel.
- Short pages leave bare stone below the content, as in the match.
- The team fields are not a control the match has.
- Kind 22 (abyss) is a plain black tile; the 1 px outline is weak on the brightest sand and snow tiles.
- With one row of players there is bare stone between the squares and the tabs.
- Not yet seen in a picture: hover, hint bar, a map with 25 to 27 players.
- The number captions of the Units page sit tight over their fields.
- The red mark hides a small animal under it.

## Rejected

- The match's tab row under a framed head: full to the last pixel.
- Stone action buttons above the tabs, or 32x32 sub-tabs: they read as two tab bars.
- No tabs, one palette: ten equal buttons.
- The match's swords under the minimap: the pages need the height.
- A monochrome icon set of our own for tabs, tools and the foot: it does not look like the match.
- A look of our own (darkened panel, thin sliders and checkboxes of our own, sizes off the game's grid): it does not
  look like the original.
- Word sub-tabs for Town and 32x32 or full-width ones: a row of one fixed size, a whole number of which fills the width,
  holds more entries and reads as lower than the tabs.
