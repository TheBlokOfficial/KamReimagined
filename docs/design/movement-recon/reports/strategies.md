# Strategie ruchu oddziałów: porównanie z baseline

Pliki: `strategies.csv` (kolumna `strategy`, 1951 przebiegów), `rules-<nazwa>/baseline.csv`, narzędzia `harness/compare.py`, `strat_report.py`, `md_tables.py`; nowe flagi harnessu `--strategies`, `--exact-max`. Seed i macierz bez zmian (baseline.csv bajt w bajt ten sam).

Metryki: done = `formedTick` (wszyscy na slotach z kierunkiem; gdy brak, `orderDoneTick`), zmiana % względem tego samego `id` w baseline; „najgorszy” = największy wzrost. pchn. = pushes+exchanges+sideSteps. **Żaden wariant nie złamał reguły dowódcy**: 0 `leader;` i `leaderKept`=1 w 1951 przebiegach strategii i w wariantach danych (jedyna porażka to baseline `H-n20r5-goalonrock`, rozkaz na skałę). 0 timeoutów i innych porażek w strategiach.

## 1. Dane (`--movement`)

| wariant | zakres | n | done med (tick) | done % med/najgorszy | sumOv % | pchn. % | l/g |
|---|---|---|---|---|---|---|---|
| orderDoneEvery 3 | A+B+C | 1069 | 201→192 | -1/+61 | 0/+19 | 0/+114 | 318/40 |
| orderDoneEvery 3 | B (obroty) | 72 | 56→54 | -6/+1 | 0/0 | 0/+33 | 50/0 |
| orderDoneEvery 3 | D+E+H | 118 | 595→581 | -1/+36 | 0/+9 | 0/+100 | 25/13 |
| exactAssignmentMax 64 | n≥26, A+B+C | 282 | 252→248 | 0/+150 | 0/+34 | 0/+138 | 59/46 |
| greedySwapPasses 16 | n≥26, A+B+C | 282 | 252→252 | 0/+178 | 0/+59 | 0/+121 | 40/30 |
| pushbackPerMember 500 | wszystko | 1187 | bez zmian | 0/0 | 0/0 | 0/0 | 0/0 |

- **exact 200**: parser przyjmuje 0..64, więc 200 wymusiłem flagą `--exact-max`; wynik identyczny z 64 (maks. n = 60). Różni się 130 wierszy, wszystkie n≥30.
- **exact 64, greedy 16**: bez kierunku (mediana 0, rozrzut -62..+150%), zmieniają tylko przydział slotów; D/E bez zmian. Werdykt: szum.
- **pushback ×2**: zero zmian; budżet nie jest wyczerpany (maks. `pushbackCount` 184 przy limicie 200). Werdykt: bez efektu.
- **orderDoneEvery 3**: skraca opóźnienie obrotu i korekt (obroty B do -57%); 40 przypadków gorszych. Werdykt: lepiej, drobno.

## 2. Obrót wokół środka szyku (`centre-turn`: OrderGroupWalk na kafel nakładający nowy szyk na stary ślad, dowódca idzie sam)

| grupa | n | done med (tick) | done % med/najgorszy | sumOv % | pchn. % | l/g |
|---|---|---|---|---|---|---|
| B 45° | 8 | 42→42 | -21/+100 | 0/+37 | 0/+100 | 5/2 |
| B 90° | 8 | 56→32 | -54/-14 | -11/+190 | +17/+300 | 8/0 |
| B 135° | 8 | 88→49 | -33/0 | -1/+17 | -67/+100 | 7/0 |
| B 180° | 8 | 136→42 | -59/-40 | -25/+85 | -46/+300 | 8/0 |
| H (180°, 5 przyp.) | 5 | 98→133 | -29/+36 | +128/+284 | 0/+89 | 4/1 |

Werdykt: **lepiej** dla ≥90° (B 180°: n60 406→175, n20 168→35); 45° neutralnie; H mieszanie (n30r10: 98→133, dowódca idzie na tył szyku). Koszt: dowódca dochodzi później (+11..+171 tick).

## 3. Dwie fazy dla przestawień z obrotem (C: 96 przyp./kierunek; A: przód→tył z obrotem ≥90°, dist ≤15)

