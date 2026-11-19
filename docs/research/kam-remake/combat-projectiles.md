# Pociski: lot, celność, trafienie

Źródło: kopia referencyjna `D:\Projekty\kam_remake_ref` (checkout `c24539f`, wzorzec zachowania: wydanie r16397). Zakres: od
chwili wystrzału do skutku pocisku (strzelec → `AimTarget*` → lot → trafienie). Wybór celu przez wojownika i fazy akcji
walki (animacja, opóźnienie celowania) to osobne wycinki; tu tylko to, co wpływa na pocisk. Atak domu przez jednostkę:
[combat-house-attack.md](combat-house-attack.md).

Skróty ścieżek (wszystkie w repo Remake'a, `src/`): `PR` = `KM_Projectiles.pas`, `W` = `units/KM_UnitWarrior.pas`,
`AF` = `units/actions/KM_UnitActionFight.pas`, `U` = `units/KM_Units.pas`, `T` = `terrain/KM_Terrain.pas`,
`D` = `common/KM_Defaults.pas`, `RU` = `res/KM_ResUnits.pas`, `CU` = `utils/KM_CommonUtils.pas`,
`PT` = `common/KM_Points.pas`, `TR` = `units/tasks/KM_UnitTaskThrowRock.pas`, `G` = `game/KM_Game.pas`.
Plik `PR` ma 489 linii, nie 405 jak w briefie (numery linii poniżej dotyczą kopii).

## Zmiany po r16397 (sekcja `KaM Remake Beta r_____`, `Changelog.txt:17-21`)

Trzy wpisy (teren po pędzlach ze skryptu, replaye bez AI, zwierzęta blokujące jednostki na przekątnej) nie dotykają
`KM_Projectiles.pas` ani logiki trafienia. Jedyny pośredni wpływ: „animals blocking units when walking back and forth
diagonally” zmienia ruch jednostek (pozycje celów), nie formuły pocisku. Żadne ustalenie poniżej nie jest oznaczone jako
zmienione po r16397. **Niezweryfikowane:** brak diffa `c24539f` ↔ r16397 dla plików z tego raportu, opieram się wyłącznie
na changelogu.

## 1. Typy pocisków

Kolejność `TKMProjectileType = (ptArrow, ptBolt, ptSlingRock, ptTowerRock)` (`common/KM_CommonGameTypes.pas:6`).

| Typ | Strzelec | Obrażenia z | Prędkość bazowa | Łuk (baza, losowy) | Rozrzut | Rozrzut dom | Mnożnik rozrzutu od ruchu celu | Źródło |
|---|---|---|---|---|---|---|---|---|
| `ptArrow` | Łucznik (`utBowman`) | `Attack` Bowmana | 0,75 | 1,6 / 0,5 | 0,26 | 0,6 | 2 | `PR:70-75`, `W:871-881` |
| `ptBolt` | Kusznik (`utCrossbowman`) | `Attack` Crossbowmana | 0,75 | 1,4 / 0,4 | 0,29 | 0,6 | 2 | `PR:70-75` |
| `ptSlingRock` | Procarz (`utRogue`) | `Attack` Rogue | 0,6 | 2,5 / 1,0 | 0,26 | 0,6 | 2 | `PR:70-75` |
| `ptTowerRock` | Rekrut w wieży strażniczej | natychmiastowa śmierć | 0,8 | 1,2 / 0,2 | 0,2 | 0 | 3 | `PR:70-75`, `TR:91` |

- **Observable.** Pocisk jest tego typu, co strzelec (łucznik → strzała, kusznik → bełt, procarz → kamień). Rodzaj
  pocisku, a nie typ strzelca, wybiera statystykę ataku i obrażenia (`PR:316-318`).
- **Observable.** Dźwięk strzału: łuk `sfxBowShoot`, kusza `sfxCrossbowShoot`, kamień z wieży `sfxRockThrow`, kamień
  procarza brak (dźwięk `sfxSlingerShoot` gra zadanie ataku domu, `TA:171`). Dźwięk uderzenia `sfxArrowHit` dla
  strzały/bełtu/kamienia procarza, `H_TICKS = 6` ticków przed trafieniem, tylko gdy pole lądowania jest w pełni odkryte
  (`PR:68-69, 283, 298-300`).
- **Observable.** Wartości `Attack` i obrona z `unit.dat` (plik binarny, **nie odczytany**); test musi je brać z
  importu danych, nie z tego raportu.
- Tylko wieża zna `ptTowerRock`; zasięg wieży `WATCHTOWER_RANGE_MAX = 6,99`, `MIN = 0` ("measured in KaM", `D:392-393`).

## 2. Zasięg

| Parametr | Łucznik / kusznik / procarz | Wieża | Źródło |
|---|---|---|---|
| `RangeMin` | 4 ("stojący 4 kafle dalej jest ostrzelany, 3 kafle nie") | 0 | `W:835-850`, `D:393` |
| `RangeMax` | 10,99 ("10 kafli tak, 11 nie") | 6,99 | `W:853-868`, `D:392` |
| Odległość mierzona | euklidesowa, w kaflach, od pozycji strzelca do celu | j.w. | `W:442-445` |
| Zasięg do walki z jednostką | `GetFightMaxRange = RangeMax/(Ord(DBG_REDUCE_SHOOTING_RANGE)+1)`, flaga `False` → 10,99 | — | `W:413-418`, `D:280` |

**Observable.** Cel poza `[RangeMin, RangeMax]` nie jest zasięgiem walki. Lądowanie pocisku jest dociskane do tego
przedziału (sekcja 4), więc nie ma strzału poza 10,99 kafla ani bliżej niż 4 kafle (z jednym wyjątkiem: strzały w
dom, sekcja 7, gdzie punkt lądowania nie jest dociskany).

## 3. Przebieg wystrzału (kolejność, zużycie RNG)

`AimTargetUnit` (`PR:94-191`), kolejność losowań `KaMRandom`:

| # | Losowanie | Zakres | Zawsze? | Linia |
|---|---|---|---|---|
| 1 | prędkość pocisku | baza + U[−0,05; +0,05] | tak | `PR:133` |
| 2 | rozrzut X | U[−j; +j] | tylko gdy `timeToHit ≠ 0` | `PR:164` |
| 3 | rozrzut Y | U[−j; +j] | j.w. | `PR:165` |
| 4 | losowa część łuku | U[−r; +r], `r` = druga liczba łuku | j.w. | `PR:175` |

`AimTargetHouse` (`PR:194-214`): 1) prędkość, 2) wybór komórki domu `KaMRandom(liczba_komórek)` (`PR:202`,
`KM_CommonClasses.pas:854-859`), 3) rozrzut X, 4) rozrzut Y, 5) losowa część łuku. Zawsze 5 losowań; dla `ptTowerRock`
rozrzut domu wynosi 0, ale `KaMRandomS2(0)` nadal zużywa jedno losowanie (`CU:1542`).

