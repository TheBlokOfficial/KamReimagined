# Mission-events patterns P2, P3, P5, P11: usage in TSK and TPR

Source: grep of `*.script` in the install `D:\Gry\KaM Remake Beta r16397\Campaigns\The Shattered Kingdom` (20 missions)
and `...\The Peasants Rebellion` (14 missions); pattern definitions in
`docs/research/kam-remake/campaign-scripts-difficulty.md:11-24`. P4 is excluded (11 missions, see `e6-map.md`).

| Pattern | Missions | Count | Effect if missing |
|---|---|---|---|
| P2 AI ware distribution and storehouse ware blocks (`PlayerWareDistribution`, `HouseWareBlock`) | TSK01, 02, 04, 05, 07, 08, 09, 11, 12, 14, 15, 16, 18, 20 (28 call lines in each); no TPR | 14 | The AI storehouses accept the 11 raw wares they should refuse, and the AI's iron, coal, timber and corn consumers get default instead of maximum distribution. The AI economy runs differently (slower or fed wrongly). |
| P3 random AI hunger (`UnitsRandomHungerSet`, called once at start) | TSK01, 02, 04, 05, 07, 08, 09, 11, 12, 14, 15, 16, 18, 20; TPR01, 03, 04, 05, 06, 07, 09, 10, 12, 14 | 24 | AI units and groups start at full condition instead of a random 50-100 %, so AI troops ask for food later and all start equally fed. |
| P5 fog cover plus reveal (`FogCoverAll`, `FogRevealCircle`) | TPR01 (12 call lines), TPR02 (9), TPR03 (12), TPR05 (5); no TSK | 4 | The start view is not the scripted one: the map is not covered, or the start reveal radii and route circles are missing, so more or less terrain is known at start. |
| P11 AI unit block until tick 18000 (`UnitBlock` P2 Bowman 17 and Lancer 19, unblock at tick 18000) | TSK01 (`TSK01.script:210-211`, `255-256`) | 1 | The AI trains Bowmen and Lancers from the start instead of only after tick 18000 (30 minutes), so the first mission gets a harder early AI army. |

## Single-mission use

- P11 occurs only in TSK01.
- P5 only in TPR (4 of 14); P2 only in TSK (14 of 20); P3 spans both (the 25th file with the call, `TBK04`, is another campaign).

## Notes

- P3 is also present in `difficulty.script` (3 hunger calls in every one of the 34 missions), but that is the group-scaling
  helper (P13), not the start prologue. Counted here are the `UnitsRandomHungerSet()` calls in the main script.
- Not verified: that each call is reached unconditionally at start (the call sits in `OnMissionStart`; checked for TPR05 and TPR14 only).