| wariant | grupa | n | done med (tick) | done % med/najgorszy | sumOv % | pchn. % | l/g |
|---|---|---|---|---|---|---|---|
| (a) obrót wokół środka, potem marsz | A d5 S | 8 | 130→70 | -45/-7 | -22/+7 | -54/0 | 8/0 |
| (a) środek | A d5/d15 inne | 64 | 196→164 | -8/+109 | +3/+75 | -79/+100 | 40/17 |
| (a) środek | C back | 96 | 147→133 | 0/+125 | +2/+107 | -59/+200 | 45/33 |
| (a) środek | C fwd+side | 192 | 189→175 | 0/+100 | +2/+71 | -75/+500 | 85/76 |
| (a') obrót wokół dowódcy (Formation), potem marsz | A d5 S | 8 | 130→190 | +7/+105 | +148/+465 | -40/+169 | 3/4 |
| (a') dowódca | C back | 96 | 147→192 | +18/+500 | +42/+2434 | -28/+650 | 13/70 |
| (b) marsz ze starym kierunkiem, obrót wokół środka | A d5 S | 8 | 130→80 | -40/-20 | -16/-2 | -66/0 | 8/0 |
| (b) środek | C fwd | 96 | 196→172 | -8/+44 | 0/+30 | -80/+500 | 58/27 |
| (b) środek | C back+side | 192 | 161→175 | +9/+225 | +5/+137 | -24/+800 | 50/117 |

Werdykt: **(a) lepiej** dla cofnięcia z obrotem (A d5 S: 8/8, n60 616→217; d15 S: 242→168, -26%); dla C mieszanie. **Obrót wokół dowódcy w dowolnej fazie jest gorszy od baseline** (np. (b) marsz, potem Formation: C back done +52%, sumOv +58% med). (b) środek tylko dla C fwd (196→172) i A d5 S. (c) bezpośredni = baseline.

## 4. Wąskie gardła (D wallgap/corridor, H8; mapa 256 wierszy dla kolumny n=60; `direct` = baseline, zgodny co do ticka)

Po przejściu dowódcy szerokość wraca (nowe pole `leaderYMax`).

| wariant | szczelina, n | n | done med (tick) | done % med/najgorszy | sumOv % | pchn. % | l/g |
|---|---|---|---|---|---|---|---|
| waypoint przed wejściem, szyk szeroki | 1, n<36 / n≥36 | 21 | 616→623 / 1064→1092 | +1/+11 / -5/+8 | 0 | -2/+14 | 7/6 |
| zwężenie w miejscu, potem marsz, po przejściu poszerzenie | 1, n<36 | 13 | 616→632 | +5/+23 | +26/+54 | -83/-60 | 0/9 |
| to samo | 2-3 | 17 | 595→749 | +24/+79 | +19/+61 | +134/+700 | 2/15 |
| zwężenie bez czekania na ustawienie (marsz po 1 ticku), szer. 1 | 1, n<36 / n≥36 | 21 | 616→546 / 1064→1012 | -5/+12 / -8/+22 | +1/+5 | -37/-13 / -23/0 | 15/4 |
| bez czekania, szer. 3 | 1, n<36 | 7 | 721→686 | -8/+2 | -3/0 | -34/-4 | 5/0 |
| bez czekania, szer. 2 | 2-3 | 13 | 595→581 | +1/+6 | +1/+3 | -7/+300 | 4/4 |

Werdykt: **zwężanie z czekaniem na ustawienie = gorzej** (kolumna 60 ustawia się ~570 tick; pchnięcia -60..-85% dla szczeliny 1, ale done +5..+29%, n≥36 +14%; szczeliny 2-3 gorzej też w pchnięciach). **Zwężenie bez czekania = mieszane/lekko lepiej**: -5..-8% mediany, do -25% (n60 wallgap1: 1407→1050), ale corridor1 n60r8 +22%. Waypoint sam nic nie daje. Brak wariantu odpornie lepszego od baseline.

## Najsilniejsze poprawki

1. Obrót wokół środka + marsz przy cofnięciu z obrotem 180° (A d5 S): done -45% mediany (n60 616→217), sumOv -22%.
2. Obrót w miejscu 90..180° wokół środka (B): 180° 136→42 tick, 8/8 lepiej, sumOv ~1,0.
3. orderDoneEvery 3: 318 lepszych vs 40 gorszych na 1069 przebiegów A+B+C, obroty do -57%.
4. Zwężenie bez czekania na szczelinie 1 (n≥36): do -25% done i -23..-37% pchnięć, mieszane.