- **Internal (determinizm).** `KaMRandomS2(R) = KaMRandom(Round(R·20000)+1)/10000 − R` (`CU:1540-1547`): wartości
  dyskretne `k/10000 − R`, `k ∈ [0; Round(20000·R)]`, krok 0,0001, rozkład jednostajny z końcami włącznie.
  `KaMRandom(n) = Trunc(seed/M · n)` (`CU:1486-1491`), generator Parka–Millera: `A=16807, M=2^31−1`, `seed' = A·(seed mod
  127773) − 2836·(seed div 127773)` (+M gdy ≤ 0) (`CU:1425-1451`). `Round` to zaokrąglanie do parzystej (bankier), `Round`
  jest użyte dla `20000·R`.
- **Internal.** `KaMRandom()` bez argumentu zwraca `seed/M` w typie `Extended` (0 < x < 1, nigdy 0 ani 1).
- **Internal.** Pocisk powstaje w tiku strzału, w trakcie `gHands.UpdateState`; `gProjectiles.UpdateState` biegnie w
  tym samym tiku później (`G:3106, 3112`), więc pocisk robi pierwszy krok już w tiku wystrzału.

## 4. Celowanie w jednostkę (predykcja i rozrzut)

Wzór `PR:106-185` (wszystko w typie `Single`, **Internal**: liczby zmiennoprzecinkowe, patrz sekcja 10).

