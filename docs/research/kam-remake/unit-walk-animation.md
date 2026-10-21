# Unit walk animation: tick-by-tick positioning (Remake vs ours)

Reference: `D:\Projekty\kam_remake_ref\src` (paths `Ref:` relative to it), revision 16413 (`KM_Revision.inc:1`); game data is r16397,
so details added between the two are unverified for the data version. Ours: `src/...` in KaM Reimagined.

## Q1. Steer / WalkTo on diagonal steps

Per-tick movement (both actions): `PositionF += sign * min(distance, remaining)` per axis, `distance = 1/StepsPerTile` (straight)
or `1/StepsPerTileDiag` (diagonal), `AnimStep++` once per moving tick. `StepsPerTile = Round(1/Speed)`, Diag `= Round(1.41/Speed)`,
`Speed = dat.Speed/240`. Wolf S=39: 6 / 9 ticks (`Ref:res/KM_ResUnits.pas:439,602-603`). **Observable.**

| Case | Tick sequence | Position / AnimStep in the "extra" tick | Source |
|---|---|---|---|
| WalkTo, any step (also diagonal) | arrival tick: arrive check, choose next node, `Walk`, `IncVertex`, then falls through and MOVES in the same tick. Step = exactly N ticks (6 straight, 9 diag for wolf) | no extra tick: moves and `AnimStep++` | `Ref:units/actions/KM_UnitActionWalkTo.pas:1179-1325` |
| WalkTo blocked (interaction, vertex not free) | `Exit` before movement | frame and position frozen | `WalkTo.pas:1289-1290,1271-1272` |
| Steer, straight step | same as WalkTo: arrival + new direction + move 1/N in the same tick | moves, `AnimStep++` | `Ref:units/actions/KM_UnitActionSteer.pas:154-179,198-208` |
| Steer, DIAGONAL step | tick A (arrival): picks next tile, `Walk` (reserves), sets Direction, then `Exit(arActContinues)`. Tick A+1: `IncVertex` (if `VertexUsageCompatible`, else wait), moves 1/D. So a diagonal Steer step costs 1 + D ticks (wolf 10) | tick A: position and `AnimStep` unchanged, Direction ALREADY new | `Steer.pas:181-196` (comment: release and retake of the vertex in one Execute leaves no tick where others see it free) |
| Steer, stuck (no neighbour) | `fStuckFor++`, return before `Inc(AnimStep)`; abort after >200 | frozen | `Steer.pas:164-172` |

Facts: no interpolation of movement inside a tick; the frozen tick in Steer is deliberate in Remake (not an artifact of ours).
Vertex is taken in tick A+1 in Remake (`Steer.pas:188-195`), in tick A in ours (`src/sim/src/unit_walk.cpp:130`, `startStep`).
**Internal/low-visibility** (only affects who may enter the vertex one tick earlier).

Ours: `src/sim/src/animal_steer.cpp:130-133` starts the step with `startStep(...)` and returns `!isDiagonal(direction)` as "advance";
`src/sim/src/unit_walk.cpp:73-76` then skips `++step`/`++animStep` for the diagonal. Result in tick A: position = tile (step 0),
animStep unchanged, direction new. This equals Remake's tick A. Human walk (`updateWalk`, `unit_walk.cpp:94-117`) starts and advances
in the same tick, as `WalkTo` (no frozen tick), also equal to Remake.

## Q2. Walk animation pace and frame selection

| Item | Remake | Source |
|---|---|---|
| When `AnimStep` grows | `Inc` once per executed moving tick (WalkTo, Steer, AbandonWalk); not when waiting/stuck/frozen diag tick A | `WalkTo.pas:1323`, `Steer.pas:208`, `AbandonWalk.pas:111` |
| Not speed dependent | one frame per tick regardless of Speed; a faster unit only crosses the tile in fewer ticks, so frames per tile = ticks per tile (wolf 6 straight / 9 diag) | same |
| Frame choice (no interpolation) | `frame = UnitAnim[act,dir].Step[AnimStep mod Count + 1] + 1` (`Step[]` 0-based, id 1-based) | `Ref:res/KM_ResInterpolation.pas:86-97`, `Ref:render/KM_RenderPool.pas:1047` |
| Loop length | `Count` of `TKMAnimLoop` for `[uaWalk, dir]`, read raw from `unit.dat` (`fUnitSprite`, `Stream.Read`); not in code. Take it from our `UnitDatRecord.anim(Walk, dir).count` for wolf (record 30) | `Ref:res/KM_ResUnits.pas:31,278,474-479` |
| Start offset | Steer start: `SetAction(Steer, 0)` sets `AnimStep := 0`. Stay (10 ticks, StayStill) sets `AnimStep := UNIT_STILL_FRAMES[dir]` = (NA 0,N 3,NE 2,E 2,SE 1,S 6,SW 7,W 6,NW 6) | `Ref:units/KM_Units.pas:1826,1778-1780,1806-1813`; `Ref:res/KM_ResUnits.pas:181` |
| Dir change | `AnimStep` is NOT reset on turn: loop index keeps counting | `Steer.pas:179` |

Ours: `src/game/src/unit_sprites.cpp:81-83,160` uses `loop.steps[animStep % count]` with `animStep` from the CURRENT snapshot
(`snapshot.cpp:49`, `unit_sprites.cpp:69`). Frame changes at most once per tick; there is no time-fractional frame in ours (no
`AnimFraction` equivalent). Differences:
1. Steer start: ours keeps `animStep` (still frame of the Stay) at `unit_walk.cpp`/`animal_steer.cpp:45` (`SteerAction{}` without
   `animStep = 0`); Remake resets to 0. Phase only.
