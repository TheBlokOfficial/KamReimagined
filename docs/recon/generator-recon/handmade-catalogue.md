# Catalogue of hand-made maps: first sample (4 maps)

For the owner to judge before more maps are added. Layout patterns over 18 maps are in
[map-composition.md](../../research/kam-remake/map-composition.md) and are not repeated here.

## Pictures and limits

- No new pictures were made (the agent had no shell). All except the owner's sample are existing ones from
  `screenshots/inspiration/` (ignored by git, `.gitignore:25`), made by `screenshots/inspiration/capture.py` in **our**
  map editor from the installation's `.map`: no houses, units, start positions or deposit totals.
  `screenshots/generator/handmade/` was not created.
- Short of the brief: each installation map has 3 close-ups, not 4 to 6; the owner's sample has none. Its other places
  are marked "whole" and located by pixel `px(x,y)` in the whole picture (longest side about 1500-1600).
- "Seen" below is what the picture shows; **[I]** is inference. Tile coordinates are the middle of a close-up
  (zoom 1, about 34 x 24 tiles).
- To add close-ups: `python -I screenshots/inspiration/capture.py spot screenshots/generator/handmade X,Y,1.0 "<map.map>"`
  (needs `build/release/src/app/kam_reimagined.exe`, which exists).

Paths: `W/` = `screenshots/inspiration/whole/`, `R/` = `screenshots/inspiration/raw/`; `.map` files are under
`D:\Gry\KaM Remake Beta r16397\MapsMP\<name>\`.

| Map | Character | Whole | Close-ups |
|---|---|---|---|
| A. Owner's sample (name not identified) | rivers, winding road, ruins, open green | S | none |
| B. Paradise Island | island: snow north, sand south, waterfalls | W/0001.png | 3 |
| C. Forgotten Lands | wooded inland, lakes, ridges | W/0018.png | 3 |
| D. Center Castle Looting | four lakes round a central block, snow-capped massifs | W/0024.png | 3 |

S = `C:\Users\TheBlok\AppData\Local\Temp\claude\78055856777b22cd\81df9aa4-12c6-48a8-a22c-69156d7c7b6c\images\1.webp`
(a temporary folder: keep a copy if it is to serve as a model).

## A. Owner's sample

| Elements | Where (S) | Why it works / how it joins |
|---|---|---|
| road, ridge, pass | px(470-600, 790-970) | The road bends with the foot of a narrow grey ridge; the dirt is wider than a track and frays into grass, so road and rock read as one valley. |
| waterfall, bridge, road | px(780-1000, 1320-1440) | Two falls, each between rock jaws, with the road crossing between them: rock frames the crossing and leaves the deck clear. |
| river head, bridge, rock | px(930-1070, 400-600) | A river starts under a short bridge and leaves along a ridge on one bank; the other bank is open meadow. |
| wide river, bridge, wall | px(0-200, 1090-1400) | The river widens downstream; the bridge sits where walls and banks squeeze it. |
| river, marsh | px(440-640, 380-640) | The river ends by breaking into shallow grassy patches: no hard edge between water and meadow. |
| ruins, walls, grove | px(0-390, 190-470) | Broken rectangles with trees and dirt inside read as an old town, not as one more obstacle. |
| stone field | px(640-1020, 540-960) | A dozen separate outcrops of very different size (labels 78 to 2091) in open meadow: a middle with places to fight round. |
| start kit | px(0-390, 560-900) | Coal against the map edge, rocks in a loose arc, a broad clear patch for the town; dark soil fades into grass. |

## B. Paradise Island

| Elements | Tile / picture | Why it works / how it joins |
|---|---|---|
| waterfalls, massif, pool | (37,160) R/0013.png | A diagonal rock spine holds two falls at two levels; water zigzags round it, so river and mountain are one object. |
| stone outcrops, grove, meadow | (157,192) R/0224.png | Three outcrops with a thin pebble rim; cypress pairs at their ends tie them to the broadleaf grove; a dark gravel hollow breaks the green. |
| meadow, yellow massif, lake, sand | (97,180) R/0300.png | Rock runs into the water; a notch with two trees softens the foot; sand, grass and dark soil change through ragged patches. |
| chained falls, basin, ring of rock | whole px(650-1050, 640-1070) | The central landmark: three falls step through yellow rock into a basin with islets. |
| causeway, river | whole px(290-540, 850-930) | A straight dirt strip with stone edges where the river is narrow; dirt continues on both banks. |
| snow, dirt, grass, sea | whole px(100-1550, 90-470) | Snow never touches grass: a dirt band lies between; the coast has a paler ice shelf. |

## C. Forgotten Lands

| Elements | Tile / picture | Why it works / how it joins |
|---|---|---|
| dirt hollow, rolling meadow | (17,64) R/0088.png | A diagonal dirt trough with grass hummocks and tufts inside; empty ground still has relief. |
| lake, wooded tongue, rock bank | (105,44) R/0134.png | Water loops round a wooded tongue; yellow rock closes one bank, pebbles and marsh grass the others: three different bank types in one view. |
| ridge, cypresses, woods, scarp | (145,100) R/0279.png | Cypresses trace both flanks of a thin ridge; each grove is one species; a thin earth scarp carries the line on. |
| central massifs in a dirt basin | whole px(580-1120, 770-1200) | Broken grey crescents with ways between them, all on one dirt floor that runs out as tracks. |
| bridge, lake, beach, rock | whole px(40-450, 890-1160) | The bridge closes the neck of a lake; rock walls and a sand beach take the other shores. |

## D. Center Castle Looting

| Elements | Tile / picture | Why it works / how it joins |
|---|---|---|
| lake, beach, dead wood | (173,152) R/0166.png | A sand rim of uneven width; dead trees on one shore and living ones on the other. |
| massif, pine belt, coal, waterfall | (69,12) R/0215.png | Grass to the rock foot, then a diagonal pine belt on dirt, small coal patches, and a fall between rock walls with sand landings. |
| forest, meadow | (81,104) R/0236.png | Pine, dead trees and cypress in clumps on dirt, with a lighter grass lane winding through: a forest one can walk. |
| central block, lakes | whole px(430-1110, 830-1150) | Four small rock squares make a "castle" in the middle, with lakes around it and ground between them. |
| snow-capped massifs, causeway | whole px(880-1300, 540-810) | White caps on yellow rock mark landmarks seen from afar; a broad causeway splits one lake between two of them. |

## Whole-map view

Seen:

- **Starts** (A only): four building groups near the middle of each edge, a diamond, each on the map's rim.
- **Kits** (A): coal fields of similar size at each rim (1795-1975 left, right and bottom; 715 + 1129 at the top).
  Labelled amounts repeat between opposite starts (975/807/96 top and bottom; 349/228 and 460 left and right) while the
  ground round them differs. [I] Balance is by amounts and distance, not by mirrored terrain. [I] White labels are
  stone, coal and fish; blue and yellow are the two ores.
- **Routes:** A has one broad winding road from top to bottom with branches to the sides; D has dirt lanes crossing at
  the centre; C has diagonal dirt bands; B has no road, only gaps between water and rock. [I] Where there is a road it
  leads the eye to the crossings.
- **Water:** A uses three river systems that split the map and end in marsh or rock; B has the sea round everything and
  a river-and-rock spine; C has small lakes, mostly near the edges; D has four lakes round the centre.
- **Mountains:** nowhere one big range. Many separate masses and narrow hooked ridges of very unequal size.
- **Woods:** many small clumps (A), bands and groves over much of the land (C, D), light scatter (B).
- **Empty meadow:** A keeps the most, above all round the starts and in the middle; even there it has folds, lighter and
  darker grass and tufts.
- **Middle:** always has its own thing: stone field (A), falls and basin (B), massif basin (C), castle and lakes (D).

Shared [I]: relief and ridges run along the screen diagonals; dirt is the glue (under woods, coal, rock feet, crossings)
and never a clean-edged blob; the map edge is filled with rock, water or coal; each map has one dominant arrangement.
Differences: how much water separates (B, A much; C little), how formal the plan is (D nearly four-sided; C loose),
climate (only B and D use snow). Four maps are a sample, not a rule. For B, C and D, starts and deposit amounts were not
seen at all.

## World elements seen

meadow (flat and rolling, grass tints) · dirt patches and troughs · dirt road or track · dark gravel soil · coal ·
grey rock and yellow rock (outcrop, ridge, massif, ring) · earth scarp · snow and snow-capped rock · sand, beach ·
sea · lake, pond · river · stream and marsh shallows · waterfall · ice shelf along coast · island, islet, sea rock ·
causeway (land strip bridge) · arched stone bridge · walls and ruins · rock "castle" block · pine, broadleaf, cypress
and dead-tree woods · scrub tufts, stumps, flowers, small stones · fish (A, label only).

Not in these four: swamp proper, lava, wooden bridges (seen in other whole views, e.g. W/0006.png bottom). Existing
pictures for them and for stronger single examples are indexed in `screenshots/inspiration/README.md` (causeway
R/0068, fall with causeway R/0028, coal R/0188, scarp R/0170). W/0006.png (Ending the Tyranny) is the closest in style
to the owner's sample: roads, bridges, chained falls.