| Krok | Formuła | Linia |
|---|---|---|
| Wektor celu względem strzelca | `P = PositionF(cel) − PositionF(strzelec)` | `PR:106-107` |
| Wektor ruchu celu `V` | `KMGetVertex(kierunek) · prędkość`; prędkość = efektywna prędkość marszu (`1/StepsPerTile`, po przekątnej `1/StepsPerTileDiag`) tylko gdy akcja `WalkTo` faktycznie idzie albo szturm; inaczej 0 | `U:2405-2419`, `RU:443-462` |
| Równanie przechwycenia | `A = Vx²+Vy²−s²`, `B = 2(Px·Vx+Py·Vy)`, `C = Px²+Py²`, `D = B²−4AC` | `PR:135-139` |
| Czas lotu do przechwycenia `t` | dla `D ≥ 0` i `A ≠ 0` mniejszy dodatni pierwiastek, jeśli oba ujemne `t=0`, jeśli różnych znaków większy | `PR:141-156` |
| Brak pocisku | `t = 0` → `AimTargetUnit` zwraca 0 i nie dodaje pocisku (zużyte tylko losowanie 1) | `PR:158, 189-190` |
| Rozrzut `j` | `JITTER[typ] + |V| · PREDICT_JITTER[typ]` | `PR:160-161` |
| Punkt lądowania względem strzelca | `P + V·t + (U[−j;j], U[−j;j])` | `PR:164-165` |
| Docisk do zasięgu | `d = |punkt|`; `d' = clamp(d, RangeMin, RangeMax)`; punkt `= strzelec + punkt/d · d'` | `PR:169-172` |
| Łuk (tylko wygląd) | `arc = (d'−min)/(max−min) · (arcBaza + U[−r;r])` | `PR:175` |
| Ochrona sojuszników | jeśli kafel `Round(punkt)` (w mapie) zajmuje jednostka sojusznika strzelca (`atAlly`, w tym własna), celuje w bieżącą pozycję celu (bez predykcji i rozrzutu, ale bez docisku do zasięgu) | `PR:178-183` |

- **Observable (wnioskowane z formuły).** Dla stojącego celu `V=0`: `A=−s²`, `t = |P|/s`, lądowanie to pozycja celu
  ± kwadrat `[−j; +j]²` (łucznik ±0,26, kusznik ±0,29, procarz ±0,26, wieża ±0,2 kafla).
- **Observable (wnioskowane).** Cel idący z prędkością ~0,1 kafla/tick ma `j = 0,26 + 0,1·2 = 0,46` dla strzały (wieża
  `0,2 + 0,3 = 0,5`). Dla ruchu po przekątnej wektor `V` ma składowe `0,7·v_diag` (`PT:900-906`), więc długość
  ≈ `0,99·v_diag`, mniej niż prawdziwa prędkość ruchu po przekątnej: predykcja po przekątnej niedoszacowuje ruchu (**nie
  zweryfikowano** rzeczywistego kroku `PositionF` w `WalkTo`).
- **Internal / Observable (wnioskowane).** Czas `t` w predykcji to odległość płaska / prędkość, a rzeczywisty czas lotu
  wynika z długości w przestrzeni ekranu (sekcja 5, z przesunięciami startu i wysokością terenu). Różnica to
  systematyczny błąd wyprzedzenia rzędu 1–2 ticków × prędkość celu.
- **Observable.** Cel bliżej niż 4 kafle: pocisk ląduje 4 kafle od strzelca na linii do przewidywanego punktu (nie w
  celu). Cel dalej niż 10,99 (np. uciekający): ląduje 10,99 od strzelca. Docisk następuje po dodaniu rozrzutu.
- **Internal.** Dzielenie przez `d` bez zabezpieczenia (`PR:171-172`); `d=0` jest możliwe tylko przy `t≠0` i punkcie
  trafionym dokładnie w strzelca.
- **Internal (AI).** Przy wystrzale do jednostki: `AI.UnitAttackNotification(cel, strzelec)` (`PR:188`), pomijalne.

## 5. Lot: czas, tor, długość

