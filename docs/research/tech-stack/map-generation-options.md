# Random map generation: player options and map types elsewhere

Read 2026-12-23. **V** verified in the cited source (pages read through a summarising fetch or search excerpt),
**I** inference or idea, **U** not verified. "Forum" means player opinion, V only as "a player said this".
Fandom, Liquipedia and AoE support pages refused fetches, so AoE layouts rest on in-game blurbs and search excerpts.

## 1. Player-facing generation options

### Civilization VI
- **V** Map type (Continents, Fractal, Inland Sea, Island Plates, Pangaea, Shuffle, Archipelago, Seven Seas, Lakes,
  Primordial, Splintered Fractal, Mirror, real-world maps...); size Duel 2 / Tiny 4 / Small 6 / Standard 8 / Large 10 /
  Huge 12; World Age New/Standard/Old/Random; Temperature Hot/Standard/Cold/Random; Rainfall Arid/Standard/Wet/Random;
  Sea Level Low/Standard/High/Random; Resources Sparse/Standard/Abundant/Random
  ([PCGamesN](https://www.pcgamesn.com/civilization-vi/civ-6-difficulties-speeds-map-types-options)).
- **V** (small-sample tests by a fan, [comradekaine](https://comradekaine.com/civilization6/settings/map-settings-advanced/)):
  New world up to 75% more hills and more volcanoes, Old flattens; Cold up to 250% more tundra; Hot 40-70% less
  tundra/snow; Arid/Wet = less/more forest and marsh; High/Low sea = land -/+ 7-12%.
- **V** forum: Start Position Balanced / Standard / Legendary changes start scoring, not the map-wide Resources setting.
  Balanced narrows the range (lowers the best), Legendary raises the floor with a minimum of resources nearby
  ([thread](https://forums.civfanatics.com/threads/in-advanced-setup-what-specifically-does-start-position-do.635630/)).

### Age of Empires II DE and IV
- **V** AoE4: the map layout and the biome (look) are chosen separately
  ([map and biome list](https://aoe4.gamesref.com/maps)); 70-odd maps, each limited to 1-5 biomes.
- **V** AoE4 "Generated Map": a named set of parameters producing random layouts, the same process as core maps
  ([support, excerpt](https://support.ageofempires.com/hc/en-us/articles/4865310033684-Generated-Map-Basics)).
- **V** forum: a shared seed reproduced terrain but not resources; patches change what a seed gives
  ([thread](https://forums.ageofempires.com/t/megarandom-map-generation/224242)).
- **U** Exact lobby lists (size, team positions, seed field). **I** Both choose mostly a map script and a size; they
  offer few climate or richness sliders, the variety is in the script catalogue.

### Northgard
- **V** forum: custom game has team settings, player count, team placement, map size, map balance, seed
  ([thread](https://steamcommunity.com/app/466560/discussions/1/1747893552158201620/)). **U** the values.
- **V** "Balanced map generation" added May 2018, only Duel, 2v2, 3v3, 4v4, 2v2v2, balanced per team, not per player
  ([patch news](https://store.steampowered.com/news/posts/?appids=466560&enddate=1529595935)).

### Heroes 3 (VCMI, HotA)
- **V** Lobby: size, levels, human/CPU player count, team count, computer-only players and teams (each may be Random),
  water content, monster strength, roads per road type, template or Random, per player colour/town/hero/team
  ([CMapGenOptions.h](https://raw.githubusercontent.com/vcmi/vcmi/develop/lib/rmg/CMapGenOptions.h)).
- **V** Water none/normal/islands; templates restrict allowed water, size and player count. Zone types playerStart,
  cpuStart, treasure, junction, sealed; connections guarded, wide, repulsive, portal; roads true/false/random
  ([template format](https://raw.githubusercontent.com/vcmi/vcmi/develop/docs/modders/Random_Map_Template.md)).
- **U** HotA's current lobby list. The **template** is the real "map type": the sliders are few.

### Neroxis (Supreme Commander FAF; BAR)
- **V** `--spawn-count` (default 6), `--num-teams` (default 2; 0 = no teams, asymmetric), `--map-size`
  ([BasicOptions](https://raw.githubusercontent.com/FAForever/Neroxis-Map-Generator/develop/generator/src/main/java/com/faforever/neroxis/generator/cli/BasicOptions.java));
  `--seed`, `--terrain-symmetry`
  ([CasualOptions](https://raw.githubusercontent.com/FAForever/Neroxis-Map-Generator/develop/generator/src/main/java/com/faforever/neroxis/generator/cli/CasualOptions.java)).
- **V** Custom style: biome, terrain style, resource style, prop style, reclaim density 0-1, resource density 0-1
  ([CustomStyleOptions](https://raw.githubusercontent.com/FAForever/Neroxis-Map-Generator/develop/generator/src/main/java/com/faforever/neroxis/generator/cli/CustomStyleOptions.java)).
- **V** Visibility Tournament / Blind (no preview) / Unexplored (no preview, fog over terrain)
  ([VisibilityOptions](https://raw.githubusercontent.com/FAForever/Neroxis-Map-Generator/develop/generator/src/main/java/com/faforever/neroxis/generator/cli/VisibilityOptions.java)).
- **V** A map name encodes version, seed and options, so it can be regenerated
  ([forum](https://forum.faforever.com/topic/17/neroxis-map-generator)).
- **U** BAR's own lobby options. An unofficial BAR tool is built on Neroxis ([Eclipse](https://eclipseforeverbeyond.com/)).

### Settlers and Anno
- **V** Settlers 4 HE: players 2-8, size 256-1024, land mass 10-90%, minerals Lower/Normal/Higher, mirror axis
  (none, short diagonal, long, both), shareable key = settings + seed
  ([s4-mapfinder](https://github.com/Sir-hennihau/s4-mapfinder)).
- **V** Anno 1800: map type Random/Archipelago/Atoll/Island Arc/Corners/Snowflake; world size; island size; island
  difficulty (more mountains and rivers, smaller beaches); raw materials; fertilities; revealed map; start with a
  settled island or choose the harbour site; seed
  ([devblog 2018](https://www.ubisoft.com/en-gb/game/anno/1800/news-updates/5jpMEFTsLQiwlXEjtyYcaR/devblog-have-it-your-way)).

## 2. Map types and archetypes

AoE2 quotes are in-game blurbs ([aoe2db](https://aoe2db.com/maps), **V**). Fit and play effect are **I**.

| Archetype | Composition | Play | Fit: land only, slow economy |
|---|---|---|---|
| Open field (Arabia, Dry Arabia) | little between players; AoE4 version has no water, cliffs or elevation ([fandom excerpt](https://ageofempires.fandom.com/wiki/Dry_Arabia)) | early raids, scouting | good only if rushes are slow or peace time exists |
| Walled clearing (Arena) | forest and walls ring each base, contested middle | boom, late war | very good; suits a long build-up |
| Forest lanes (Black Forest) | "paths through the forest" | chokepoints, turtling, siege | very good; woodcutters erode or regrow walls |
| Team barrier (Michi) | "impenetrable forest separates the teams until one breaks through" | allies safe, one front opens late | good; breakthrough is a shared event |
| Central divider of forest (Hideout) | like Arena but forest in the middle, resources outward ([search excerpt](https://ageofempires.fandom.com/wiki/Hideout)) | defence, then flanks | good |
| Central prize (Gold Rush, Golden Pit) | gold on a central hill or ravine, wolves | forced fight over one place | very good: finite ore makes the centre matter |
| Rivers with fords (Rivers, Highland) | narrow rivers, guarded shallows; gold on islets ([excerpt](https://ageofempires.fandom.com/wiki/Rivers)) | ford control | very good |
| Mountain range / valley / plateau (Neroxis `MOUNTAIN_RANGE`, `VALLEY`, `DROP_PLATEAU`; AoE4 Mountain Pass) | ridges cut the map into passes and levels | few approaches, army split | very good: ore lives in mountains |
| Central lake, land bridge (Neroxis `CENTER_LAKE`, `LAND_BRIDGE`) | water forces a ring or a bridge | flanking vs one front | good with no boats |
| Nomad | villagers scattered, no Town Center | site choice is the opening | weak: long silent start, needs resources everywhere |
| Islands, Migration | sea between players | naval | does not work |

**V** Neroxis map styles: basic, big/small/one island, centre lake, drop plateau, flooded, high reclaim, land bridge,
little mountain, low mex, mountain range, multilevel, valley, rivers, rivers and oceans, fractal land/plateau/navy,
Setons-like ([MapStyle](https://raw.githubusercontent.com/FAForever/Neroxis-Map-Generator/develop/generator/src/main/java/com/faforever/neroxis/generator/util/serial/MapStyle.java)).

## 3. Unequal random maps; praise and complaints

How inequality is handled
- **V** Civ: an explicit Balanced/Standard/Legendary choice (section 1).
- **U** Search excerpts of forum posts, exact thread not pinned: Balanced only equalises and covers strategic resources,
  not terrain, so a player can still lack farmland; Legendary restricts district placement
  ([one candidate](https://forums.civfanatics.com/threads/starting-position.632268)).
- **V** Northgard: balance is a toggle, limited to equal team modes. Neroxis: asymmetry via `num-teams 0`.
- **V** AoE2 MegaRandom is a named opt-in "unpredictable" type; players ask for it to be kept out of 1v1 pools
  ([thread title](https://forums.ageofempires.com/t/megarandom-should-not-be-in-every-1v1-map-rotation/242011)).
- **U** Per-player handicaps tied to generation: none found.

Praise (forum, [Tooth and Tail](https://steamcommunity.com/app/286000/discussions/0/1520386297679384762/))
- exploring and adapting is the fun; terrain is the only random element; replayability.

Complaints, strongest first (ranking is **I**)
1. Unequal resources: three big golds behind one base and none for the other; missing gold or stone
   ([AoE4 thread](https://forums.ageofempires.com/t/map-generation-balance-issues/177653),
   [Waterlanes](https://forums.ageofempires.com/t/map-generation-bug-waterlanes-spawned-without-safe-starting-gold-in-1v1-quick-match/287090)).
   **V** Patch 17.1 still fixes starting gold failing to spawn and teammates spawning beside enemies
   ([notes](https://www.ageofempires.com/news/age-of-empires-iv-17-1-12388/)).
2. Broken layouts: half the map mountains, bases almost adjacent, blocked areas holding resources (AoE4 thread above;
   [Songs of Conquest](https://steamcommunity.com/app/867210/discussions/0/800065567339875475/)).
3. Neutral objectives nearer to one side (AoE4 thread above).
4. Bad start = lost before it begins; players reroll ("downright mandatory"), Northgard food and forest luck
   ([thread](https://steamcommunity.com/app/466560/discussions/2/3062995463270630845)).
5. Sameness: AoE4 MegaRandom maps "feel relatively similar" though more random; AoE2's differ more because it draws
   from a pool of scripts ([thread](https://forums.ageofempires.com/t/megarandom-map-generation/224242)).
6. Over-correction: redesigned Black Forest fairer but less fun, secrets and tunnels gone; others disagree
   ([thread](https://steamcommunity.com/app/813780/discussions/0/597400462602273352/)).
- **U** No source found on unreadable terrain as a complaint. **I** Worth testing ourselves (passable vs not).

## 4. Avoiding sameness

- **V** Neroxis: a map style holds **weighted pools** of terrain, resource, prop and biome options; each option has
  parameter constraints (map size, team count, spawn count) and only matching ones are drawn (`MapStyle`,
  [MapGenerator](https://raw.githubusercontent.com/FAForever/Neroxis-Map-Generator/develop/generator/src/main/java/com/faforever/neroxis/generator/MapGenerator.java)).
  Prop pools act as weighted "stories": neutral civ, enemy civ, small/large battle wreckage, rock or boulder field,
  weights 0.1-2.
- **V** AoE2 scripts branch inside one map type with percentage chances
  ([RMS random code](https://docs.racket-lang.org/aoe2-rms/random-code.html)).
- **V** VCMI draws a template at random among those fitting size, players, water; a "pack" shares one ticket
  (template format above).
- **V** Civ VI: Random value on each slider, and a Shuffle map type.
- **V** Seeds or keys for sharing: Neroxis name, Settlers 4 key, Anno seed, Northgard seed. **I** Include a generator
  version in the key, because of the AoE4 seed complaint.
- **V** Blind/Unexplored (Neroxis) keeps a shared map unknown even to the host.

### Ideas (all I)
- Two layers of choice: a map **type** (archetype, or "surprise") plus 4-5 sliders: richness, openness (passes),
  water, forest, start fairness (equal / natural / wild).
- "Wild" should still keep floors (stone, coal, iron, gold, farmland reachable): complaints are about floors missing.
- Climate/biome as a separate, purely visual choice.
- Variety from optional weighted features per type (central prize, ruined village, second ford, hidden pocket),
  constrained by size and player count.
- Preview with reroll and "hide preview" toggle; share settings + seed + version as one key.
- Settlers 4 fans need an external tool to brute-force fair keys; showing a per-player report in the lobby avoids it.
