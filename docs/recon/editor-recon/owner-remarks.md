# Editor: the owner's remarks of 2026-12-22

Work list at `f038c519`, sorted into slices. Requirements are the owner's; where a match already has the pattern, the
editor uses the match's code, moved to a shared place if it is tied to the match. The file goes when the last row is
done.

UA, UB and UC are on `main`.

## UA: panel

| # | Requirement |
|---|---|
| 1 | The circle and square fields of the brush are as large as the player squares (21x21). |
| 2 | Sub-tabs keep the proportions of the main tabs, are smaller than them, and have one fixed size of which a whole number fills the content width; a shorter row is aligned left. Chosen: 32x28 at a step of 37, five to a row, the columns of the build grid. Town's two word buttons become such icon tabs. |
| 3 | No count of enabled layers on the Layers button. |
| 4 | The Menu page has no title and starts under the tabs as far as the match's menu does. |
| 5 | "Test mapy" moves from the foot to the Menu page: Zapisz mapę, Test mapy, Ustawienia, larger gap, Zamknij edytor. |
| 6 | A click on the open main tab closes it, so no tab is chosen, as in a match. |
| 7 | The match's swords and title return under the minimap, as a trial; player squares and all below move down. Where the window is too low for the pages, the logo is left out. Withdrawn by the owner after trying it: the pages need the height. |
| 8 | On the Painting page a right click, or a second click on the chosen swatch, lets go of the kind, so nothing is drawn under the pointer. |
| 9 | The player's village is called "osada" in Polish: "Planowanie osady" instead of "Planowanie wsi", and the same in every other text. |

## UB: terrain

| # | Requirement |
|---|---|
| 10 | Bug: grass painted into the middle of the river on "The River" shows no transitions, though the tiles around it are walkable; they appear only after water is painted over the edge. |
| 11 | The height brush also moves the vertices under a house. |
| 12 | The brush speed ends at 150 while our heights end at 255. Check whether 150 stands for the largest height in Remake; if so, use ours. |

## UC: map list

| # | Requirement |
|---|---|
| 13 | "Zmień nazwę mapy" and "Usuń mapę" on the main menu's editor page work. |

## UD: players and minimap

| # | Requirement |
|---|---|
| 14 | The start of a player is drawn with Remake's picture (a grey house), not a banner, and the tile under the pointer is not highlighted while it is set. |
| 15 | The editor's minimap shows the lobby's numbered circles in the players' colours and the lines that join a team, from the lobby's code. |
| 16 | Citizens are shown on the minimap in a match (the switch exists, off). |
| 17 | A road belongs to the player whose builder made it and has their colour on the minimap, if cheap. |
| 18 | Bug to explain: with dynamic fog a storehouse has a large explored circle around it at the start, which nothing in the map asks for. |

## Questions to research

- Remake's transition masks between kinds: how they work and whether they would improve ours.
- Options of the kind brush: amount of a deposit (none included), random variants of a ground, "replace hand-placed
  tiles", "objects on terrain", direction of water.