| Wielkość | Wzór | Źródło |
|---|---|---|
| Prędkość `s` | `PROJECTILE_SPEED[typ] + U[−0,05; 0,05]` (jednostka: długość ekranu na tick) | `PR:133, 200` |
| Start (ekran) | `(start.X + OFFSET_X[kierunek strzelca][typ], FlatToHeight(start).Y + OFFSET_Y[...])` | `PR:264-265` |
| Koniec (ekran) | `(cel.X + 0,5, FlatToHeight(cel).Y + 0,5)`; `cel` dociśnięty do `[0; MapX−0,01]×[0; MapY−0,01]` | `PR:260-267` |
| Długość trasy `L` | `KMLength(start_ekran, koniec_ekran)` (euklides w tej przestrzeni) | `PR:270` |
| `FlatToHeight(p).Y` | `p.Y − wysokość(p)/33,333`, wysokość interpolowana dwuliniowo z wierzchołków | `T:5100-5114`, `D:14` |
| Pozycja na trasie | `pos += s` co tick; trafienie w pierwszym tiku z `pos ≥ L` | `PR:294, 302` |
| Liczba ticków lotu | `n = ceil(L/s)` (min. 1); trafienie w tiku `T_strzału + n − 1` (pierwszy krok w tiku wystrzału) | wnioskowane z `PR:294-302`, `G:3106-3112` |
| Wartość zwracana `AddItem` | `Round(L/s)` (używana tylko przez zadanie rzutu kamieniem, `TR:91, 95`) | `PR:276` |
| Tor (rysowanie) | strzała, bełt, kamień procarza: `y = lerp − arc·sin(π·u) − 0,4`, `u = pos/L`; kamień z wieży: `y = lerp − arc·cos(π·u/2) − 0,4` (półparabola z góry, kierunek ignorowany) | `PR:379-399` |
| Widoczność | kamień z wieży lecący „za wieżę” (`koniec.Y − start.Y < 0`) niewidoczny do `pos ≥ 0,2` | `PR:352-359` |

- **Observable.** Czas lotu zależy od odległości (liniowo), od losowej prędkości (±0,05) oraz od różnicy wysokości terenu
  start/cel (przez `FlatToHeight`). Na płaskim terenie różnica wysokości się skraca. Łuk (`arc`) **nie** wpływa na czas
  ani na miejsce trafienia: to wyłącznie wysokość rysowania.
- **Observable.** Pocisk nie koliduje w locie z niczym; liczy się tylko punkt lądowania (jedno sprawdzenie w tiku
  przylotu, sekcja 6).
- **Internal.** Zapis gry trzyma wszystkie sloty tablicy pocisków (także martwe), bo usunięcie martwych "powoduje
  desynchronizację w replayu" (`PR:424-436`). Nowy pocisk zajmuje pierwszy wolny slot (`fSpeed = 0`, `PR:246-251`), a
  `UpdateState` przechodzi sloty po kolei (`PR:290`), więc kolejność rozstrzygania pocisków lądujących w tym samym tiku,
  a przez nią kolejność losowań RNG, zależy od historii slotów.
- **Internal.** Pozycja jest akumulowana w `Single` (`fPosition += fSpeed`), więc dokładne `n` przy `L/s` bliskim
  całkowitej może różnić się o 1 tick od `ceil(L/s)` w arytmetyce dokładnej.

Tablice przesunięcia startu (kolumny: strzała, bełt, kamień procarza, kamień wieży), indeks = kierunek strzelca w chwili
wystrzału (`PR:222-242`):

| Kierunek | OFFSET_X | OFFSET_Y |
|---|---|---|
| NA | 0,5 / 0,5 / 0,5 / −0,25 | 0,2 / 0,2 / 0,2 / −0,2 |
| N | 0,5 / 0,5 / 0,7 / −0,25 | 0,2 / 0,2 / 0,2 / −0,2 |
| NE | 1,0 / 0,5 / 0,7 / −0,25 | 0,0 / 0,6 / 0,5 / −0,2 |
| E | 0,7 / 0,5 / 0,7 / −0,25 | 0,3 / 0,35 / 0,3 / −0,2 |
| SE | 0,7 / 0,5 / 0,7 / −0,25 | 0,5 / 0,4 / 0,5 / −0,2 |
| S | 0,4 / 0,4 / 0,3 / −0,25 | 0,3 / 0,2 / 0,4 / −0,2 |
| SW | 0,4 / 0,4 / 0,5 / −0,25 | 0,4 / 0,4 / 0,2 / −0,2 |
| W | 0,4 / 0,4 / 0,5 / −0,25 | 0,2 / 0,3 / 0,3 / −0,2 |
| NW | 0,3 / 0,5 / 0,5 / −0,25 | 0,1 / 0,3 / 0,3 / −0,2 |

## 6. Trafienie (lądowanie)

