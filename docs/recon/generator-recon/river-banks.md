# Scarps, by rivers and away from them

Read from `.map` of KaM Remake r16397 by throwaway scripts, and looked at in the editor. Sheet:
`.claude/heliotrop/returns/river-scarps/sheet.png` (original graphics, never into git). Certainty: **high** = counted or
seen and robust to the rules; **medium** = depends on the detection rules; **low** = a few places or a rough estimate.

## What a scarp is

Defined from two places the owner pointed at, both on `MapsMP\Golden Cliffs` (the figures read from its "Bonus" copy):
a thin winding band of brown rock in a meadow (vertex 100,49) and a band of grey rock falling straight into the river
(32,86).

**A narrow band of ordinary mountain rock where the ground steps from one level to another**: grass above; grass or
water below. A mountain is a broad mass, or a thin ridge whose ground drops again behind it. Narrowness alone does not
make a scarp: **what is behind the rock stays high** (high). The high side is no flat plateau; it slides gently down.

| | band in the meadow (100,49) | band at the river (32,86) |
|---|---|---|
| length / width, vertices | about 17 (read as two stretches, 12 and 8) / 2-3, wider at the hooked end | 30 / 5 |
| drop, foot to top (file heights 0..100) | 41 and 55 | 81 (water 0-10, lip 70-90) |
| ground 2-4 behind the band, above the foot | 34 and 45 | 55 (stays 60-75 for many tiles) |
| kind, commonest tiles | iron mount (yellow-brown): 164, 184, 168, 160, 188 | gold mount (grey): 157, 158, 176, 147, 156, 159 |

## Rule used to count

`MapsMP`, 197 maps after dropping near copies, 396 rivers (water outside radius-8 lakes, extent 36+, five times longer
than wide; not the rule of [rivers.md](rivers.md), which has 172 maps). Rock is stone, gold or iron mount or ore. From
every non-rock vertex beside rock a line runs into the rock: band at most 7 vertices; then 3 vertices of dry open
ground; drop 25+; ground behind 20+ above the foot and 40 % of the drop. Neighbouring hits join into a stretch; 6+
long counts. **River** = most of it within 4 vertices of river water; **other water**; else **dry**. By eye about 6 or 7
of 10 random finds are clear scarps (12 seen, low); the rest are massif flanks, lumps or castle walls. Read counts as
upper bounds. Both examples are found.

## How common (medium)

| | stretches 6+ | 10+ | maps |
|---|---|---|---|
| all | 2458 | 1489 | 168 |
| river | 248 (10 %) | 153 | 73 |
| other water | 185 (8 %) | 121 | 79 |
| dry | 2025 (82 %) | 1215 | 164 |

- River scarps touch 152 of 396 rivers (38 %) and take very roughly 5 % of bank length (low).
- **A looser "rock strip on the bank"** (band at most 7 wide with open ground behind, no height asked) is what a viewer
  also reads as a river scarp: 14 % of bank vertices, 635 stretches, 66 % of rivers have one; a massif at the water is
  6 % of bank vertices. The figures on water gap, bends, ends and opposite bank below are from this looser set.

## Numbers (p10 / 25 / 50 / 75 / 90, medium)

| | river (248) | dry (2025) |
|---|---|---|
| length | 6 / 8 / 12 / 21 / 32 | 6 / 8 / 12 / 17 / 23 |
| width of rock | 2 / 3 / 4 / 5 / 6 | 3 / 3 / 4 / 5 / 6 |
| drop, foot to top | 42 / 49 / 61 / 72 / 83 | 43 / 50 / 60 / 71 / 80 |
| behind, 2-4 past the band | 28 / 37 / 46 / 58 / 71 | 29 / 36 / 46 / 58 / 68 |
| 8 past the band | 12 / 23 / 35 / 47 / 58 | 10 / 21 / 33 / 48 / 61 |
| 14 past the band | 5 / 12 / 24 / 37 / 47 | 1 / 10 / 23 / 36 / 51 |

- 33 height units are one tile on screen: the usual drop of 60 is about 1.8 tiles.
- Faces (the side that drops): river south 42 %, north 28 %, east 15 %, west 15 %; dry south 49 %. South faces the
  viewer and is preferred, but every direction occurs, so both banks get scarps (high). No other relation to light found.
- Rock kind on rivers: gold mount (grey) 52 %, iron mount (yellow) 32 %, ore and plain stone 16 %.
- **At the water** (looser set): the rock starts at the bank and touches the water 74 %; one vertex of ground 7 %; a
  strip of 2-3 vertices 19 %. The shore is the game's own cliff art: tiles 236, 237, 239 make up 87 % of the tiles
  that have both rock and water corners.
- **Bends** (stretches 10+): middle pushed into the land (outer bank) 60, towards the water 88, neither 169. No rule.
- **Both banks** face each other in 38 % (a gorge); otherwise the far bank is mostly soft ground.
- **Ends**: 60 % run out on open bank, 20 % into a massif, 13 % into another band after a break. Towards an open end the
  drop is about 0.6 of the stretch's within 2 vertices and 0.85 at 2-4, so it fades over about 4.
- **Walking**: no: every mountain kind is impassable, so units go round an end or through a break (high).

## What is not a scarp

- **A mountain at the water** (sheet 8): wider than 7, or with ground falling again behind it.
- **A steep grassy or sandy bank** (rise 33+ within 7 vertices, no rock): 911 stretches, the longest on Drastic
  Measures and Across the Desert. It is walkable and is river relief, not what the owner showed.
- Earth paths (noticed only): dirt roads run to bridges on Petra and Defending the Homeland; not measured.

## For the generator

**An element of its own, sharing the mountains' tiles.** Kinds, tiles and rock-to-water transitions are those of
ordinary mountains, and `terrain_transitions.json` already maps water under rock to 143, 237, 239, 200, 236. What differs
is the shaping: a one-sided step, not a mass with a crest. A shaper taking a line and a high side serves river and dry
scarps alike, so a rebuild of the river does not touch it.

To lay one along a river it knows nothing about, reading only the finished terrain:

1. Find the water and its bank line; pick a stretch of 8-20 with no rock, crossing, road, house or start close by, and
   room for about 14 tiles of ground behind it. Prefer a bank whose face looks south.
2. Keep off crossings, shallows and their approaches, and off calm ground (every player's equal share); afterwards
   check that everything reachable before is still reachable, because rock cannot be walked.
3. Paint a band of 3-5 rock vertices from the bank vertex landward, one rock kind per stretch.
4. Heights: raise the land side to about 45 above the foot at 2-4 tiles behind, sloping off to about 23 at 14; the step
   itself (about 60) sits in the rock; fade over 4 tiles at both ends. Water heights stay. Because it raises ground up
   to 14 tiles back, it must run before anything that needs that ground flat.

[scarps.md](scarps.md) measured dry scarps with another rule (side difference 18+) and agrees on width, drop and the
gently rising high side; its slice map names generator files that are not in `src/mapgen` today.

## Not measured

Scarps on diagonal tile art; `Maps` and `Campaigns` here; a walk test in the game; share of bank length exactly; whether
the editor's stroke reproduces the hand shore when rock is painted over an existing bank (the table says it should).
