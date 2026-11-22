# Eksperyment: interakcje członków przy formowaniu (W1–W4)

Kod: odłączony worktree `exp-walk/` (bez commitu), przełącznik `KR_EXP_WALK=<flagi,…>` czytany raz w `World::World`
(`world.cpp`). Harness: kopia w `exp-walk-harness/` + opcja `--settle N` (ticki po końcu rozkazu, domyślnie 60).
Kontrola z tego builda bez flag = `baseline.csv` co do bajtu (1187/1187). Zero `NONDETERMINISTIC` we wszystkich
wariantach. CSV: `results/exp-walk/<wariant>.csv`, klatki zakleszczeń: `results/exp-walk/frames/`.

Kolumny: **done** = średni `orderDoneTick` (przebiegi bez timeoutu w obu), w nawiasie lepiej/gorzej o >7 ticków
względem baseline; **LD** = Σ`leaderDisplaced` (przebiegi z >0); **lt** = śr. `leaderTicksToSlot`; **P/E/S** =
pchnięcia/wymiany/odsunięcia; **stall** = Σ`stalledTicks` (tys.); **korekty** = Σ`pushbackCount`; **dziury** =
Σ`exactOffSlotEnd` (przebiegi); **TO** = timeouty.

## W1, W2: dowódca i stojący na slocie

Zmiany (`unit_interaction.cpp`): `tryPush` + waga `pushable` w `getOutOfTheWay` pytają `World::expShielded`
(stojący na własnym `exact` slocie w czasie `WalkTo`); `World::expSwapStanding`: członek tego samego oddziału
idący przez stojącego na slocie zamienia się z nim (stojący dostaje chód 2 kroki tam i z powrotem z
`kDoExchange`, bez korekty grupy; nie gdy cel idącego to ten kafel albo idący jest odpychany).

| wariant | done | LD | lt | P/E/S | stall | korekty | dziury | TO |
|---|---|---|---|---|---|---|---|---|
| baseline | 268,6 | 315 (216) | 202,4 | 8486/4962/14383 | 725 | 6042 | 0 | 0 |
| W1 `noPushLeader` | 264,8 (23/41) | 0 | 202,4 | 8107/5218/14882 | 957 | 5715 | 87 (72) | **73** |
| W1b `noPushLeader,leaderSwapLate` | 269,3 (40/65) | 102 (89) | 202,4 | 8421/5424/14844 | 738 | 5947 | 8 (1) | 0 |
| W2 `swapStanding` | 255,5 (292/52) | 326 (170) | 202,0 | 1763/11338/15169 | 738 | 758 | 0 | 0 |
| W2+W1 | 255,5 | 0 | 202,0 | – | – | – | 78 (51) | **51** |
| **W2+W1b** | **257,0 (269/82)** | **79 (63)** | 202,0 | 1779/11122/15507 | 743 | 766 | 0 | 0 |
| W2b `noPushSlot` | 224,2* (29/158) | 0 | 198,7 | 76/18206/18493 | 3707 | 0 | 1059 (326) | **327** |

\* tylko 860 przebiegów bez timeoutu. W2b: 88× `leader` (dowódca nie dochodzi).

- **W1 (zakaz pchania dowódcy): odrzucony, zakleszczenie.** `frames/noPushLeader-A-n16r4-d5-E-face.txt`: członek
  ze slotem tuż za dowódcą stoi przed nim (`UUo@w`) do 3000. Objazd przez sąsiadów kosztuje tyle samo (+15 za
  stojącego), remis wybiera trasę przez dowódcę, wymiana wymaga idącego przeciwnika.
- **W1b**: dowódca nieprzepychalny, ale po 20 tickach czekania członek tego oddziału robi z nim zamianę (dowódca
  krok w bok i od razu z powrotem; to liczy się w LD). Do tego członek `!exact`, którego `closestTile` wypadł na
  kafel dowódcy, kończy chód w miejscu. Bez tej łatki 2 timeouty (`frames/leaderSwapLate-v1-H-n30r10-lakeslots-y69.txt`).
  LD 315 → 102, czas bez zmian. Zostaje 1 dziura (`D-n60r8-mountainfar`, budżet bliski limitu).