Warunek: `pos ≥ L` (`PR:302`). Kolejność działań w tiku lądowania:

| Krok | Reguła | Linia |
|---|---|---|
| 1. Znalezienie jednostki | `UnitsHitTestF(cel)`: przeszukuje kafle `Trunc(X)−1..+2` × `Trunc(Y)−1..+2` (4×4) po polu `IsUnit`; bierze najbliższą jednostkę (dowolnego właściciela, także martwą/zwierzę) o `|PositionF − cel|² ≤ 1` | `T:1892-1910`, `PR:304` |
| 2. Rzut na bliskość | gdy znaleziono `U`: pocisk przechodzi dalej tylko gdy `1 − min(|U.PositionF − cel|, 1) > KaMRandom` (0..1, ostra nierówność); inaczej pocisk znika bez skutku (także dla domu) | `PR:306` |
| 3. Gdy `U = nil` | przechodzi bez losowania do kroku 4b | `PR:306, 324-331` |
| 4a. Jednostka ważna | `U ≠ nil` **i** nie umiera/nie martwa **i** `Visible` **i** nie zwierzę **i** `|strzał_z − U.PositionF|² ≤ RangeMax²` (tylko strzała/bełt/kamień procarza) | `PR:311-313` |
| 4a-i. Obrażenia | `dmg% = Round(Attack_pocisku / max(ObronaVsPociski, 1))`; trafienie, gdy `(FRIENDLY_FIRE lub wróg)` i `dmg% ≥ KaMRandom(101)` (0..100); skutek `-1 HP` | `PR:315-322` |
| 4b. W przeciwnym razie (brak ważnej jednostki) | `HousesHitTest(Round(cel.X), Round(cel.Y))`; jeśli dom i `(FRIENDLY_FIRE lub wróg)` → `AddDamage(1, strzelec)` | `PR:324-331` |
| 5. Kamień z wieży | `U ≠ nil`, nie umiera, `Visible`, nie zwierzę, `FRIENDLY_FIRE lub wróg` → `HitPointsDecrease(HitPointsMax)` (natychmiastowa śmierć); bez obrony, bez progu zasięgu, nie rani domów | `PR:332-335` |
| 6. Usunięcie | zawsze `RemItem` (prędkość 0); pocisk nie zostaje w świecie | `PR:338` |

- `FRIENDLY_FIRE = True` (`D:397`): **Observable**, pocisk rani każdą ważną jednostkę i każdy dom niezależnie od
  sojuszu, także własne. Test sojuszu jest martwy.
- **ObronaVsPociski** (`RU:258-272`): `Defence` z `unit.dat`; `+1` dla `AxeFighter`, `SwordFighter`, `Scout`, `Knight`
  przeciw strzale i kamieniowi procarza, `+0,5` przeciw bełtowi (flaga `aIsBolt` tylko dla `ptBolt`, `PR:319`). Wynik
  `Single`, dzielenie w `Single`, `Round` zaokrągla do parzystej.
- Prawdopodobieństwo utraty 1 HP przez jednostkę (cel): `(1 − min(d,1)) · (min(dmg%,100)+1) / 101`, gdzie `d` to odległość
  jednostki od punktu lądowania. Wnioskowane z `PR:306, 321`.
- **Observable.** Pocisk dotyka co najwyżej jednej jednostki: najbliższej punktowi lądowania, niekoniecznie tej, w którą
  celowano. Strzelec trafia też przypadkowych przechodniów i jednostki własne.
- **Observable (wnioskowane).** Zwierzę, martwa/umierająca lub niewidzialna (w budynku) jednostka w promieniu 1 kafla od
  lądowania „pochłania” część strzał (rzut z kroku 2 się nie powiedzie z prawdopodobieństwem `d`); pozostałe przechodzą do
  trafienia domu na tym kaflu.
- **Observable.** Strzała, która przeszła rzut z kroku 2, a przy ważnej jednostce nie przeszła rzutu na obrażenia, nie
  rani domu na tym kaflu (gałąź `else` dotyczy tylko braku ważnej jednostki).
- **Pocisk chybiony:** nie ma śladu, dźwięku trafienia w ziemię ani obiektu; znika (krok 6). Pocisk zawsze ląduje w
  `fTarget` w granicach mapy (`PR:260-261`).
