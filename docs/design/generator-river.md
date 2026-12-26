# Generator: areas, borders and the river

Design of 2026-12-26, a proposal for review and then the owner's yes. Nothing here was run or pictured. Marks: **[O]** owner
decision ([direction.md](../direction.md), [strategy.md](strategy.md)), **[E]** evidence (hand maps, code, outside
sources), **[A]** my assumption. Unmarked text is the design itself.

## What it has to do

- **[O]** 2-12 players, 0-4 teams in any arrangement; starts depend on the seed; allies settle close. Only start resources
  and building room are about equal; no mirrored maps.
- **[O]** Borders steer where one walks and what one holds. A border need not lead to an enemy, and the middle may have its
  own. With dynamic fog an open field is a free way into a village.
- **[O]** Crossings are counted per border and there are fairly many: more than can be manned, not so many that an enemy
  slips in unseen.
- **[O]** The river is continuous and good looking whatever it separates (model: Across the Desert, Golden Cliffs). It
  usually divides enemies; a map may have none if something else makes the borders.
- Hard rules of this design: everyone can walk to everyone; nobody starts next to an enemy; start resources lie on the
  player's own side of every border.

## How areas and river depend on each other

| Variant | For | Against |
|---|---|---|
| A. Starts and areas first; the river is routed along borders between them | exact control of who is parted; starts unconstrained | the river is a ruled political line between starts, against **[O]** on its look |
| B. River drawn blind; starts and areas fitted round it | the river owes nothing to the players | a blind river can leave one bank too small or cut where a team needs ground; fixed only by redrawing |
| **C. River shape drawn freely, its position from one number (share of ground per bank); then starts; then areas** | river for its own sake; no start is ever in its way; the teams take whole banks | one river parts two sides only; a third team needs another border |