- **W2 (zamiana zamiast pchnięcia): najlepszy.** Rozkaz o 13 ticków (5%) szybciej, pchnięcia −79%, korekty −87%,
  bez timeoutów. Sam częściej rusza dowódcę (chwilowe zamiany), więc tylko razem z W1b: LD 315 → 79, done −11,6.
- **W2b (stojący nietykalni dla swoich): odrzucony.** `frames/noPushSlot-A-n9r3-d5-S-face.txt`: dowódca stoi przed
  blokiem 8 stojących i nie dochodzi na slot 0.
- **Observable.** Dowódca nie daje się zepchnąć, a członkowie mijają się na miejscu zamiast się rozpychać. Remake
  pcha stojących (logic.md S1, S11), więc to propozycja odstępstwa dla użytkownika.

## W3: wspólne tempo marszu

Nie dotyczy (decyzja koordynatora). Wszystkie jednostki poza konnicą mają tę samą prędkość, a oddział to jeden typ.
Nie zaimplementowano.

## W4: budżet korekt i pilnowanie szyku

Zmiany (`group_order.cpp`): `checkOrderDone` z `unlimited` nie kończy na limicie. Po wyczerpaniu `Round(2,5·n^1,07)`
każdy członek dostaje k-tą dodatkową korektę najwcześniej 7·k ticków po poprzedniej (`World::expBackoffAllows`,
licznik na slot puli, zerowany w `issueGroupWalk`). `World::expKeepFormation` (`keep`): przy `order == None`, gdy
wszyscy są bezczynni, co 7 ticków odsyła poza slotem (`exact`) z tym samym backoffem i obraca stojących na slocie.

W matrycy z dostarczonym budżetem wszystkie warianty są identyczne z baseline. Szczyt zużycia to 0,92 limitu
(`D-n60r8-mountainfar` 184/200), dziur `exact` nie ma. Test obciążeniowy: `movement.json` z
`pushbackPerMember100: 50` (limit 5× mniejszy), `--settle 300`.

| wariant (budżet ×0,2) | done | dziury | `leader` | inne fail | TO | µs/tick |
|---|---|---|---|---|---|---|
| `tight` (skończony) | 263,5 | 495 (50) | 13 | – | 0 | 7,0 |
| `tight` + `unlimited` | 268,6 (1/47) | 0 | 1 | – | 0 | 7,1 |
| `tight` + `keep` | 263,5 | 23 (6) | 1 | facing 16 | 0 | 7,4 |
| `tight` + `unlimited,keep` | 268,6 | 0 | 1 | – | 0 | 7,4 |

(`leader` 1 = przypadek z baseline `H-n20r5-goalonrock`.) CPU: cała macierz trwa 2,3–2,7 s, a szum wynosi ±10%.
Różnicy kosztu nie widać, bo korekty to rzadkie A*.

- **Werdykt:** z dostarczonym budżetem nic nie zmienia. Przy wyczerpaniu `unlimited` usuwa wszystkie dziury
  i 12 porażek dowódcy bez zakleszczeń, kosztem kilku ticków. To siatka bezpieczeństwa o niskim priorytecie.
  `keep` łata dziury po rozkazie, ale wymaga dopracowania (16× zły kierunek na końcu).
- **Observable** tylko w zatorze: szyk się domyka, zamiast zostawić dziury (Remake ma skończony limit, S4).

## Wniosek

Kandydat: W2 + W1b. W1 i W2b w czystej postaci zakleszczają. Rola dowódcy nie zmienia się w żadnym wariancie
(`leaderKept` 1187/1187). Dowódca nie dochodzi na slot 0 tylko w W2b (88×) i w przebiegach W1 z timeoutem. `lt` się
nie zmienia, bo zmiany dotyczą interakcji po dojściu.