- Pocisk w locie nie jest zerowany przy śmierci/zmianie celu; skutek dotyczy tego, co stoi w punkcie lądowania w tiku
  przylotu.

## 7. Strzał w dom (z zadania ataku domu)

| Krok | Reguła | Linia |
|---|---|---|
| Cel | losowa komórka stopy domu (`BuildArea ≠ 0`, jednostajnie) + U[−0,6; +0,6] po X i Y (kamień z wieży: 0) | `PR:202-204`, `KM_Houses.pas:1109-1123, 1146-1156` |
| Łuk | `max((d'−min)/(max−min)·arcBaza + U[−r;r], 0)`; `d'` = odległość start–cel dociśnięta do `[min,max]` (tylko do łuku, cel NIE jest dociskany) | `PR:207-211` |
| Skutek | jak w sekcji 6: najpierw rzut na bliskość wobec jednostki w promieniu 1 od punktu lądowania, potem `HousesHitTest(Round(x), Round(y))` | `PR:304-331` |

- **Observable (wnioskowane).** Część strzał w dom ląduje poza nim: przy rozrzucie ±0,6 i zaokrągleniu do kafla
  wylosowany punkt zostaje na tym samym kaflu z prawdopodobieństwem 5/6 na oś (≈ 0,69 łącznie), pozostałe lądują w
  sąsiednim kaflu (które może być częścią tego lub innego domu, wtedy też zadaje obrażenie, `FRIENDLY_FIRE`).
  Obrażenie 1 HP za strzałę niezależnie od typu pocisku i obrony domu.
- Jednostki stojące przy domu (obrońcy, przechodnie) w promieniu 1 kafla od punktu lądowania mogą dostać strzałę
  zamiast domu (sekcja 6). **Observable.**

## 8. Pocisk z wieży (kamień)

- `TKMTaskThrowRock` (`TR:70-103`): faza 0: stan `hstWork`, stoi 2 ticki; faza 1: zabiera 1 kamień z magazynu wieży,
  wywołuje `AimTargetUnit(..., ptTowerRock, WATCHTOWER_RANGE_MAX=6,99, MIN=0)` i zapamiętuje czas lotu `Round(L/s)`;
  stoi 1 tick; faza 2: czeka `fFlightTime` ticków („patrzy jak leci”); faza 3: `hstIdle`, stoi 20 ticków.
  **Observable:** rzut co ≈ `2 + 1 + Round(L/s) + 20` ticków (+1 na przejścia). Wybór celu przez wieżę (`U:767`) należy do
  wycinka celowania.
- Obrażenia: natychmiastowa śmierć (`HitPointsMax`), bez rzutu na obronę i bez progu zasięgu przy lądowaniu.

## 9. Co wpływa na liczby w testach

| Czynnik | Wartość / zasada | Typ |
|---|---|---|
| Prędkość pocisku | `{0,75; 0,75; 0,6; 0,8}` ± 0,05 (krok 0,0001) | Observable |
| Czas lotu | `ceil(L/s)`, `L` z sekcji 5 | Observable |
| Punkt lądowania (jednostka) | `cel + V·t + U[−j;j]²`, docisk do `[4; 10,99]` | Observable |
| Rozrzut `j` | `{0,26; 0,29; 0,26; 0,2} + |V|·{2; 2; 2; 3}` | Observable |
| Rozrzut dom | ±0,6 (kamień wieży 0) | Observable |
| Rzut na bliskość | `P = 1 − min(d,1)` | Observable |
| Rzut na obrażenia | `P = (min(dmg%,100)+1)/101`, `dmg% = Round(Attack / max(Obrona+bonus tarczy,1))` | Observable |
| Bonus tarczy | `+1` (strzała, kamień), `+0,5` (bełt), dla Axe/Sword/Scout/Knight | Observable |
| Obrażenia | 1 HP (strzała, bełt, kamień procarza); `HitPointsMax` (kamień z wieży); 1 HP domu | Observable |
| Friendly fire | włączony | Observable |
| Próg zasięgu przy lądowaniu | `|strzał_z − jednostka|² ≤ 10,99²` (nie dla kamienia z wieży i nie dla domu) | Observable |

Przykłady czasu lotu (teren płaski, cel stojący, strzelec patrzy na E: `OFFSET (0,7; 0,3)`, strzała; `L = √((Δx+0,5−0,7)²
+ (Δy+0,5−0,3)²)`), obliczone ręcznie z wzoru (**wnioskowane, nie uruchomione**):

