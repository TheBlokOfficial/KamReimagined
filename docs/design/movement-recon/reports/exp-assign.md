# Eksperyment: przydział do slotów i cele oddziału

Worktree `exp-assign` (detached, bez commitów), patch: [`exp-assign.diff`](../patches/exp-assign.diff). Wariant:
`KR_EXP_ASSIGN=<tokeny+>` czytany w `World::World`; bez zmiennej wynik = `baseline.csv` (sprawdzone bajt w bajt).
CSV: `results/exp-assign/<wariant>.csv`. Każdy wariant: pełna macierz 1187 przebiegów, dwa przebiegi identyczne
(determinizm). Dowódca zawsze `members[0]` na slocie 0; jedyny błąd `leader;` to H-n20r5-goalonrock, jak w baseline.

Kolumny: done = Σ`orderDoneTick` (timeout → `endTick`), Ov = średni `sumOverhead`/`maxOverhead`, p+e+s =
pushes+exchanges+sideSteps, stall = Σ`stalledTicks`, lD = Σ`leaderDisplaced`, sh = Σ`sharedTargets`, +/− = przebiegi
z krótszym/dłuższym done.

## P1. Koszt przydziału = droga po siatce przechodniości

`group_order.cpp:World::expAssign` + `routeField`: jeden Dijkstra (100/141, `canStepDiagonal`, kopiec z remisem po
indeksie kafla) na slot w prostokącie członków i slotów +24 kafle, stop po ustaleniu wszystkich członków; brak drogi
→ oktyl + 10⁶. Pole liczone tylko, gdy w prostokącie jest kafel nieprzechodni (na otwartym droga = oktyl). Tokeny:
`route` (koszt d²/100 jak dziś), `route+linear` (koszt d), `linear` (oktyl d, kontrola).

| Wariant | Rodzina | done | Ov sum/max | p+e+s | stall | lD | fail | +/− |
|---|---|---|---|---|---|---|---|---|
| route | D (99) | 64260→63406 (−1,3%) | 1,172→1,162 / 1,34→1,32 | 10629→10741 | 299402→295100 | 52→50 | 0→1 | 36/17 |
| route | H (16) | 8526→8400 (−1,5%) | 1,248→1,241 | 1585→1531 | 47484→43346 | 9→14 | 1→1 | 3/3 |
| route | A, B, C | bez zmian (otwarty teren) | | | | | | 0/0 |
| route+linear | wszystko | 318864→344022 (+7,9%) | 1,085→1,173 / 1,44→2,13 | 27831→42382 | 724834→931628 | 315→376 | 1→2 | 97/377 |
| linear | B / C | +50,2% / +21,0% | | | | | | |

Zyski: rock3 (770→539), wallend, mountain15; straty: korytarze i przesmyki (D-n60r8-corridor1 1141→1519),
nowy `offslot` w D-n60r8-mountainfar. CPU (najgorszy rozkaz 60 członków): 121 µs → 32 ms (61 ms bez pomijania
otwartego terenu); macierz 2,5 s → 3,2 s.

**Werdykt:** odrzucić w tej postaci. Zysk netto −0,4% przy wyniku mieszanym, koszt ×250. Koszt liniowy wyraźnie
gorszy od kwadratu (gubi brak przecięć). **Observable** (inny żołnierz na danym slocie przy przeszkodzie).

## P2. Osobny wolny kafel dla każdego slotu nieosiągalnego

`World::expAssign` (token `inexact`): przed przydziałem każdy slot poza mapą, nieprzechodni lub w innym obszarze
WalkConnect dowódcy dostaje, w kolejności slotów, pierwszy kafel spirali `findPlace` (głębokość 256): przechodni,
w obszarze dowódcy, nie zajęty przez obcego, nie slot dokładny i nie zarezerwowany wcześniej. Rezerwacja w
`Group::expTargets`; przydział liczy koszt do tych kafli; `World::orderMember` daje je jako `orderTile` (`exact`
zostaje `false`, więc `closestTile` w `takeMemberOrder` bierze właśnie ten kafel, gdy wolny).