**Recommendation: C. Confidence: moderate (about two in three)**, since no picture or match has tested it. Strongest
alternative: **A**, the route of Unexplored 2, where rivers grow along region borders **[E]**
([article](https://gamedeveloper.com/design/generating-world-maps-for-unexplored-2)). B is C without the one number. Age of
Empires II likewise lays terrain first and adds crossings afterwards on paths between players' lands **[E]**
([RMS reference](https://docs.racket-lang.org/aoe2-rms/sections.html)).

## The plan

| Part | Holds |
|---|---|
| river (0 or 1) | course points with a width each |
| area | a place (seed point) and an owner: a player or nobody. Its tiles are a computed byte map, not a property |
| border (pair of touching areas) | kind: `open`, `soft` (rock to walk round), `hard` (river, closed rock); its crossings |
| crossing | place on the border, direction, width |
| `taken` | computed tile mask: water, banks, the lowered slope, crossings with their approaches |

No ground, resources, woods or roads. Teams are read from the settings, not stored. **If rock or groves need more than this,
the plan has started to describe the whole map and the small-plan hypothesis of [direction.md](../direction.md) has
failed.**

## Order of steps

`plan → meadow → river → start place → (rock and stone) → grove`

1. **Has the map a river**, drawn from the seed. Until rock exists, always (nothing else can make a border).
2. **Bank shares.** Teams are dealt into two banks, player counts as even as whole teams allow (no teams: players halved).
   The ground on each side of the river is to match its players' share.
3. **Course** (next section): shape from the seed alone, position from those shares.
4. **Starts.** Seats go round the square ring at `size / 6` the generator uses today, with a seeded rotation and each seat
   pushed about 4 % of the side **[E]**. The river cuts the ring into two arcs, one per bank; a bank's teams take
   consecutive runs in seeded order. Ring spacing is 1 unit between allies, at least 1.5 between different teams (hand maps:
   nearest enemy about twice as far as nearest ally **[E]**), and at the river at least what keeps both starts about 26 tiles
   off the water. Without teams all spacings are equal but for the river.
5. **Neutral areas [A]:** a seed where a place is far from every start (mostly the middle), at most one per bank.
6. **Areas:** all seeds flood the tiles by cheapest way over a noisy integer price; water cannot be crossed, so each area
   lies on one bank.
7. **Borders:** every pair of touching areas. Across the river: `hard`. On one bank, between allies: `open`; otherwise
   (enemies, or a neutral area) `hard` or `soft`, recorded now and built by the rock element.
8. **Crossings** (below).

The meadow passes `taken` to `spreadCalm` as `blocked`. The grove picks its site last, from ground that is not `taken`,
not under rock or the start place, and inside the player's own area (today's grove draft says "nearer to this start than to
any other"; the area map replaces that). `ElementInput` gains `const Plan&`; elements read areas, borders and `taken`,
never the course.

## The river's shape

- **Course:** a chord from one map edge to another, seeded direction, passing the middle at up to 0.4 of the half size
  (hand long rivers: median .38 **[E]**). Sideways offset is a function of the distance along the chord, so it never crosses
  itself: a broad sag of up to 0.15 of the side **[A]** plus bends, half a wave about every 22 tiles, swing about 4
  **[E]**. Length over straight line should reach the hand median of about 1.2-1.4 **[E]**. No oxbows or branches.
- **Width:** a per-map base round 5, varying along the course between about 2 and 9, narrower at crossings (hand median 5,
  narrowest decile 2.5, widest 9 **[E]**). Never under two vertices: a one-vertex diagonal water line leaks, because a
  diagonal step looks only at objects (read in `walk_connect.hpp`, not run **[E]**).
- **Banks:** the meadow's ground sinks to the water over about 3 tiles, about 16 units **[E]**; the shoreline is ragged by a
  vertex; grass and dirt, no sand beach as a rule **[E]**. Shallow patches, plants and pebbles come with the look slice and
  follow the picture samples.
- **Ends:** map edges only. Hand rivers also end in rock or lakes **[E]**; those wait for the elements that make them.

## Crossings

On every `hard` river border of length L tiles along the course: `max(2, round(L / 28))` crossings (one if L is under 40,
none under 16, where the neighbours have another way **[A]**), widths drawn from 6-14, evenly spread with seeded jitter, at
least 10 closed tiles between two and 8 from a junction, preferring straight narrow reaches. Between allies the same rule
with half the spacing **[A]**. A two-player map at edge 128 gets about 5.

| Form | Made of | Today **[E]** (code) |
|---|---|---|
| Sand ford | land vertices across the water, single water specks never adjacent | writable; walkable; no road |
| Green shallows (walk through) | saved tile pictures: by corner kinds alone tiles 121, 122 are closed | **not writable**: the generator's flat document has no look table (`document.cpp:158,671-685`) |
| Stone bridge | tile pictures and heights | **not writable**, same missing writer |

So shallows are not cheaper than bridges: both need one `mapdoc` writer that makes the look table. Slice 1 uses the sand
ford (hand maps: land gaps 28 %, shallows 58 %, stone bridges 12 % **[E]**).

## The four proposals

1. **Area = place and owner; border = kind and crossings. Holds, with three additions.** The river is an item of its own,
   since it runs through several borders and keeps one course and width; a crossing needs a place and width; an `open` kind
   is needed for borders that are deliberately nothing.
2. **River first; then borders where wide open ground is left between enemies. Holds in part.** First in shape, not in
   position: it needs the bank shares, and starts follow it. The later borders need the teams, but they should not be found
   by looking for open ground on finished terrain, nor only between enemies: give every non-ally border a kind, since
   borders with the middle count too, and judge each border singly.
3. **A crossing every 25-30 tiles, 6-14 wide, shallows first, bridges later. Spacing and width hold as a start:** hand
   crossings are 26 apart (p25 18, p75 36), enemy ways 27 apart and 5-17 wide **[E]**; half the hand rivers have none
   found, so this is our fog's rule, not theirs. **"Shallows first" does not hold as cheap** (table above).
4. **Building room may differ by about 15 %. Holds as a tolerance, not a target.** Keep calm ground exactly equal; where
   the river would wall a share in, `spreadCalm` today cuts **every** share to that size (`calm_ground.cpp:68-77`) and could
   instead leave the others up to 1/0.85 of it. Check separately that buildable tiles of the own area within 40 tiles of
   the start differ by at most 15 % **[A]**. Whole areas need not: hand maps with 8 players have smallest/largest land
   .35-.53 **[E]**.

## By players, teams and no river

| Case | Behaviour |
|---|---|
| 2 players | the river between them, at any angle; several crossings |
| 2 teams, any sizes | one team per bank; the bank share follows the sizes (5 v 1 gives a narrow bank) |
| 3-4 teams | whole teams to two banks; teams sharing a bank are parted by rock (only meadow until it exists) |
| no teams, up to 12 | half per bank; the river parts neighbours at two places, rock does the rest later |
| no river | same ring and runs with one arc; every border is rock, soft or hard |

Today's settings give only equal teams of consecutive players (`generate.hpp`); "any arrangement" needs a team per player
in the settings. The rules above already take that.

## When a rule cannot be met

After painting, `generate()` checks on the display world: all storehouse entrances share one walk area (`walkConnectAt`; the
map check alone passes a map cut into two halves **[E]**, `validate.cpp:147-190`), start distances hold, calm and building
room are within the tolerance, start resources are in the owner's area.

- A crossing that does not connect is widened; then the course is redrawn, up to 8 attempts.
- Still failing: no river, the reason in `Report.failures`. A hard rule is never traded for the river.
- Too few long reaches for the crossings: fewer crossings but never zero on a border that needs one.

## Determinism

The plan is integers and `core::Fixed` only: seats, `core::ValueNoise` for bends and price, flood with integer costs and
ties by tile index. Painting heights may use the mapgen rule (`double` with `+ - * /` and `sqrt`). The plan and the river
have their own numbers in `Element`; each part its own salt, a redraw its attempt number in the key. The number of draws
never depends on hashed order or addresses.

## Slices

| # | Visible in the game | Contents |
|---|---|---|
| 1 | Seeded starts and a continuous river with banks and sand fords, at any player and team count the panel offers | course, width, bank shares, ring seats, fords every ~28 along the whole course, `taken` in calm ground, connection check, tests |
| 2 | Crossings that follow borders | areas, neutral areas, borders, per-border count, team per player in settings, building-room check |
| 3 | The river looks like a hand map's | look from the samples: shallow patches, ragged rim, plants, water turned along the flow |
| 4 | Green shallows, then stone bridges | the picture writer in `mapdoc`, tests of save and walking |
| 5 | Rock builds the other borders | rock element reads kinds; fish shoals |

Critical tests: equal settings give equal maps; 2, 8 and 12 players over several seeds share one walk area; without its
crossings the river parts the banks (catches diagonal leaks); calm shares as above and passing the house rule.

## What would prove this wrong

- Lit pictures look like a ruled ribbon or a trench across the meadow's relief (then the course must follow low ground,
  and the plan must know the swells).
- Seeds look alike: ring seats and one chord give the same composition every time.
- In play the fords are all held and the match stalls, or enemies still walk in unseen: the spacing or the border idea.
- Three or more teams need a second river or branches, or rock cannot close a border from the kind alone.
- The retry ladder fires often, especially the walled calm share.

## Open for the owner

- **First crossing a sand ford, green shallows later?** Recommendation: yes; the river can be judged in the game sooner.
- **A river on every map until rock exists?** Recommendation: yes; afterwards about three maps in four **[A]**.
- **May the river also run between allies for a stretch?** Recommendation: yes, with twice the crossings.
- **Is "enemy at least 1.5 times farther than the nearest ally, on the ring" enough for "not next to an enemy"?**
  Recommendation: yes, judged in play; without teams it only means an even distance.