| Δx, Δy (kafle) | `L` | `s ∈ [0,70; 0,80]` | `n = ceil(L/s)` |
|---|---|---|---|
| 4, 0 (min. zasięg) | 3,805 | ← | 5 do 6 |
| 10, 0 | 9,802 | ← | 13 do 15 |
| 10,99, 0 (max. zasięg) | 10,792 | ← | 14 do 16 |
| 10, 0, kamień procarza (`s ∈ [0,55; 0,65]`) | 9,802 | ← | 16 do 18 |

Zużycie RNG na pocisk: jednostka: 4 losowania wystrzału (lub 1, gdy `t=0`), potem 0, 1 (rzut na bliskość) lub 2 (plus rzut
na obrażenia) przy lądowaniu; dom: 5 losowań wystrzału, potem jak wyżej.

## 10. Liczby zmiennoprzecinkowe wpływające na wynik (determinizm)

| Miejsce | Typ | Co jest obserwowalne | Linia |
|---|---|---|---|
| `KaMRandom` zwraca `seed/M` w `Extended`, `Trunc(x·n)` | Extended | granice rzutów (`KaMRandom(101)`, wybór komórki) | `CU:1450, 1486-1491` |
| `KaMRandomS2`: `Round(R·20000)`, `/10000` | Single | rozrzut, prędkość, łuk | `CU:1540-1547` |
| Całe celowanie: `A,B,C,D,sqrt,t` | Single | miejsce lądowania | `PR:96-172` |
| `Round(target)` dla kafla, `Round(Attack/def)` | zaokrąglenie do parzystej | kafel lądowania w domu; `dmg%` | `PR:178, 319, 326` |
| `FlatToHeight` | Single (wysokość / 33,333) | czas lotu | `T:5100-5114` |
| `fPosition += fSpeed` vs `fLength` | Single | tik trafienia | `PR:294, 302` |
| Pozycje jednostek `PositionF` | Single | kto jest „najbliżej” i `d` | `T:1905`, `PR:306` |
| Rysowanie (`sin`, `cos`, `KMLerp`) | Single | tylko wygląd, nie stan | `PR:379-399` |

Wynik symulacji zależy od tych wartości przez: tik przylotu (`ceil(L/s)`), kafel lądowania, `d` w rzucie na bliskość, `dmg%`.
Wygląd (`sin`/`cos`, łuk) nie wpływa na stan. Implementacja bez `float` w stanie (kontrakt) może odtworzyć rozkład, nie
bitową sekwencję losowań Remake'a (kolejność slotów i `Extended` są nieodtwarzalne i nie są obserwowalne).

## 11. Render pocisku (kierunek, klatka, kolejność, łuk)

Skróty: `RP` = `render/KM_RenderPool.pas`, `RI` = `res/KM_ResInterpolation.pas`. Changelog po r16397
(`Changelog.txt:17-21`): nic nie dotyka rysowania pocisków.

