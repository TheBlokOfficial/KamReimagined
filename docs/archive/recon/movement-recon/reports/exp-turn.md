# Eksperyment: ruch członków przy obrocie w miejscu (R0–R4)

Kod: worktree `exp-walk/` (bez commitu), `KR_EXP_TURN=order=<dist|far|row|rowfar>,gap=<ticki>,flank=<1|2>`
(`world.cpp`). Działa tylko w `orderGroupFormation` przy obrocie 90–270° (`expPlanTurn`, `group_order.cpp`).
Sloty i przydział się nie zmieniają. Zmienia się tylko tick wyjścia (`takeMemberOrder` czeka) i trasa (punkty
pośrednie). Kontrola bez flag = `baseline.csv`. Zbiór: 32 przebiegi (B-*-turn90/135/180-formation, H1/H3/H2/H6).
CSV: `results/exp-turn/<wariant>.csv`. Zero `NONDETERMINISTIC`; powtórka R4 identyczna (`cmp`).

- **R1** `dist`: najbliżsi pierwsi, opóźnienie gap·(d−dmin), d = Czebyszew do slotu. `row`: rzędami od rzędu dowódcy.
- **R2** `far`, `rowfar`: kolejność odwrotna.
- **R3** dotyczy tylko członków przechodzących z tyłu (y>0 w starym układzie) na przód (y<0); stronę wybiera znak kolumny.
  `flank=1`: kafel za krawędzią szyku na linii dowódcy. `flank=2`: wyjście bokiem z rzędu, wzdłuż krawędzi, wejście bokiem.

Kolumny: śr. `formedTick` (razem / 90 / 135 / 180), ovh = śr. `sumOverhead`, P/E/S, stall = Σ`stalledTicks` (tys.),
LD = Σ`leaderDisplaced` (przebiegi). Timeoutów 0 we wszystkich.

| wariant | formed | 90° | 135° | 180° | ovh | P/E/S | stall | LD |
|---|---|---|---|---|---|---|---|---|
| R0 | 111,6 | 78,6 | 94,1 | 144,0 | 1,115 | 150/44/304 | 11,8 | 20 (16) |
| R0+W2 | 99,3 | 66,9 | 91,8 | 125,0 | 1,094 | 0/208/323 | 11,6 | 22 (16) |
| W2+W1b | 102,6 | 66,9 | 92,6 | 132,0 | 1,084 | 0/188/339 | 11,7 | 7 (6) |
| R1 dist g4 | 115,7 | 94,9 | 94,1 | 143,0 | 1,170 | 265/64/255 | 11,7 | 17 (9) |
| R1 row g4 | 106,8 | 81,7 | 83,2 | 138,0 | 1,028 | 140/40/116 | 7,5 | 0 |
| R1 row g7 | 95,8 | 65,3 | 81,7 | 124,5 | 0,991 | 68/8/93 | 5,4 | 0 |
| R1 row g10 | 107,2 | 72,4 | 80,1 | 147,0 | 1,008 | 115/24/55 | 4,6 | 0 |
| R2 far g4 | 109,4 | 94,1 | 80,9 | 137,5 | 1,092 | 192/56/256 | 12,7 | 21 (15) |
| R2 rowfar g4 | 150,7 | 143,1 | 121,3 | 174,5 | 1,380 | 494/118/400 | 18,5 | 26 (21) |
| R3 flank1 | 160,8 | 133,0 | 154,8 | 182,5 | 1,436 | 323/218/434 | 21,0 | 4 (3) |
| R3 flank2 | 164,5 | 140,0 | 165,7 | 179,5 | 1,516 | 376/150/446 | 19,6 | 3 (3) |
| **R4 row g4+W2(+W1b)** | **86,2** | **59,9** | **80,9** | **106,5** | 0,988 | 0/76/117 | 7,0 | **0** |
| R4 row g10+W2(+W1b) | 94,3 | 72,3 | 80,1 | 117,5 | 0,979 | 0/58/60 | 4,1 | 0 |

Gap 0 = R0. Na tym zbiorze W1b niczego nie zmienia (W2 = W2+W1b). row g10+flank2: 194,9; dist g10: 135,0.

Wg rozmiaru (śr. `formedTick`, n=1…60): R0 7/37/56/61/77/152/84/114/80/182/310;
row g4 7/42/56/65/75/126/70/117/98/215/233; R4 g4 7/42/54/56/77/126/70/93/77/135/168.
H2 (W=1, kolumna 20) wszędzie 287, bo kolumna i tak musi minąć dowódcę.

## Skutki uboczne (pełna macierz 1187)

Poza 32 przebiegami docelowymi każdy wariant ma wiersze identyczne z referencją (R1–R3 z R0, R4 z W2 lub W2+W1b),
więc różnica dotyczy 28 wierszy. TO 0, `fail` 1 (wcześniejszy `H-n20r5-goalonrock`), `leaderKept` i
`leaderFinalOnSlot` bez zmian. Σ LD w pełnej macierzy: R4+W1b 72, W2+W1b 79, R0 315.

## Werdykt

- **Kandydat: R4 = `row` gap 4 + W2 + W1b.** Wszystkie kąty: formed −23% (111,6 → 86,2), przy 180°: 144 → 106,5.
  Pchnięcia 150 → 0, zablokowane ticki −41%, narzut 1,115 → 0,988. Dowódca nie przesunął się ani razu (LD 20 → 0).
- Sam `row` pomaga (g7: −14%, LD 0), ale wynik skacze z gapem (g4/g7/g10): to rezonans z krokiem 10 ticków
  i sprawdzaniem co 7. Koszt: n=4–10 +2…5 ticków opóźnienia.
- Odrzucone: `dist`/`far` (mieszają rzędy), `rowfar` (tylny rząd przechodzi przez stojących, +35%),
  flank R3 (+45–50%, objazd przecina drugi rząd i A* nie widzi jednostek).

**Observable:** rzędy ruszają kolejno od przodu co 4 ticki (mniej niż jeden krok) i nikt nikogo nie pcha.
Końcowy szyk i przydział zostają. Remake rusza wszystkich naraz (logic.md §3), więc to propozycja do `deviations.md`.
**Internal:** tick wyjścia na jednostkę i bramka w `takeMemberOrder`, to nowy stan symulacji (wchodzi do zapisu i hasha).