2. Position in ours is lerped by `alpha` between previous and current snapshot (`unit_sprites.cpp:57-66`) while the frame jumps once per
   tick at the start of the interval (current frame while position is still at the previous tick). Remake without smoothing does neither.
   Remake WITH smoothing (`GetLerp`) shows the PREVIOUS tick's frame while position is lerped from prev to curr (`Ref:units/KM_UnitVisual.pas:146-152`).
   So ours is one tick ahead in frame vs lerped position (unverified effect size).

## Q3. Drawing between ticks

- Without smoothing (`GFX.InterpolatedRender` False, default: `KM_GameSettings.pas:492-493` `AsBoolean(False)`) `tickLag := 0.0`
  (`Ref:game/KM_Game.pas:1540-1547`); `GetLerp(0)` returns `fCurr` exactly: position, Dir, Action, AnimStep of the last tick,
  `AnimFraction = 0` (`KM_UnitVisual.pas:115-121`). **Observable:** unit jumps by 1/N tile once per tick (tick = 100 ms at 1x,
  `Ref:KM_Main.pas:147`), frame changes only on ticks, in sync with position.
- `fCurr` is captured right after each unit's own `UpdateState` (`Ref:units/KM_UnitsCollection.pas:360-365`; `TKMUnit.UpdateVisualState`
  `KM_Units.pas:2246-2251`), so the drawn state is the post-tick state. **Internal.**
- Smoothing switch: `InterpolatedRender` enables `tickLag = 1 - TimeSince(lastUpdate)/tickInterval` clamped 0..1 (position lerp);
  `InterpolatedAnimations` additionally needs `InterpolatedRender` (`KM_GameSettings.pas:273-275`) and selects sub-sprites from
  `Units.rxa` by `AnimFraction` (`KM_ResInterpolation.pas:86-97`). Researched by a separate agent.

## Q4. Animal Visible flag

`fVisible := True` in the constructor (`Ref:units/KM_Units.pas:1253`). `Visible := False` is set only for units in houses/school/
barracks: `KM_UnitTaskSelfTrain.pas:37`, `KM_HouseBarracks.pas:372,413`, `KM_UnitActionGoInOut.pas:444`; none for animals. Animal
`Paint` doesn't test `fVisible` (`KM_Units.pas:1135-1160`; only the base class and Worker do). So an animal on the map is always
Visible, and `TKMTaskDie.Create` always takes the shortcut (`fPhase := 1; Execute`, `KM_UnitTaskDie.pas:35-39`), then for animals
`SetActionLockedStay(0, uaWalk, False)` with no dying animation (`:81-82`), and `CloseUnit` in the phase 2+ tick. **Observable/Internal.**
Our VanishTask shortcut is consistent.

## Wnioski dla nas

**Rozstrzygnięcie architekta:** tick A dodano po r16397 (`Changelog.txt`, sekcja `r_____`: „Fixed animals blocking
units when walking back and forth diagonally”), więc w wersji wzorcowej go nie ma. Decyzja użytkownika: zwierzę wchodzi
na przekątną bez pauzy; pauza zostaje tylko przy zawróceniu po tej samej przekątnej (ten przypadek blokował innych).

**Objaw 1 (zamarcie na starcie kroku po przekątnej).** Przyczyna u nas: `src/sim/src/animal_steer.cpp:130-133` + `src/sim/src/unit_walk.cpp:73-76`
(tick rezerwacji przekątnej bez `++step` i `++animStep`). **Remake robi dokładnie to samo** (`KM_UnitActionSteer.pas:181-185`: `Exit` po
`Walk`, kierunek już nowy, `AnimStep` nie rośnie). Zatem to NIE jest błąd względem Remake'a (ref r16413), tylko ewentualny kandydat na
odstępstwo (D3), jeśli ma zniknąć. Człowiek (`WalkTo`) nie ma tego ticku i u nas też nie. Zastrzeżenie: czy ten tick istnieje już w
r16397 (dane gry) - niezweryfikowane (komentarz w kodzie wygląda na późniejszą poprawkę). Wierna alternatywa, gdyby go usunąć: wejście
na przekątną w tym samym ticku, ale wtedy zajęcie wierzchołka i możliwość zakleszczenia pary zwierząt (to opisuje komentarz Remake'a).
Drobna różnica wewnętrzna: Remake zajmuje wierzchołek w ticku A+1, my w A.

**Objaw 2 (wilk "sunie").** W Remake'u jest ta sama reguła: 1 klatka na tick, `AnimStep mod Count`, 6 ticków na kafel prosto (S=39), więc
klatek na kafel jest tyle, ile ticków; dopasowanie stopy do ziemi wynika z danych (`Count` pętli `uaWalk` wilka z `unit.dat`, nie
sprawdzone). Nie znaleziono w Remake'u żadnego sposobu, by klatka zmieniała się częściej niż raz na tick; u nas też nie (klatka z
`animStep` bieżącego snapshotu). Prawdopodobne przyczyny wrażenia: (a) nasza interpolacja pozycji `alpha` (`unit_sprites.cpp:57-66`)
przy klatce skokowej: Remake domyślnie rysuje oba skokowo, a z wygładzaniem pokazuje klatkę poprzedniego ticku (`UnitVisual.pas:146-152`),
my bieżącą (o tick wcześniej niż pozycja); (b) brak `animStep := 0` przy starcie Steera; (c) stały tick A bez ruchu na przekątnych.
Do sprawdzenia czytnikiem: `Count` pętli chodu wilka (rekord 30) i czy klatki na kafel (6 prosto / 9 skos) są zgodne z długością pętli.
Wierne Remake'owi: bez interpolacji pozycji (skok co tick) albo interpolacja pozycji z klatką poprzedniego ticku.