| Pytanie | Reguła | Znacznik | Źródło |
|---|---|---|---|
| Kierunek klatki (strzała, bełt, kamień procarza) | Jeden kierunek na cały lot: wektor `screenEnd − screenStart` (przestrzeń ekranu, z wysokością terenu i przesunięciem startu, bez łuku). Kąt `atan2(dy,dx)` + 90°, +22,5°, `Round` do stopnia, `mod 360 div 45`: N, NE, E, SE, S, SW, W, NW (zgodnie z ruchem wskazówek, N = w górę ekranu). Wektor zerowy daje `dirNA`. Kamień z wieży: zawsze N, kierunek ignorowany | Observable | `PR:389, 398`; `PT:826-849` |
| Klatka | Pętla `Special` (`uaSpec`) jednostki: strzała = łucznik, bełt = kusznik, procarz = łotrzyk (kamień z wieży: rekrut). Indeks = `Trunc(min(p,1)·(liczba_klatek−1))`. `p` strzały/bełtu/kamienia procarza = `pos / maxRange` strzelca (zasięg broni, nie długość trasy, więc krótki strzał pokazuje tylko początek animacji); `p` kamienia z wieży = `pos / długość trasy` | Observable | `RP:1014-1018`; `RI:101-108`; `PR:380, 390, 398` |
| Pozycja sprite'a | `lerp(screenStart, screenEnd, pos/L)`, potem `y −= arc·łuk − 0,4`; sprite zakotwiczony pivotem klatki w jednostkach kafla (`pivot/40 − 1`) | Observable | `PR:379-388`; `RP:1025-1026, 1035` |
| Łuk, jednostka | `arc` jest w kaflach ekranu (odejmowany od `P.Y`, który jest w kaflach), bez żadnej stałej skali przy rysowaniu. Szczyt = `arc` (+0,4 stałego uniesienia, także na starcie i w celu). Wartość `arc` z celowania: `ułamek zasięgu · (PROJECTILE_ARC[typ,1] + losowe)`; bazy 1,6 / 1,4 / 2,5 / 1,2 (strzała, bełt, procarz, wieża) | Observable | `PR:71, 175, 211, 388, 397` |
| Kolejność rysowania | Jedna lista sprite'ów, sortowanie rosnąco po `Feet.Y` (X ignorowane), stabilny merge sort, więc remis rozstrzyga kolejność dodania: teren/obiekty, potem jednostki i domy (`gHands.Paint`), potem pociski. Pocisk NIE jest rysowany nad wszystkim: strzała z `Feet.Y` mniejszym niż stopy jednostki lub dom jest za nimi | Observable | `RP:337-349, 2076-2084, 2100-2101` |
| Klucz sortowania pocisku | W przestrzeni kafli, bez wysokości terenu i bez łuku: `Y = lerp(shotFrom, target, pos/L).Y` (położenie strzelca→cel w kaflach) plus człon: strzała/bełt/procarz `(0,5 − \|min(p,1) − 0,5\|) − 0,5`, czyli od −0,5 (start, cel) do 0 (środek lotu), `p` jak w klatce; kamień z wieży `min(p,1)/5 − 0,4` | Observable | `PR:382`; `RP:1029-1030` |
| Klucz jednostki (do porównania) | `pY + (pivotY + sizeY klatki stojącej)/40`, `pY` = pozycja w kaflach bez wysokości | Internal | `RP:1054, 1060` |
| Pominięcie rysowania | Poza mapą (`Round(pos)` poza kafelkami); przy dynamicznej mgle odsłonięcie ≤128; `pos − tickLag·speed < 0` (jeszcze nie widoczny); kamień z wieży lecący za wieżę do `pos ≥ 0,2` | Observable | `RP:1006-1012`; `PR:352-359, 374-377` |

- **Internal.** `Frac(...)` z `UnitActionByPercent` trafia do klatki interpolowanej tylko przy włączonych płynnych animacjach
  Remake'a (`RI:108`); oryginał: sama `Trunc`.
- **Observable.** Pocisk robi pierwszy krok w tiku wystrzału: `gHands.UpdateState` (strzał) idzie przed
  `gProjectiles.UpdateState` (`fPosition += fSpeed`), a rysowanie czyta pozycję po tiku (`game/KM_Game.pas:3106, 3112`; `PR:294, 375`).
  Po tiku `fireTick + k` pocisk jest więc rysowany w `(k+1)·s` (przy `tickLag = 0`), nie w `k·s`.
- **Niezweryfikowane.** Liczbowe porównanie klucza strzały z kluczem jednostki wymaga rozmiarów klatek z `Units_a.rxx`
  (binarne, nie czytane). Klucz domu: `RP:792` (`aLoc.Y + max(drewno,kamień)/40 − 1,5`), nie rozwijane.
- **Wniosek dla projektu.** Snapshot ma tylko `screenStart/End` (z wysokością); klucz sortowania potrzebuje pozycji w
  kaflach bez wysokości (`shotFrom`/`target`) oraz `maxRange` do klatki. Propozycja z mapy kodu (klucz = y punktu na
  torze) nie odpowiada Remake'owi.

## Niezweryfikowane / otwarte

- Wartości `Attack`, obrona, `HitPoints`, prędkość i długość animacji walki pochodzą z `unit.dat` (binarny): nie odczytane.
- Dokładny krok `PositionF` jednostki idącej po przekątnej (wpływa na dokładność predykcji).
- Czy `Land.IsUnit` obejmuje jednostkę w trakcie śmierci (w `UnitsHitTestF` testowane tylko `U ≠ nil`).