| Wariant | Zakres | done | Ov sum/max | p+e+s | stall | lD | sh | maxExtra | +/− |
|---|---|---|---|---|---|---|---|---|---|
| inexact | D lakefar/mountainfar/slotsblocked/cliffslots (24) | 17458→14735 (−15,6%) | 1,351→1,272 / 1,59→1,43 | 4209→2223 | 77450→39267 | 42→25 | 159→0 | 20,1→15,3 | 17/0 |
| inexact | H7 (2) | 2044→1736 (−15,1%) | 2,021→1,905 / 2,52→2,24 | 491→283 | 8506→4736 | 2→0 | 40→0 | 46,2→40,1 | 2/0 |
| inexact | wszystko | 318864→315812 (−1,0%) | 1,085→1,083 | 27831→25625 | 724834→682680 | 315→296 | 213→0 | | 20/0 |
| route+inexact | te same 24 | 17458→13419 (−23,1%) | 1,351→1,248 / 1,59→1,38 | 4209→1667 | 77450→35172 | 42→18 | 159→0 | 20,1→12,8 | 20/0 |
| route+inexact | wszystko | −1,5% | | 27831→25208 | | 315→291 | 213→0 | | 55/17 |

Przykłady: D-n60r8-slotsblocked 1036→602, lakefar 1589→1211, mountainfar 1568→1113. Fail bez zmian.
CPU: najgorszy rozkaz 180 µs.

**Werdykt:** przyjąć. Brak regresji, stos na brzegu znika (sharedTargets 213→0), koszt pomijalny.
**Observable** (inne końcowe kafle przy brzegu), ale usuwa błąd S3. Wpis do `deviations.md` lub ustalenie, czy
Remake też rozdziela cele.

## P3. Obrót o 180°

- `rows` (`World::expAssign`): przy obrocie o 4 kroki kara 10¹² za parę z różnymi rzędami (stary rząd k → nowy
  rząd k, lustrzanie), dowódca stoi w miejscu.
- `pivot` (`World::orderGroupFormation`): stojący oddział obracany o 180° przez `orderGroupFormation` dostaje
  `orderTile` przesunięty o (W−1−2·⌊W/2⌋, rzędy−1) w starym układzie, więc nowy szyk zajmuje te same kafle.
  Członkowie prawie stoją, przez szyk przechodzi tylko dowódca na nowy środek przodu. Marsz z obrotem (C, B-*-walk)
  bez zmian, bo cel klika gracz.

| Wariant | Zakres | done | Ov sum/max | p+e+s | stall | lD | +/− |
|---|---|---|---|---|---|---|---|
| rows | B180 (18) | 2506→3542 (+41,3%) | 1,246→1,565 / 2,42→5,38 | 408→1304 | 8454→27976 | 16→16 | 4/10 |
| rows | C180 (81) | 18130→24010 (+32,4%) | 1,176→1,405 / 2,04→3,18 | 2135→6397 | 44175→133241 | 74→82 | 7/61 |
| pivot | B180 (18) | 2506→1722 (−31,3%) | 1,246→1,176 / 2,42→1,89 | 408→247 | 8454→4719 | 16→8 | 8/0 |
| pivot | C (405) | bez zmian | | | | | 0/0 |
| pivot | H (16) | 8526→8400 (−1,5%) | 1,248→1,671 | 1585→1574 | 47484→46434 | 9→3 | 4/1 |

Przykłady pivot: B-n20r5-turn180-formation 168→35, B-n36r6 217→63, B-n60r8 406→175; jedyna regresja
H-n30r10-turn180 98→133 (szeroki szyk, 3 rzędy: dowódca idzie przez zwartą ścianę). P1 na B i C nic nie zmienia.
CPU: najgorszy rozkaz 505 µs.

**Werdykt:** `rows` odrzucić: rzędy przechodzą przez siebie. `pivot` daje duży zysk tylko dla obrotu w miejscu,
ale zmienia miejsce, w którym stoi oddział po obrocie. To **Observable** odstępstwo (S5: oryginał obraca wokół
dowódcy), więc decyzja użytkownika przez `deviations.md`.

## Podsumowanie

P2: przyjąć. P3 pivot: propozycja do `deviations.md`. P1 (oba koszty) i P3 rows: odrzucić. Wszystkie są Observable.
